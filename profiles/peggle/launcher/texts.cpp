#include "texts.hpp"

#include <map>
#include <set>
#include <string_view>

namespace gayunicorn {

const char *const kLanguageNames[kLanguages] = {"English", "French", "German", "Italian", "Spanish"};

namespace {

constexpr const char *kPackages[kLanguages] = {"en", "fr", "de", "it", "es"};

void put_utf8(std::string &out, std::uint32_t c) {
    if (c < 0x80u) {
        out += static_cast<char>(c);
    } else if (c < 0x800u) {
        out += static_cast<char>(0xC0u | (c >> 6u));
        out += static_cast<char>(0x80u | (c & 63u));
    } else if (c < 0x10000u) {
        out += static_cast<char>(0xE0u | (c >> 12u));
        out += static_cast<char>(0x80u | ((c >> 6u) & 63u));
        out += static_cast<char>(0x80u | (c & 63u));
    } else {
        out += static_cast<char>(0xF0u | (c >> 18u));
        out += static_cast<char>(0x80u | ((c >> 12u) & 63u));
        out += static_cast<char>(0x80u | ((c >> 6u) & 63u));
        out += static_cast<char>(0x80u | (c & 63u));
    }
}

// &amp; &lt; &gt; &quot; &apos; &#233; &#xE9;
std::string xml_text(std::string_view in) {
    std::string out;
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '&') {
            out += in[i];
            continue;
        }
        const std::size_t end = in.find(';', i);
        if (end == std::string_view::npos || end - i > 10u) {
            out += in[i];
            continue;
        }
        const std::string_view name = in.substr(i + 1u, end - i - 1u);
        if (name == "amp") out += '&';
        else if (name == "lt") out += '<';
        else if (name == "gt") out += '>';
        else if (name == "quot") out += '"';
        else if (name == "apos") out += '\'';
        else if (!name.empty() && name[0] == '#')
            put_utf8(out, static_cast<std::uint32_t>(std::stoul(std::string(name.substr(name[1] == 'x' ? 2u : 1u)), nullptr, name[1] == 'x' ? 16 : 10)));
        else out += std::string(in.substr(i, end - i + 1u));
        i = end;
    }
    return out;
}

// Without its comments (one sits inside the licence's text).
std::string without_comments(std::string_view in) {
    std::string out;
    for (std::size_t i = 0;;) {
        const std::size_t open = in.find("<!--", i);
        if (open == std::string_view::npos) return out + std::string(in.substr(i));
        out += in.substr(i, open - i);
        const std::size_t close = in.find("-->", open);
        if (close == std::string_view::npos) return out;
        i = close + 3u;
    }
}

std::string trimmed(std::string text) {
    const std::size_t a = text.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return text.substr(a, text.find_last_not_of(" \t\r\n") - a + 1u);
}

// As the game shows it: "\n" breaks the line, the colours go, the buttons are drawn.
std::string shown(std::string_view key) {
    static const std::pair<const char *, std::uint32_t> kButtons[] = {
        {"{Circle}", 0xE001}, {"{Cross}", 0xE002}, {"{Triangle}", 0xE003}, {"{Square}", 0xE004}};
    std::string out;
    for (std::size_t i = 0; i < key.size(); ++i) {
        if (key[i] == '\\' && i + 1u < key.size() && key[i + 1u] == 'n') {
            out += '\n';
            ++i;
            continue;
        }
        if (key[i] == '^') {  // ^RRGGBB^ or ^oldclr^
            const std::size_t end = key.find('^', i + 1u);
            if (end != std::string_view::npos && end - i <= 8u) {
                i = end;
                continue;
            }
        }
        bool button = false;
        for (const auto &[name, code] : kButtons)
            if (key.substr(i).rfind(name, 0) == 0) {
                put_utf8(out, code);
                i += std::string_view(name).size() - 1u;
                button = true;
                break;
            }
        if (!button) out += key[i];
    }
    return out;
}

struct Strings {
    std::map<std::string, std::string> by_key;  // English text -> this language's, as stored
    std::vector<std::pair<std::string, std::string>> order;  // key, section (English only)
    std::vector<UnusedString> unused;
};

