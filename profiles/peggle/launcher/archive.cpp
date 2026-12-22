#include "archive.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace gayunicorn {
namespace {

namespace fs = std::filesystem;

std::uint32_t big32(const std::uint8_t *p) {
    return (std::uint32_t{p[0]} << 24u) | (std::uint32_t{p[1]} << 16u) | (std::uint32_t{p[2]} << 8u) | std::uint32_t{p[3]};
}

// The packages in the order the launcher lists them: the game's own first.
constexpr const char *kPackages[] = {"peggle", "data", "en", "fr", "de", "it", "es"};

}  // namespace

std::string lower_name(std::string_view text) {
    std::string out(text);
    for (char &c : out) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    return out;
}

// An XPR2 package (all numbers big-endian):
//   0x00 "XPR2"   0x04 u32 header size   0x08, 0x0C  0   0x10 u32 files
//   0x14 then 16 bytes per file: "USER", u32 offset, u32 size, u32 name offset
// Offsets (of the data and of the names, which end with a zero) count from 0x10.
GameArchive::GameArchive(const fs::path &usrdir) {
    for (const char *package : kPackages) {
        const fs::path file = usrdir / "data" / (std::string(package) + ".xpr");
        std::ifstream stream(file, std::ios::binary);
        std::uint8_t head[20];
        if (!stream.read(reinterpret_cast<char *>(head), sizeof head) || std::memcmp(head, "XPR2", 4) != 0) continue;
        const std::uint32_t header = big32(head + 4), count = big32(head + 16);
        if (header > (64u << 20u) || count > 100000u || 20u + std::uint64_t{count} * 16u > header + 16u) continue;
        std::vector<std::uint8_t> bytes(header + 16u);
        stream.seekg(0);
        if (!stream.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) continue;
        const int part = static_cast<int>(parts_.size());
        parts_.push_back(file);
        names_.emplace_back(package);
        for (std::uint32_t i = 0u; i < count; ++i) {
            const std::uint8_t *at = bytes.data() + 20u + i * 16u;
            ArchiveEntry entry;
            entry.part = part;
            entry.offset = 0x10u + std::uint64_t{big32(at + 4)};
            entry.size = big32(at + 8);
            const std::uint32_t name = 0x10u + big32(at + 12);
            if (name >= bytes.size()) continue;
            entry.name.assign(reinterpret_cast<const char *>(bytes.data() + name), strnlen(reinterpret_cast<const char *>(bytes.data() + name), bytes.size() - name));
            std::replace(entry.name.begin(), entry.name.end(), '\\', '/');
            entries_.push_back(std::move(entry));
        }
        streams_.push_back(std::move(stream));
    }
    if (entries_.empty()) throw std::runtime_error("USRDIR/data/peggle.xpr is missing or is not the game's archive.");
    for (std::size_t i = 0u; i < entries_.size(); ++i) {
        ArchiveEntry &entry = entries_[i];
        entry.number = static_cast<int>(i);
        std::ifstream &stream = streams_[entry.part];
        stream.clear();
        stream.seekg(static_cast<std::streamoff>(entry.offset));
        stream.read(entry.magic.data(), 4);
    }
}

const ArchiveEntry *GameArchive::find(int number) const {
    return number >= 0 && number < static_cast<int>(entries_.size()) ? &entries_[static_cast<std::size_t>(number)] : nullptr;
}

const ArchiveEntry *GameArchive::find(std::string_view part, std::string_view name) const {
    std::string wanted = lower_name(name);
    std::replace(wanted.begin(), wanted.end(), '\\', '/');
    for (const ArchiveEntry &entry : entries_)
        if (names_[entry.part] == part && lower_name(entry.name) == wanted) return &entry;
    return nullptr;
}

std::vector<std::uint8_t> GameArchive::read(const ArchiveEntry &entry) { return read(entry, 0u, entry.size); }

std::vector<std::uint8_t> GameArchive::read(const ArchiveEntry &entry, std::uint32_t offset, std::uint32_t size) {
    if (offset > entry.size || size > entry.size - offset) return {};
    const std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::uint8_t> bytes(size);
    std::ifstream &stream = streams_[entry.part];
    stream.clear();
    stream.seekg(static_cast<std::streamoff>(entry.offset + offset));
    if (!stream.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) return {};
    return bytes;
}

}  // namespace gayunicorn
