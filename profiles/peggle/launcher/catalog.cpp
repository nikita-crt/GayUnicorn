#include "catalog.hpp"

#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace gayunicorn {

// The program asks for music/opening.at3, music/morning.at3, music/odetojoy.at3 and
// music/beats_%d.at3: the beats are the short loops that play under the boards.
std::vector<MusicTrack> find_music(const std::filesystem::path &folder) {
    static const std::pair<const char *, const char *> kTitles[] = {
        {"opening", "Opening jingle"},
        {"morning", "Morning"},
        {"odetojoy", "Ode to Joy (Extreme Fever)"},
    };
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto &item : std::filesystem::directory_iterator(folder, error)) {
        const std::string extension = item.path().extension().string();
        if (extension == ".at3" || extension == ".AT3") files.push_back(item.path());
    }
    // beats_2 before beats_10.
    const auto number = [](const std::filesystem::path &file) {
        const std::string stem = file.stem().string();
        return stem.rfind("beats_", 0) == 0 ? std::atoi(stem.c_str() + 6) : 0;
    };
    std::sort(files.begin(), files.end(), [&](const auto &a, const auto &b) {
        return std::make_tuple(number(a), a.stem().string()) < std::make_tuple(number(b), b.stem().string());
    });
    std::vector<MusicTrack> tracks;
    for (const auto &[stem, title] : kTitles)
        for (const auto &file : files)
            if (file.stem() == stem) tracks.push_back({-1, title, stem, file});
    for (const auto &file : files) {
        if (std::any_of(tracks.begin(), tracks.end(), [&](const MusicTrack &t) { return t.file == file; })) continue;
        const int beat = number(file);
        tracks.push_back({-1, beat > 0 ? "Beat " + std::to_string(beat) : file.stem().string(), file.stem().string(), file});
    }
    return tracks;
}

}  // namespace gayunicorn