Strings read_strings(GameArchive &archive, const char *package) {
    Strings strings;
    const ArchiveEntry *entry = archive.find(package, "strings.xml");
    if (entry == nullptr) return strings;
    const std::vector<std::uint8_t> bytes = archive.read(*entry);
    const std::string_view all(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    std::string section;
    std::size_t at = 0;
    while (true) {
        const std::size_t comment = all.find("<!--", at), string = all.find("<String", at);
        if (string == std::string_view::npos && comment == std::string_view::npos) break;
        if (comment < string) {
            const std::size_t close = all.find("-->", comment);
            if (close == std::string_view::npos) break;
            const std::string_view inside = all.substr(comment + 4u, close - comment - 4u);
            if (const std::size_t turned_off = inside.find("<String"); turned_off != std::string_view::npos) {
                const std::size_t open_end = inside.find('>', turned_off), end = inside.find("</String>", turned_off);
                if (open_end != std::string_view::npos && end != std::string_view::npos && open_end < end)
                    strings.unused.push_back({trimmed(std::string(inside.substr(end + 9u))).empty() ? section : trimmed(std::string(inside.substr(end + 9u))),
                                              shown(xml_text(trimmed(std::string(inside.substr(open_end + 1u, end - open_end - 1u)))))});
            } else if (all.substr(at, comment - at).find('\n') != std::string_view::npos || at == 0u) {
                section = trimmed(std::string(inside));  // a comment on a line of its own names what follows
            }
            at = close + 3u;
            continue;
        }
        const std::size_t key_at = all.find("_locID=\"", string), open_end = all.find('>', string);
        const std::size_t end = all.find("</String>", string);
        if (key_at == std::string_view::npos || open_end == std::string_view::npos || end == std::string_view::npos) break;
        const std::size_t key_end = all.find('"', key_at + 8u);
        const std::string key = xml_text(all.substr(key_at + 8u, key_end - key_at - 8u));
        const std::string text = xml_text(trimmed(without_comments(all.substr(open_end + 1u, end - open_end - 1u))));
        if (!strings.by_key.contains(key)) strings.order.emplace_back(key, section);
        strings.by_key[key] = text;
        at = end + 9u;
    }
    return strings;
}

// The quoted texts of a .cfg file's lines that start with one of `fields`
// ("Desc:"), as stored (the game looks them up as they are). `bare`: also an
// unquoted last value (stages.cfg's "Level: Level1, Peggleland").
std::vector<std::string> cfg_texts(GameArchive &archive, const char *name, const std::set<std::string> &fields, bool bare) {
    std::vector<std::string> out;
    const ArchiveEntry *entry = archive.find("peggle", name);
    if (entry == nullptr) return out;
    const std::vector<std::uint8_t> bytes = archive.read(*entry);
    const std::string all(bytes.begin(), bytes.end());
    std::size_t at = 0;
    while (at < all.size()) {
        std::size_t end = all.find('\n', at);
        if (end == std::string::npos) end = all.size();
        const std::string line = trimmed(all.substr(at, end - at));
        at = end + 1u;
        const std::size_t space = line.find_first_of(" \t:");
        const std::string field = line.substr(0, line.find(':') != std::string::npos ? line.find(':') + 1u : space);
        if (!fields.contains(field) && !fields.contains(line.substr(0, space))) continue;
        bool quoted = false;
        for (std::size_t q = line.find('"'); q != std::string::npos; q = line.find('"', q + 1u)) {
            std::size_t close = q + 1u;
            while (close < line.size() && !(line[close] == '"' && line[close - 1u] != '\\')) ++close;
            if (close >= line.size()) break;
            out.push_back(line.substr(q + 1u, close - q - 1u));
            quoted = true;
            q = close;
        }
        if (!quoted && bare)
            if (const std::size_t comma = line.rfind(','); comma != std::string::npos) out.push_back(trimmed(line.substr(comma + 1u)));
    }
    return out;
}

}  // namespace

std::vector<TextBook> read_texts(GameArchive &archive) {
    std::array<Strings, kLanguages> languages;
    for (int l = 0; l < kLanguages; ++l) languages[l] = read_strings(archive, kPackages[l]);
    std::set<std::string> used;
    const auto line_of = [&](const std::string &key, int record) {
        TextLine line{record, key, {}};
        for (int l = 0; l < kLanguages; ++l) {
            const auto found = languages[l].by_key.find(key);
            line.text[l] = shown(found != languages[l].by_key.end() ? found->second : (l == 0 ? key : std::string()));
        }
        return line;
    };
    std::vector<TextBook> books;
    const auto book = [&](const char *title, const char *about, const std::string &file, const std::vector<std::string> &keys) {
        TextBook b{title, about, file, {}};
        for (const std::string &key : keys)
            if (!key.empty() && used.insert(key).second) b.lines.push_back(line_of(key, static_cast<int>(b.lines.size()) + 1));
        if (!b.lines.empty()) books.push_back(std::move(b));
    };
    book("Boards and lessons", "The stages: each board's name, and what the masters say before and between them.",
         "peggle/levels/stages.cfg", cfg_texts(archive, "levels/stages.cfg", {"Level:", "Dialog:", "StageDialog:"}, true));
    book("The masters", "Each Peggle master's magic power, and the tips they give.", "peggle/characters/characters.cfg",
         cfg_texts(archive, "characters/characters.cfg", {"Desc:", "Tip:", "Name:"}, false));
    book("Trophies", "The trophy pages and what each trophy asks for.", "peggle/levels/trophy.cfg",
         cfg_texts(archive, "levels/trophy.cfg", {"Page", "Trophy", "Desc:", "SmallDesc:"}, false));
    std::vector<std::string> rest;
    for (const auto &[key, section] : languages[0].order) rest.push_back(key);
    book("Menus and messages", "Everything else in strings.xml: the menus, the help, the scores, the duels, the "
         "loading screens' phrases and the credits.", "en/strings.xml (and fr, de, it, es)", rest);
    return books;
}

std::vector<UnusedString> read_unused_strings(GameArchive &archive) { return read_strings(archive, "en").unused; }

std::string plain_text(const std::string &text) {
    static const char *const kNames[] = {"(Circle)", "(Cross)", "(Triangle)", "(Square)"};
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c == 0xEEu && i + 2u < text.size() && static_cast<unsigned char>(text[i + 1u]) == 0x80u) {
            const int which = static_cast<unsigned char>(text[i + 2u]) - 0x81;
            if (which >= 0 && which < 4) {
                out += kNames[which];
                i += 2u;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

}  // namespace gayunicorn
