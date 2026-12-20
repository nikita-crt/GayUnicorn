#pragma once
// What the launcher plays from the disc: Peggle's music, loose ATRAC3plus files
// in USRDIR/music, with titles. The disc has no movies: MovieFile and MovieFolder
// stay for the movie player the launcher shares with Ocean Crab's.

#include <filesystem>
#include <string>
#include <vector>

namespace gayunicorn {

struct MovieFile {
    int number{};
    std::string title;
    std::string note;   // a line for its tooltip
    bool background{};  // one of those that play behind the main page
    std::filesystem::path file;
};

struct MovieFolder {
    std::string title;
    std::vector<MovieFile> movies;
};

struct MusicTrack {
    int number{-1};  // -1 = a loose file (`file`); -2 = the disc's SND0.AT3
    std::string title;
    std::string code;  // the file's own name ("beats_12")
    std::filesystem::path file;
};

// USRDIR/music: the opening jingle, the morning tune, Ode to Joy, then the 62 beats in their order.
std::vector<MusicTrack> find_music(const std::filesystem::path &folder);

}  // namespace gayunicorn
