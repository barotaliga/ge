// ROOMS AND WALLS: a level as a flat plan, whatever file it came from. Corners; lines between them
// with a front and a back side; rooms with a floor, a ceiling and a light. The 3D converter, the
// machine that moves floors and a game's own move all stand on it, so it holds no file's words: a
// reader translates, and passes a `kind` and a `tag` through for its game to read.
//
// - **Places** are the engine's fixed point (core/fixed_point.hpp), x east, y north, heights up.
// - **Order is kept**: lines are in the reader's order, because the order they are tried in
//   decides what a game does.
// - **Two-sided** is asked in two ways, kept apart: by the flag (the picture, shots, sight, sound)
//   and by there being a back side (a body's move). A line may have a back side and no flag.
// - **Pictures** are numbers into `Form::pictures`, so a change of picture is a change of a number.
//   Walls and floors are two lists of names in some games, so a name has its kind beside it.
// - **Where a wall's picture hangs** is told by the edge it hangs from (`Hang`), so it is right at
//   every height the rooms move to.
// - **Worked out** by `finish_form` once a reader has filled the rest: a line's rooms, run, slant
//   and box, and each room's lines, box and middle.
//
// ROOM LEFT, for games to come: a floor or a ceiling may slope (`Surface::slope`), and a room may
// be joined to one above or below it. Nothing but `height_at` and the check reads them yet: whoever
// cannot take one asks `is_plain` and refuses by name.
//
// ge:summary Rooms and walls in one neutral form: corners, lines, sides, rooms, hanging pictures
// ge:keywords form plan room sector wall line side corner line-flags two-sided slant box room-lines
// ge:keywords hang pegging slope portal room-over-room picture-number sky sound-middle
// ge:keywords finish_form room_lines picture_number picture_top height_at is_plain
// ge:skill sectors
// ge:test tests/sectors_form_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/fixed_point.hpp"

namespace ge::sectors {

using core::Fixed;

inline constexpr int kNone = -1;
inline constexpr int kNoPicture = 0;

// Line flags. Every other bit is the reader's own, passed through.
inline constexpr uint32_t kBlocks = 1;
inline constexpr uint32_t kBlocksMonsters = 2;
inline constexpr uint32_t kTwoSided = 4;
inline constexpr uint32_t kSecretLine = 32;  // drawn on the player's map as a plain wall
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

// The edge of an opening a wall's picture is held to. "Back" is the room behind the line, as seen
// from the side looked at.
enum class Edge : uint8_t {
  ceiling,
  floor,
  back_ceiling,
  back_floor,
  lower_ceiling,  // the lower of the two ceilings: an opening's top
  higher_floor,   // the higher of the two floors: an opening's bottom
};

// The picture's first row is at the edge, or its last one stands on it.
struct Hang {
  Edge edge = Edge::ceiling;
  bool stands = false;
  friend bool operator==(Hang, Hang) = default;
};

enum class Slant : uint8_t { along_x, along_y, rising, falling };

struct Line {
  int from = 0, to = 0;  // corners; the front is on the right hand going from -> to
  uint32_t flags = 0;
  int kind = 0, tag = 0;
  int front = 0, back = kNone;  // sides; lines may share one
  Hang upper, lower, middle;    // over an opening, under it, and the wall itself or a grate
  // Worked out.
  int front_room = 0, back_room = kNone;
  Fixed dx, dy;
  Slant slant = Slant::along_x;
  Box box;
};

struct Side {
  Fixed shift_x, shift_y;  // the pictures moved left and up
  int upper = kNoPicture, lower = kNoPicture, middle = kNoPicture;
  int room = 0;
};

// How much a surface rises for each unit east and north, from the place where it is at its height.
struct Slope {
  Fixed rise_x, rise_y;
  Corner from;
};

struct Surface {
  Fixed height;
  int picture = kNoPicture;
  Slope slope;
};

struct Room {
  Surface floor, ceiling;
  int light = 0;  // 0 dark to 255 full
  int kind = 0, tag = 0;
  int below = kNone, above = kNone;  // rooms joined through this floor and this ceiling
};

struct RoomLines {
  uint32_t first = 0, count = 0;  // in `Form::room_line_list`
  Box box;
  Corner middle;  // the box's middle: where the room's own sounds come from
};

enum class PictureKind : uint8_t { wall, floor };

struct PictureName {
  std::string name;
  PictureKind kind = PictureKind::wall;
};

struct Form {
  std::vector<Corner> corners;
  std::vector<Line> lines;
  std::vector<Side> sides;
  std::vector<Room> rooms;
  std::vector<PictureName> pictures = std::vector<PictureName>(1);  // [kNoPicture] is none
  int sky = kNoPicture;  // the picture that stands for the open sky
  // Worked out.
  std::vector<RoomLines> room_groups;  // one a room
  std::vector<int> room_line_list;
};

// The number of a picture, which is added when it is new. An empty name is no picture.
int picture_number(Form* form, std::string_view name, PictureKind kind);

// What is worked out, from corners, sides and the lines' ends and sides, all in range
// (`check_form` in check.hpp tells when they are not).
void finish_form(Form* form);

// The lines round a room, in the form's order; one with the room on both sides is there once.
inline std::span<const int> room_lines(const Form& form, int room) {
  const RoomLines& g = form.room_groups[size_t(room)];
  return std::span<const int>(form.room_line_list).subspan(g.first, g.count);
}

inline bool is_sky(const Form& form, const Surface& s) {
  return s.picture == form.sky && form.sky != kNoPicture;
}

// The height of a surface over a place.
Fixed height_at(const Surface& s, Corner place);

// The height a wall picture's first row is at, for a picture this high. A row of it is then
// `picture_top + side.shift_y - height`, and a row past its end repeats. Heights are the surfaces'
// own (a slope's at its `from`); `back` is the room behind the line, or the same room again.
Fixed picture_top(Hang hang, const Room& room, const Room& back, Fixed picture_height);

// Whether a room is flat and joined to none above or below it.
bool is_plain(const Room& room);

}  // namespace ge::sectors
