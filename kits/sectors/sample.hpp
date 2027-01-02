// A MADE-UP LEVEL for tests and the lab, and the builder it is made with: rooms given as loops of
// corners, joined where two of them share an edge.
//
// ge:summary A made-up level of rooms: hall with a pillar, a lift, a shut door and an open yard
// ge:keywords sample fixture level rooms loops builder hall pillar lift door yard add_loop
// ge:skill sectors testing
// ge:test tests/sectors_form_test.cpp
#pragma once

#include <array>
#include <span>

#include "sectors/form.hpp"

namespace ge::sectors {

// A loop of whole-unit corners round a room, added to the form: clockwise round the room, the other
// way round a hole in it. An edge that another loop has in the other direction becomes that
// line's back side, with `over` and `under` as the pictures of its steps; any other edge becomes a
// one-sided line with `wall`.
struct LoopPictures {
  int wall = kNoPicture, over = kNoPicture, under = kNoPicture;
};
void add_loop(Form* form, int room, std::span<const std::array<int, 2>> corners,
              const LoopPictures& pictures);

// Rooms of the sample.
inline constexpr int kHall = 0, kLift = 1, kDoor = 2, kYard = 3;

// A hall 512 by 384 with a pillar; a lift against its north wall, 64 up; a doorway in its east
// wall, shut; and a yard behind it under the open sky, its floor 24 down. Finished, and with no
// faults.
Form sample_form();

}  // namespace ge::sectors
