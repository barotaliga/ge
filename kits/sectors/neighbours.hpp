// ASKED OF THE ROOMS BESIDE ONE: how high, how low and how light they are. A door opens to just
// under the lowest ceiling beside it, a lift goes down to the lowest floor.
//
// Two rooms are beside each other where a line flagged two-sided joins them; a line with one room
// on both sides makes that room its own neighbour. Every question but `next_floor` starts from a
// value the caller gives and answers it when no neighbour beats it, so each game keeps its own
// answer for a room with no neighbours.
//
// ge:summary Heights, lights and lower wall pictures asked of the rooms beside a room
// ge:keywords neighbours beside adjacent lowest highest next floor ceiling light darkest brightest
// ge:keywords lowest_floor highest_floor next_floor lowest_ceiling highest_ceiling darkest_beside
// ge:keywords brightest_beside shortest_lower room_beyond
// ge:skill sectors
// ge:test tests/sectors_movers_test.cpp
#pragma once

#include <span>

#include "sectors/form.hpp"

namespace ge::sectors {

// The room across a line from `room`; kNone when the line is not flagged two-sided.
inline int room_beyond(const Line& line, int room) {
  if ((line.flags & kTwoSided) == 0) return kNone;
  return line.front_room == room ? line.back_room : line.front_room;
}

Fixed lowest_floor(const Form& form, int room, Fixed start);
Fixed highest_floor(const Form& form, int room, Fixed start);
Fixed lowest_ceiling(const Form& form, int room, Fixed start);
Fixed highest_ceiling(const Form& form, int room, Fixed start);
int darkest_beside(const Form& form, int room, int start);
int brightest_beside(const Form& form, int room, int start);

// The lowest floor beside that is above the room's own, or its own when there is none. Only the
// first `most` lines that lead to a higher floor are asked.
Fixed next_floor(const Form& form, int room, int most);

// The height of the shortest lower wall picture on either side of the lines that join the room to
// others, or `start`. `heights` is by picture number; its first entry counts for a side with no
// picture.
Fixed shortest_lower(const Form& form, int room, std::span<const Fixed> heights, Fixed start);

}  // namespace ge::sectors
