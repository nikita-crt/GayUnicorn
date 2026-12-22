#pragma once
// The museum's Text room: every line of Peggle's text in its five languages
// (docs/formats/peggle.md). Each language package (en.xpr, fr.xpr...) has a
// strings.xml: <String _locID="English text">translation</String>. The game
// looks a line up by its English text, the PC game's: the boards' names, the
// masters' tips and the trophies come from peggle.xpr's .cfg files in English,
// and strings.xml translates them the same way.
// In the text, "\n" breaks a line, ^RRGGBB^ ... ^oldclr^ colours words, and
// {Cross}, {Circle}, {Triangle}, {Square} are the PSP's buttons.

#include "archive.hpp"

#include <array>
#include <string>
#include <vector>

namespace gayunicorn {

constexpr int kLanguages = 5;
extern const char *const kLanguageNames[kLanguages];  // English, French, German, Italian, Spanish

struct TextLine {
    int record{};      // its place in the book, from 1
    std::string key;   // the English text the game looks it up by, as stored
    std::array<std::string, kLanguages> text;  // UTF-8, buttons as U+E001 circle, U+E002 cross, U+E003 triangle, U+E004 square
};

struct TextBook {
    std::string title, about;
    std::string file;  // where it is: "peggle/levels/stages.cfg"
    std::vector<TextLine> lines;
};

// The boards, the masters, the trophies, then the rest of strings.xml.
std::vector<TextBook> read_texts(GameArchive &archive);

struct UnusedString {
    std::string note;  // the comment's other words, or the section it is in
    std::string text;  // as it would show
};
// Lines in the English strings.xml that the developers turned off by putting them in comments.
std::vector<UnusedString> read_unused_strings(GameArchive &archive);

// The text with the buttons written out ("(Circle)"), for lists and files.
std::string plain_text(const std::string &text);

}  // namespace gayunicorn
