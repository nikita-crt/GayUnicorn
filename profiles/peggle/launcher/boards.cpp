#include "boards.hpp"

#include "textures.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <stdexcept>

namespace gayunicorn {
namespace {

constexpr float kPi = 3.14159265f;

// Reads the little-endian numbers of a .dat; past the end it throws, and the piece is skipped.
class Reader {
public:
    Reader(const std::vector<std::uint8_t> &bytes, std::size_t at) : bytes_(bytes), at_(at) {}
    std::uint8_t u8() { need(1); return bytes_[at_++]; }
    std::int8_t s8() { return static_cast<std::int8_t>(u8()); }
    std::uint16_t u16() { need(2); const std::uint16_t v = static_cast<std::uint16_t>(bytes_[at_] | (bytes_[at_ + 1] << 8u)); at_ += 2; return v; }
    std::int16_t s16() { return static_cast<std::int16_t>(u16()); }
    std::uint32_t u32() { const std::uint32_t low = u16(); return low | (std::uint32_t{u16()} << 16u); }
    float f32() {
        const std::uint32_t bits = u32();
        float value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }
    void string() { const std::uint16_t length = u16(); need(length); at_ += length; }
    [[nodiscard]] std::size_t at() const { return at_; }

private:
    void need(std::size_t count) const {
        if (at_ + count > bytes_.size()) throw std::runtime_error("past the end");
    }
    const std::vector<std::uint8_t> &bytes_;
    std::size_t at_;
};

bool bit(unsigned value, int n) { return ((value >> n) & 1u) != 0u; }

// What the shared part of a piece says that the drawing needs.
struct Common {
    int peg{};               // 1 blue, 2 orange, 3 purple, 4 green
    bool moves{};
    bool has_start{};        // where a moving piece starts
    float start_x{}, start_y{};
    float anchor_x{}, anchor_y{};
};

void movement(Reader &r, Common &common);

// u32 1 = a path follows; other values point at one given before.
void movement_link(Reader &r, Common &common) {
    if (r.u32() == 1u) movement(r, common);
}

// A path: shape, anchor, period, flags, then the values the flags say.
void movement(Reader &r, Common &common) {
    r.s8();
    common.moves = true;
    common.anchor_x = r.f32();
    common.anchor_y = r.f32();
    r.s16();
    const unsigned flags = r.u16();
    if (bit(flags, 0)) r.s16();
    if (bit(flags, 1)) r.s16();
    if (bit(flags, 2)) r.f32();
    if (bit(flags, 3)) r.f32();
    if (bit(flags, 4)) r.s16();
    if (bit(flags, 5)) r.s16();
    if (bit(flags, 6)) r.s16();
    if (bit(flags, 7)) r.u8();
    if (bit(flags, 8)) r.u8();
    if (bit(flags, 9)) r.f32();
    if (bit(flags, 10)) r.f32();
    if (bit(flags, 11)) r.f32();
    if (bit(flags, 14)) r.f32();
    if (bit(flags, 12)) {  // a path riding on another one
        r.f32();
        r.f32();
        Common inner;
        movement_link(r, inner);
    }
    if (bit(flags, 13)) {
        common.has_start = true;
        common.start_x = r.f32();
        common.start_y = r.f32();
    }
}

// Every piece starts so: four flag bytes (three before version 15), then the
// values they announce: how it bounces, its colour, picture, sound and script,
// whether it is a peg (and which), and its path.
Common generic(Reader &r, int version) {
    Common common;
    const unsigned a = r.u8(), b = r.u8(), c = r.u8(), d = version >= 15 ? r.u8() : 0u;
    if (bit(a, 0)) r.f32();
    if (bit(a, 1)) r.f32();
    if (bit(b, 0)) r.u32();
    if (bit(b, 2)) r.string();
    if (bit(b, 3)) r.f32();
    if (bit(b, 4)) r.f32();
    if (bit(b, 5)) r.f32();
    if (bit(c, 1)) r.string();
    if (bit(c, 5)) r.string();
    if (bit(d, 3)) r.u8();
    if (bit(a, 2)) {
        common.peg = r.u8();
        const unsigned flags = r.u8();
        if (bit(flags, 0)) r.u32();
        if (bit(flags, 5)) r.u8();
        if (bit(flags, 7)) r.u8();
    }
    if (bit(a, 3)) movement_link(r, common);
    if (bit(d, 2)) r.u32();
    return common;
}

PegColour colour_of(int peg) {
    switch (peg) {
    case 1: return PegColour::Blue;
    case 2: return PegColour::Orange;
    case 3: return PegColour::Purple;
    case 4: return PegColour::Green;
    default: return PegColour::None;
    }
}

// The body of a piece of `type`; false for a kind this does not read.
bool body(Reader &r, int version, int type, const Common &common, BoardPiece &piece);

bool piece_at(Reader &r, int version, int type, BoardPiece &piece) {
    const Common common = generic(r, version);
    piece.colour = colour_of(common.peg);
    piece.moves = common.moves;
    if (!body(r, version, type, common, piece)) return false;
    return true;
}

bool body(Reader &r, int version, int type, const Common &common, BoardPiece &piece) {
    bool has_place = false;
    switch (type) {
    case 5: {  // a circle: a peg, or a round bumper
        piece.kind = BoardPiece::Kind::Peg;
        const unsigned flags = r.u8();
        if (bit(flags, 1)) piece.x = r.f32(), piece.y = r.f32(), has_place = true;
        if (bit(flags, 0)) piece.radius = r.f32();
        break;
    }
    case 6: {  // a brick, straight or curved
        const unsigned a = r.u8();
        if (version >= 38) r.u8();
        if (bit(a, 4)) piece.x = r.f32(), piece.y = r.f32(), has_place = true;
        if (bit(a, 2)) r.f32();
        const unsigned g1 = r.u8();
        r.u8();
        bool straight = false;
        float sector = 30.f;
        piece.width = 20.f;
        if (bit(g1, 2)) straight = r.u8() == 5u;
        if (bit(g1, 3)) r.u8();
        if (bit(g1, 5)) r.f32(), r.f32();
        if (bit(g1, 6)) r.f32();
        if (bit(g1, 4)) sector = r.f32();
        if (bit(g1, 7)) piece.width = r.f32();
        const float size = r.f32();  // straight: the length; curved: the radius
        piece.angle = r.f32();
        r.u32();
        if (straight) {
            piece.kind = BoardPiece::Kind::Brick;
            piece.length = size;
        } else {
            piece.kind = BoardPiece::Kind::CurvedBrick;
            piece.radius = size;
            piece.sector = sector;
        }
        break;
    }
    case 2: {  // a rod between two points
        piece.kind = BoardPiece::Kind::Rod;
        const unsigned flags = r.u8();
        piece.x = r.f32(), piece.y = r.f32(), piece.x2 = r.f32(), piece.y2 = r.f32();
        has_place = true;
        if (bit(flags, 2)) r.f32();
        if (bit(flags, 3)) r.f32();
        break;
    }
    case 3: {  // a polygon: a wall
        piece.kind = BoardPiece::Kind::Wall;
        const unsigned flags = r.u8();
        if (version >= 44) r.u8();
        if (bit(flags, 2)) r.f32();
        if (bit(flags, 5)) r.f32();
        if (bit(flags, 4)) piece.x = r.f32(), piece.y = r.f32(), has_place = true;
        const std::uint32_t count = r.u32();
        if (count > 4096u) return false;
        for (std::uint32_t i = 0; i < count; ++i) {
            const float x = r.f32();
            piece.points.emplace_back(x, r.f32());
        }
        has_place = true;
        break;
    }
    case 8: {  // a teleport: a piece of its own kind inside, and where it leads
        const unsigned flags = r.u8();
        r.u32();
        r.u32();
        if (bit(flags, 1)) r.s16();
        if (bit(flags, 3)) r.u32();
        if (bit(flags, 5)) r.u32();
        if (bit(flags, 4)) {
            r.u32();
            const int inner = static_cast<int>(r.u32());
            if (!piece_at(r, version, inner, piece)) return false;
        }
        if (bit(flags, 2)) piece.x2 = r.f32(), piece.y2 = r.f32(), piece.teleport = true;
        return true;
    }
    default:
        return false;
    }
    if (common.has_start) piece.x = common.start_x, piece.y = common.start_y;
    else if (!has_place && common.moves) piece.x = common.anchor_x, piece.y = common.anchor_y;
    return true;
}

std::string lower(std::string text) { return lower_name(text); }

std::string trimmed(const std::string &text) {
    const std::size_t a = text.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return text.substr(a, text.find_last_not_of(" \t\r\n") - a + 1u);
}

// What `text` keeps outside /* */ comments.
std::string without_block_comments(const std::string &text) {
    std::string out;
    for (std::size_t i = 0;;) {
        const std::size_t open = text.find("/*", i);
        if (open == std::string::npos) return out + text.substr(i);
        out += text.substr(i, open - i);
        const std::size_t close = text.find("*/", open);
        if (close == std::string::npos) return out;
        i = close + 2u;
    }
}

// ---- drawing: a small rasteriser with 4x4 samples a pixel.

struct Canvas {
    Image image;
    void blend(int x, int y, std::uint32_t rgb, float alpha) {
        if (x < 0 || y < 0 || x >= image.width || y >= image.height || alpha <= 0.f) return;
        std::uint8_t *p = &image.rgba[(static_cast<std::size_t>(y) * image.width + x) * 4u];
        for (int c = 0; c < 3; ++c) {
            const float source = static_cast<float>((rgb >> (16 - 8 * c)) & 255u);
            p[c] = static_cast<std::uint8_t>(std::lround(p[c] + (source - p[c]) * std::min(1.f, alpha)));
        }
        p[3] = 255u;
    }
    // A filled polygon (any winding, even-odd), at `alpha`.
    void polygon(const std::vector<std::pair<float, float>> &points, std::uint32_t rgb, float alpha = 1.f) {
        if (points.size() < 3u) return;
        float left = points[0].first, right = left, top = points[0].second, bottom = top;
        for (const auto &[x, y] : points) left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
        const int x0 = std::max(0, static_cast<int>(std::floor(left))), x1 = std::min(image.width - 1, static_cast<int>(std::ceil(right)));
        const int y0 = std::max(0, static_cast<int>(std::floor(top))), y1 = std::min(image.height - 1, static_cast<int>(std::ceil(bottom)));
        std::vector<float> cover(static_cast<std::size_t>(std::max(0, x1 - x0 + 1)));
        for (int y = y0; y <= y1; ++y) {
            std::fill(cover.begin(), cover.end(), 0.f);
            for (int sy = 0; sy < 4; ++sy) {
                const float row = static_cast<float>(y) + (static_cast<float>(sy) + 0.5f) / 4.f;
                std::vector<float> crossings;
                for (std::size_t i = 0; i < points.size(); ++i) {
                    const auto &[ax, ay] = points[i];
                    const auto &[bx, by] = points[(i + 1u) % points.size()];
                    if ((ay <= row) != (by <= row)) crossings.push_back(ax + (row - ay) / (by - ay) * (bx - ax));
                }
                std::sort(crossings.begin(), crossings.end());
                for (std::size_t k = 0; k + 1u < crossings.size(); k += 2u)
                    for (int x = x0; x <= x1; ++x)
                        for (int sx = 0; sx < 4; ++sx) {
                            const float column = static_cast<float>(x) + (static_cast<float>(sx) + 0.5f) / 4.f;
                            if (column >= crossings[k] && column < crossings[k + 1u]) cover[static_cast<std::size_t>(x - x0)] += 1.f / 16.f;
                        }
            }
            for (int x = x0; x <= x1; ++x) blend(x, y, rgb, cover[static_cast<std::size_t>(x - x0)] * alpha);
        }
    }
    void circle(float cx, float cy, float r, std::uint32_t rgb, float alpha = 1.f) {
        std::vector<std::pair<float, float>> points;
        const int sides = std::clamp(static_cast<int>(r * 1.5f), 12, 64);
        for (int i = 0; i < sides; ++i) {
            const float t = 2.f * kPi * static_cast<float>(i) / static_cast<float>(sides);
            points.emplace_back(cx + r * std::cos(t), cy + r * std::sin(t));
        }
        polygon(points, rgb, alpha);
    }
    void line(float ax, float ay, float bx, float by, float thick, std::uint32_t rgb, float alpha = 1.f) {
        const float dx = bx - ax, dy = by - ay, length = std::hypot(dx, dy);
        if (length <= 0.f) return;
        const float nx = -dy / length * thick / 2.f, ny = dx / length * thick / 2.f;
        polygon({{ax + nx, ay + ny}, {bx + nx, by + ny}, {bx - nx, by - ny}, {ax - nx, ay - ny}}, rgb, alpha);
    }
};

std::uint32_t paint(PegColour colour) {
    switch (colour) {
    case PegColour::Blue: return 0x2F6BFFu;
    case PegColour::Orange: return 0xFF8A10u;
    case PegColour::Purple: return 0xB548FFu;
    case PegColour::Green: return 0x2FD24Au;
    default: return 0xC8C8D0u;
    }
}

std::uint32_t darker(std::uint32_t rgb, float k) {
    std::uint32_t out = 0;
    for (int c = 0; c < 3; ++c) out |= static_cast<std::uint32_t>(((rgb >> (8 * c)) & 255u) * k) << (8 * c);
    return out;
}

std::uint32_t lighter(std::uint32_t rgb, float k) {
    std::uint32_t out = 0;
    for (int c = 0; c < 3; ++c) {
        const float v = static_cast<float>((rgb >> (8 * c)) & 255u);
        out |= static_cast<std::uint32_t>(v + (255.f - v) * k) << (8 * c);
    }
    return out;
}

}  // namespace

int Board::count(PegColour colour) const {
    return static_cast<int>(std::count_if(pieces.begin(), pieces.end(), [&](const BoardPiece &p) {
        return p.colour == colour && (p.kind == BoardPiece::Kind::Peg || p.kind == BoardPiece::Kind::Brick || p.kind == BoardPiece::Kind::CurvedBrick);
    }));
}

std::vector<BoardInfo> list_boards(GameArchive &archive) {
    std::vector<BoardInfo> boards;
    std::map<std::string, std::size_t> by_file;  // lower case -> place
    if (const ArchiveEntry *stages = archive.find("peggle", "levels/stages.cfg")) {
        const std::vector<std::uint8_t> bytes = archive.read(*stages);
        const std::string text = without_block_comments(std::string(bytes.begin(), bytes.end()));
        int stage = 0;
        std::string stage_name;
        std::size_t stage_first = 0;
        for (std::size_t at = 0; at < text.size();) {
            std::size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            const std::string line = trimmed(text.substr(at, end - at));
            at = end + 1u;
            if (line.rfind("// ", 0) == 0 && line.size() > 3u && std::isdigit(static_cast<unsigned char>(line[3]))) {
                const std::size_t dot = line.find(". ");
                stage_name = dot != std::string::npos ? trimmed(line.substr(dot + 2u)) : std::string();
                continue;
            }
            if (line == "Stage") {
                ++stage;
                stage_first = boards.size();
                continue;
            }
            if (const std::size_t master = line.find("Master: "); master != std::string::npos && line.rfind("StageDialog:", 0) == 0) {
                std::string who = line.substr(master + 8u);
                who = who.substr(0, who.find_first_of("^\\\""));
                for (std::size_t i = stage_first; i < boards.size(); ++i)
                    if (boards[i].stage == stage) boards[i].master = trimmed(who);
                continue;
            }
            if (line.rfind("Level:", 0) != 0) continue;
            std::string rest = trimmed(line.substr(6));
            const std::size_t comma = rest.find(',');
            const std::string file = trimmed(rest.substr(0, comma));
            std::string name = comma != std::string::npos ? trimmed(rest.substr(comma + 1u)) : file;
            if (name.size() >= 2u && name.front() == '"') name = name.substr(1, name.rfind('"') - 1u);
            if (file.empty() || by_file.contains(lower(file))) continue;
            by_file[lower(file)] = boards.size();
            boards.push_back({file, name, stage, stage_name, {}, true});
        }
    }
    // A stage without a "Master:" line: the master of that place in characters.cfg (stage 7, Tula).
    if (const ArchiveEntry *characters = archive.find("peggle", "characters/characters.cfg")) {
        const std::vector<std::uint8_t> bytes = archive.read(*characters);
        const std::string text(bytes.begin(), bytes.end());
        std::vector<std::string> names;
        for (std::size_t at = text.find("Character "); at != std::string::npos; at = text.find("Character ", at + 1u)) {
            if (at > 0u && text[at - 1u] != '\n') continue;
            std::string name = trimmed(text.substr(at + 10u, text.find('\n', at) - at - 10u));
            if (name.size() >= 2u && name.front() == '"') name = name.substr(1, name.size() - 2u);
            names.push_back(name);
        }
        for (BoardInfo &board : boards)
            if (board.master.empty() && board.stage >= 1 && board.stage <= static_cast<int>(names.size())) board.master = names[board.stage - 1];
    }
    // The real file names (their case), and the boards the stages leave out.
    for (const ArchiveEntry &entry : archive.entries()) {
        if (archive.part_name(entry) != "peggle" || entry.name.rfind("levels/", 0) != 0 || !entry.name.ends_with(".dat")) continue;
        const std::string file = entry.name.substr(7, entry.name.size() - 11u);
        if (const auto known = by_file.find(lower(file)); known != by_file.end()) {
            boards[known->second].file = file;
            continue;
        }
        boards.push_back({file, file, 0, {}, {}, false});
    }
    // Stage boards whose file is missing go.
    std::erase_if(boards, [&](const BoardInfo &b) { return archive.find("peggle", "levels/" + b.file + ".dat") == nullptr; });
    return boards;
}

// The header: u32 version, u8 1, u32 pieces; then each piece: u32 1, u32 type, its fields.
// A piece of a kind this cannot read is skipped by looking for the next "1, type" pair.
std::optional<Board> read_board(GameArchive &archive, const std::string &file, std::string &error) {
    const ArchiveEntry *entry = archive.find("peggle", "levels/" + file + ".dat");
    if (entry == nullptr) {
        error = "levels/" + file + ".dat is not in peggle.xpr.";
        return std::nullopt;
    }
    const std::vector<std::uint8_t> bytes = archive.read(*entry);
    if (bytes.size() < 9u) {
        error = "The board's file is too short.";
        return std::nullopt;
    }
    Board board;
    Reader head(bytes, 0);
    board.version = static_cast<int>(head.u32());
    head.u8();
    const std::uint32_t count = head.u32();
    const auto marker = [&](std::size_t at) {
        return at + 8u <= bytes.size() && bytes[at] == 1u && bytes[at + 1] == 0u && bytes[at + 2] == 0u && bytes[at + 3] == 0u &&
               bytes[at + 4] >= 2u && bytes[at + 4] <= 15u && bytes[at + 5] == 0u && bytes[at + 6] == 0u && bytes[at + 7] == 0u;
    };
    std::size_t at = 9u;
    for (std::uint32_t k = 0; k < count && at < bytes.size(); ++k) {
        if (!marker(at)) {  // a stray word before it (holes.dat)
            std::size_t next = at + 1u;
            while (next < bytes.size() && !marker(next)) ++next;
            if (next >= bytes.size()) break;
            at = next;
        }
        const int type = bytes[at + 4];
        Reader r(bytes, at + 8u);
        BoardPiece piece;
        bool ok = false;
        try {
            ok = piece_at(r, board.version, type, piece);
        } catch (const std::exception &) {
            ok = false;
        }
        if (ok) {
            board.pieces.push_back(std::move(piece));
            at = r.at();
            continue;
        }
        ++board.unread;
        std::size_t next = at + 8u;
        while (next < bytes.size() && !marker(next)) ++next;
        at = next;
    }
    return board;
}

std::optional<Image> board_thumbnail(GameArchive &archive, const std::string &file) {
    for (const ArchiveEntry &entry : archive.entries())
        if (archive.part_name(entry) == "data" && lower(entry.name) == "levels/cached_thumbnails/" + lower(file) + ".jpg") {
            const std::vector<std::uint8_t> bytes = archive.read(entry);
            return decode_gim(bytes.data(), bytes.size());
        }
    return std::nullopt;
}

// Board units to the background's pixels: matched against the game's own pictures
// of its boards (the 288x256 background shows x from -18 to 630, y from 14 to 590).
Image draw_board(GameArchive &archive, const std::string &file, const Board &board, const BoardLook &look) {
    const int scale = std::clamp(look.scale, 1, 6);
    Canvas canvas;
    std::optional<Image> background;
    if (look.background)
        if (const ArchiveEntry *entry = archive.find("data", "levels/" + file + ".jpg")) {
            const std::vector<std::uint8_t> bytes = archive.read(*entry);
            background = decode_gim(bytes.data(), bytes.size());
        }
    const int width = 288 * scale, height = 256 * scale;
    canvas.image = {width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height * 4u)};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            std::uint8_t *p = &canvas.image.rgba[(static_cast<std::size_t>(y) * width + x) * 4u];
            if (background && background->width > 0) {
                // Bilinear, from the background's own size to the canvas.
                const float sx = (static_cast<float>(x) + 0.5f) * background->width / width - 0.5f;
                const float sy = (static_cast<float>(y) + 0.5f) * background->height / height - 0.5f;
                const int ix = std::clamp(static_cast<int>(std::floor(sx)), 0, background->width - 1), iy = std::clamp(static_cast<int>(std::floor(sy)), 0, background->height - 1);
                const int jx = std::min(ix + 1, background->width - 1), jy = std::min(iy + 1, background->height - 1);
                const float fx = std::clamp(sx - static_cast<float>(ix), 0.f, 1.f), fy = std::clamp(sy - static_cast<float>(iy), 0.f, 1.f);
                const auto at = [&](int px, int py, int c) { return static_cast<float>(background->rgba[(static_cast<std::size_t>(py) * background->width + px) * 4u + c]); };
                for (int c = 0; c < 3; ++c)
                    p[c] = static_cast<std::uint8_t>(std::lround((at(ix, iy, c) * (1 - fx) + at(jx, iy, c) * fx) * (1 - fy) + (at(ix, jy, c) * (1 - fx) + at(jx, jy, c) * fx) * fy));
            } else {
                p[0] = 22, p[1] = 18, p[2] = 40;
            }
            p[3] = 255u;
        }
    const float k = 0.4444f * static_cast<float>(scale);
    const auto px = [&](float x) { return (x * 0.4444f + 8.2f) * static_cast<float>(scale); };
    const auto py = [&](float y) { return (y * 0.4444f - 6.1f) * static_cast<float>(scale); };
    // Walls and rods first, then bricks, then pegs.
    for (int layer = 0; layer < 3; ++layer)
        for (const BoardPiece &piece : board.pieces) {
            const bool peg = piece.colour != PegColour::None;
            const std::uint32_t rgb = paint(piece.colour);
            const int wanted = piece.kind == BoardPiece::Kind::Wall || piece.kind == BoardPiece::Kind::Rod ? 0
                             : piece.kind == BoardPiece::Kind::Peg ? 2 : 1;
            if (wanted != layer || (!peg && !look.walls)) continue;
            switch (piece.kind) {
            case BoardPiece::Kind::Peg: {
                const float r = std::max(1.5f, piece.radius * k), x = px(piece.x), y = py(piece.y);
                if (!peg) {
                    canvas.circle(x, y, r, 0xE8E8F0u, 0.55f);
                    break;
                }
                canvas.circle(x, y, r, darker(rgb, 0.45f));
                canvas.circle(x, y, r * 0.82f, rgb);
                canvas.circle(x - r * 0.25f, y - r * 0.28f, r * 0.32f, lighter(rgb, 0.7f), 0.9f);
                break;
            }
            case BoardPiece::Kind::Brick: {
                const float a = piece.angle * kPi / 180.f, cx = px(piece.x), cy = py(piece.y);
                const float ux = -std::sin(a), uy = -std::cos(a), vx = -uy, vy = ux;  // along, across (screen)
                const float l = piece.length * k / 2.f, w = piece.width * k / 2.f;
                const std::vector<std::pair<float, float>> outline = {{cx + ux * l + vx * w, cy + uy * l + vy * w}, {cx - ux * l + vx * w, cy - uy * l + vy * w},
                                                                       {cx - ux * l - vx * w, cy - uy * l - vy * w}, {cx + ux * l - vx * w, cy + uy * l - vy * w}};
                canvas.polygon(outline, peg ? darker(rgb, 0.5f) : 0xE8E8F0u, peg ? 1.f : 0.5f);
                if (peg) {
                    const float l2 = std::max(0.f, l - 1.2f * scale), w2 = std::max(0.f, w - 1.2f * scale);
                    canvas.polygon({{cx + ux * l2 + vx * w2, cy + uy * l2 + vy * w2}, {cx - ux * l2 + vx * w2, cy - uy * l2 + vy * w2},
                                    {cx - ux * l2 - vx * w2, cy - uy * l2 - vy * w2}, {cx + ux * l2 - vx * w2, cy + uy * l2 - vy * w2}}, rgb);
                }
                break;
            }
            case BoardPiece::Kind::CurvedBrick: {
                // The angle points from the circle's middle out to the brick's.
                const float a = piece.angle * kPi / 180.f, sector = piece.sector * kPi / 180.f;
                const float ox = piece.x - piece.radius * std::cos(a), oy = piece.y + piece.radius * std::sin(a);
                const float middle = std::atan2(piece.y - oy, piece.x - ox);
                const auto arc = [&](float inset) {
                    std::vector<std::pair<float, float>> points;
                    const float outer = piece.radius + piece.width / 2.f, inner = piece.radius - piece.width / 2.f;
                    const float trim = inset / std::max(1.f, piece.radius * k);
                    for (int i = 0; i <= 12; ++i) {
                        const float t = middle - sector / 2.f + trim + (sector - 2.f * trim) * static_cast<float>(i) / 12.f;
                        points.emplace_back(px(ox + outer * std::cos(t)) - std::cos(t) * inset, py(oy + outer * std::sin(t)) - std::sin(t) * inset);
                    }
                    for (int i = 12; i >= 0; --i) {
                        const float t = middle - sector / 2.f + trim + (sector - 2.f * trim) * static_cast<float>(i) / 12.f;
                        points.emplace_back(px(ox + inner * std::cos(t)) + std::cos(t) * inset, py(oy + inner * std::sin(t)) + std::sin(t) * inset);
                    }
                    return points;
                };
                canvas.polygon(arc(0.f), peg ? darker(rgb, 0.5f) : 0xE8E8F0u, peg ? 1.f : 0.5f);
                if (peg) canvas.polygon(arc(1.2f * static_cast<float>(scale)), rgb);
                break;
            }
            case BoardPiece::Kind::Rod:
                canvas.line(px(piece.x), py(piece.y), px(piece.x2), py(piece.y2), 1.5f * static_cast<float>(scale), 0xE8E8F0u, 0.8f);
                break;
            case BoardPiece::Kind::Wall: {
                std::vector<std::pair<float, float>> outline;
                for (const auto &[x, y] : piece.points) outline.emplace_back(px(piece.x + x), py(piece.y + y));
                canvas.polygon(outline, 0xE8E8F0u, 0.35f);
                for (std::size_t i = 0; i < outline.size(); ++i) {
                    const auto &a = outline[i], &b = outline[(i + 1u) % outline.size()];
                    canvas.line(a.first, a.second, b.first, b.second, 1.f * static_cast<float>(scale), 0xFFFFFFu, 0.7f);
                }
                break;
            }
            }
            if (look.paths && piece.moves) {  // a small white ring: it moves
                const float x = px(piece.x), y = py(piece.y), r = 2.f * static_cast<float>(scale);
                canvas.circle(x, y, r, 0xFFFFFFu, 0.9f);
                canvas.circle(x, y, r * 0.5f, 0x202020u, 0.9f);
            }
            if (piece.teleport) {
                canvas.line(px(piece.x), py(piece.y), px(piece.x2), py(piece.y2), 1.f * static_cast<float>(scale), 0x80FFFFu, 0.6f);
                canvas.circle(px(piece.x2), py(piece.y2), 4.f * static_cast<float>(scale), 0x80FFFFu, 0.6f);
            }
        }
    return canvas.image;
}

}  // namespace gayunicorn
