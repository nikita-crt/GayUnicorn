#pragma once
// Peggle's boards (docs/formats/peggle.md): peggle.xpr's levels/<name>.dat
// lists a board's pieces (pegs, bricks, walls, teleports), levels/stages.cfg
// puts them in stages with their names, and data.xpr has each board's
// background (levels/<name>.jpg) and the game's own small pictures of them
// (levels/cached_thumbnails/). The launcher draws a board as the game lays it
// out at the start: the pieces that move are drawn where they start.

#include "archive.hpp"
#include "media.hpp"

#include <optional>
#include <string>
#include <vector>

namespace gayunicorn {

enum class PegColour { None, Blue, Orange, Purple, Green };

struct BoardPiece {
    enum class Kind { Peg, Brick, CurvedBrick, Rod, Wall };
    Kind kind{};
    PegColour colour{};      // None: not a peg (a wall, a bumper...)
    bool moves{};            // it follows a path in the game
    bool teleport{};         // the entrance of a teleport (`to` is where it leads)
    float x{}, y{};          // its middle, in board units (the PC game's 800x600)
    float radius{10.f};      // pegs; curved bricks: the circle the brick follows
    float length{}, width{}; // bricks
    float angle{};           // bricks, in degrees, counterclockwise from right
    float sector{};          // curved bricks: how much of the circle, in degrees
    float x2{}, y2{};        // rods: the other end; teleports: where they lead
    std::vector<std::pair<float, float>> points;  // walls: the outline, from (x, y)
};

struct Board {
    int version{};
    std::vector<BoardPiece> pieces;
    int unread{};  // pieces of kinds the launcher does not know (skipped)
    [[nodiscard]] int count(PegColour colour) const;
};

struct BoardInfo {
    std::string file;      // "plinko", as in peggle.xpr's levels/plinko.dat
    std::string name;      // "Birdy's Crib"; the file's name when the stage does not give one
    int stage{};           // 1-11; 0 = in no stage
    std::string stage_name;  // "Multiball": the magic power the stage teaches
    std::string master;      // "Jimmy Lightning"
    bool in_game{};          // stages.cfg mentions it (outside comments)
};

// Every .dat in peggle.xpr, those in the stages first and in their order.
std::vector<BoardInfo> list_boards(GameArchive &archive);
// Empty, with `error`, when the file cannot be read.
std::optional<Board> read_board(GameArchive &archive, const std::string &file, std::string &error);

struct BoardLook {
    int scale{3};          // the background's pixels, so many times
    bool background{true};
    bool walls{true};      // pieces that are not pegs
    bool paths{true};      // mark the pieces that move
};
// The board as a picture: the background (288x256 on the disc) with the pieces over it.
Image draw_board(GameArchive &archive, const std::string &file, const Board &board, const BoardLook &look);
// The game's own little picture of the board (levels/cached_thumbnails/<file>.jpg), when there is one.
std::optional<Image> board_thumbnail(GameArchive &archive, const std::string &file);

}  // namespace gayunicorn
