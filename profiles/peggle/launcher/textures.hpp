#pragma once
// The game's pictures, for the Textures gallery: every GIM texture (Sony's
// format) in Peggle's packages (archive.hpp). They keep the PC game's names
// ("images/ball.jpg"), but every one is a GIM inside.

#include "archive.hpp"
#include "media.hpp"

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace gayunicorn {

enum class TextureGroup { Screens, Levels, Masters, Fonts, Languages, Other };

struct TextureEntry {
    std::string name;            // "peggle/images/ball.jpg": the package and the path
    TextureGroup group{};
    int number{};                // the archive file it is in (the first, when in several)
    std::uint32_t offset{};      // where it starts in that file
    std::uint32_t size{};
    int width{};
    int height{};
    std::string format;          // "16 colours", "256 colours", "16-bit", "32-bit", "PNG"
    int copies{1};               // how many times the packages hold it
};

class TextureLibrary {
public:
    // Reads the whole archive on a thread of its own; `archive` must outlive it.
    explicit TextureLibrary(GameArchive &archive);
    ~TextureLibrary();
    [[nodiscard]] bool ready() const { return ready_; }
    [[nodiscard]] float progress() const { return progress_; }
    // Once ready: by group, then in archive order.
    [[nodiscard]] const std::vector<TextureEntry> &entries() const { return entries_; }
    // The picture, as RGBA. Empty when it cannot be decoded.
    [[nodiscard]] std::optional<Image> decode(const TextureEntry &entry) const;

private:
    void scan();
    GameArchive &archive_;
    std::vector<TextureEntry> entries_;
    std::atomic<bool> ready_{false}, stop_{false};
    std::atomic<float> progress_{0.f};
    std::thread thread_;
};

// A GIM file in memory, as RGBA. Empty when it is not one this can read.
std::optional<Image> decode_gim(const std::uint8_t *data, std::size_t size);
// A PNG of `image`. Empty when it cannot be made.
std::vector<std::uint8_t> encode_png(const Image &image);

}  // namespace gayunicorn
