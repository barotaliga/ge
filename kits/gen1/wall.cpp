// The edges wall pictures hang from (wall.hpp).
//
// ge:summary Hangs each line's upper, lower and middle picture by the line's flags
// ge:keywords wall pegging hang upper lower middle sky
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#include "gen1/wall.hpp"

namespace ge::gen1 {

namespace {

using sectors::Edge;

bool both_sky(const sectors::Form& form, const sectors::Line& line) {
  return line.back_room != sectors::kNone &&
         is_sky(form, form.rooms[size_t(line.front_room)].ceiling) &&
         is_sky(form, form.rooms[size_t(line.back_room)].ceiling);
}

}  // namespace

void hang_pictures(sectors::Form* form) {
  for (sectors::Line& line : form->lines) {
    const bool top = (line.flags & kUpperFromTop) != 0;
    const bool bottom = (line.flags & kLowerFromBottom) != 0;
    // Over the opening: its last row on the opening's top, or its first on the ceiling.
    line.upper = {top ? Edge::ceiling : Edge::back_ceiling, !top};
    // Under it: its first row on the step, or hung from the ceiling above.
    line.lower = {!bottom                 ? Edge::back_floor
                  : both_sky(*form, line) ? Edge::back_ceiling
                                          : Edge::ceiling,
                  false};
    // A wall with no opening, and a see-through picture in one: hung from the top, or stood on the
    // bottom.
    if (line.back == sectors::kNone) {
      line.middle = {bottom ? Edge::floor : Edge::ceiling, bottom};
    } else {
      line.middle = {bottom ? Edge::higher_floor : Edge::lower_ceiling, bottom};
    }
  }
}

}  // namespace ge::gen1
