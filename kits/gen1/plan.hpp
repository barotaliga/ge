// ROOMS AND WALLS: the flat plan a level of this kind of game is drawn on, whatever file it came
// from. Corners; lines between them with a front and a back side; rooms with two heights, two
// pictures and a light. It is what a builder of 3D walls and a machine that moves floors take, so
// it holds no number of any file's: a reader translates its file into the flags below, and a
// room's or a line's `kind` and `tag` are passed through for the game to read.
//
// - **Places** are the engine's fixed point (core/fixed_point.hpp), x east and y north.
// - **Order is kept**: lines are in the file's order, because the order they are tried in decides
//   what a game does.
// - **Two-sided** is asked in two ways, and they are kept apart: by the flag (the picture, shots,
//   sight, sound) and by there being a back side (a body's move). A line that has a back side and
//   no flag keeps both facts; one flagged with no back side is for the reader to mend.
// - **Worked out** by `finish_plan` once a reader has filled the rest: a line's rooms, run, slant
//   and box, and each room's lines, box and middle.
//
// ge:summary Rooms and walls as a flat plan: corners, lines, sides, rooms, each room's lines
// ge:keywords plan room sector wall line side corner line-flags two-sided slant box room-lines
// ge:keywords sound-middle finish_plan room_lines
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/fixed_point.hpp"

namespace ge::gen1 {

using core::Fixed;

// A file's whole units as a place.
constexpr Fixed from_units(int units) { return core::fixed_of(units, core::Over::wrap); }

inline constexpr int kNone = -1;

// Line flags. A bit past these is a game's own, passed through.
inline constexpr uint32_t kBlocks = 1;
inline constexpr uint32_t kBlocksMonsters = 2;
inline constexpr uint32_t kTwoSided = 4;
inline constexpr uint32_t kUpperFromTop = 8;      // the upper picture hangs from the ceiling
inline constexpr uint32_t kLowerFromBottom = 16;  // lower and middle pictures (wall.hpp)
inline constexpr uint32_t kSecretLine = 32;       // drawn on the player's map as a plain wall
inline constexpr uint32_t kStopsSound = 64;
inline constexpr uint32_t kNeverMapped = 128;
inline constexpr uint32_t kAlwaysMapped = 256;

struct Corner {
  Fixed x, y;
};

// Least and greatest x and y.
struct Box {
  Fixed left, bottom, right, top;
};

enum class Slant : uint8_t { along_x, along_y, rising, falling };

struct Line {
  int from = 0, to = 0;  // corners; the front is on the right hand going from -> to
  uint32_t flags = 0;
  int kind = 0, tag = 0;
  int front = 0, back = kNone;            // sides
  int front_room = 0, back_room = kNone;  // the sides' rooms
  Fixed dx, dy;
  Slant slant = Slant::along_x;
  Box box;
};

struct Side {
  Fixed shift_x, shift_y;
  std::string upper, lower, middle;  // picture names, upper case; "-" for none
  int room = 0;
};

struct Room {
  Fixed floor, ceiling;
  std::string floor_picture, ceiling_picture;
  int light = 0;
  int kind = 0, tag = 0;
};

struct RoomLines {
  uint32_t first = 0, count = 0;  // in `Plan::room_line_list`
  Box box;
  Fixed middle_x, middle_y;  // the box's middle: where the room's own sounds come from
};

struct Plan {
  std::vector<Corner> corners;
  std::vector<Line> lines;
  std::vector<Side> sides;
  std::vector<Room> rooms;
  std::vector<RoomLines> room_groups;  // one a room
  std::vector<int> room_line_list;
};

// What is worked out, from corners, sides and the lines' ends and sides, all in range.
void finish_plan(Plan* plan);

// The lines round a room, in the plan's order; one with the room on both sides is there once.
inline std::span<const int> room_lines(const Plan& plan, int room) {
  const RoomLines& g = plan.room_groups[size_t(room)];
  return std::span<const int>(plan.room_line_list).subspan(g.first, g.count);
}

}  // namespace ge::gen1
