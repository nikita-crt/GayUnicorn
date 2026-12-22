#pragma once
// Peggle's game archives (docs/formats/peggle.md): USRDIR/data/*.xpr, each an
// "XPR2" package of named files. peggle.xpr has the game's own data (pictures,
// sounds, levels, fonts), data.xpr the levels' backgrounds and the story's
// pictures, and en/de/es/fr/it.xpr one language each (its text and the pictures
// with words on them). The launcher reads them all as one list.

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace gayunicorn {

struct ArchiveEntry {
    int number{};                  // its place in the list of every package's files
    int part{};                    // which package (GameArchive::part_name)
    std::string name;              // its path in the package, with forward slashes: "images/ball.jpg"
    std::uint64_t offset{};        // bytes into the package
    std::uint32_t size{};
    std::array<char, 4> magic{};   // its first four bytes: "MIG." (a GIM picture), "VAGp" (a sound)...
    [[nodiscard]] bool is(const char *four) const { return std::string(magic.data(), 4) == four; }
};

class GameArchive {
public:
    // Throws std::runtime_error when no package can be read.
    explicit GameArchive(const std::filesystem::path &usrdir);
    [[nodiscard]] const std::vector<ArchiveEntry> &entries() const { return entries_; }
    [[nodiscard]] const ArchiveEntry *find(int number) const;
    // By package ("peggle", "data", "en"...) and path; the path's case does not matter.
    [[nodiscard]] const ArchiveEntry *find(std::string_view part, std::string_view name) const;
    [[nodiscard]] const std::string &part_name(const ArchiveEntry &entry) const { return names_[entry.part]; }
    [[nodiscard]] const std::filesystem::path &part_path(const ArchiveEntry &entry) const { return parts_[entry.part]; }
    // "peggle/images/ball.jpg": the package and the path, for lists.
    [[nodiscard]] std::string full_name(const ArchiveEntry &entry) const { return names_[entry.part] + "/" + entry.name; }
    // The whole file. Empty when it cannot be read.
    [[nodiscard]] std::vector<std::uint8_t> read(const ArchiveEntry &entry);
    // `size` bytes of it, from `offset`. Empty when they cannot be read.
    [[nodiscard]] std::vector<std::uint8_t> read(const ArchiveEntry &entry, std::uint32_t offset, std::uint32_t size);

private:
    std::vector<std::filesystem::path> parts_;
    std::vector<std::string> names_;
    std::vector<std::ifstream> streams_;
    std::vector<ArchiveEntry> entries_;
    std::mutex mutex_;
};

// Lower case, for comparing names.
std::string lower_name(std::string_view text);

}  // namespace gayunicorn
