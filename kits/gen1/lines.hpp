// LINES THAT ANSWER: the line a body uses, the picture of a switch and its way back, walls that
// slide. What a line's kind starts is the game's table; this finds the line and shows that it
// was set off.
//
// - **Use** reaches 64 units ahead of the body's middle. The nearest line with a kind answers and
//   ends the search, whatever its kind is for; on the way a closed line without one is a plain
//   wall.
// - **A switch** is a line with one of the switch pictures on its front. The list of pictures goes
//   before the place on the wall, and only the first hit changes. One used again and again goes
//   back after 35 tics; pressed again before that it goes back at once, and its count runs on.
// - **Its sound** comes from wherever the first of the kept returns is, not from this line, and
//   the sound of a return from the middle of the map: one of the generation's slips, kept.
//
// ge:summary The line a body uses, switch pictures pressed and returned, and walls that slide
// ge:keywords use line switch button press return slide scroll wall grunt use_ahead press_switch
// ge:keywords return_switches slide_walls switchpictures
// ge:skill gen1
// ge:test tests/gen1_lines_test.cpp
#pragma once

#include <cstdint>

#include "gen1/play.hpp"

namespace ge::gen1 {

inline constexpr int kUseRange = 64;
inline constexpr int kPressedTics = 35;
inline constexpr int kMostPressed = 16;

struct Used {
  enum class What : uint8_t { nothing, wall, line };
  What what = What::nothing;
  int line = kNone;
  bool from_back = false;
};
Used use_ahead(Level& level, const Body& body);

// Changes the line's switch picture; `returns`: for a while only. False when it shows none.
bool press_switch(Play& play, int line, bool returns);
// A tic of the switches on their way back.
void return_switches(Play& play);

// A tic of the sliding walls: one unit to the left for each whose line still has `kind`.
void slide_walls(Play& play, int kind);

}  // namespace ge::gen1
