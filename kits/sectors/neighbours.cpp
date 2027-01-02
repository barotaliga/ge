// The questions asked of the rooms beside a room (neighbours.hpp).
//
// ge:summary Walks the lines round a room and keeps the best answer of the rooms across them
// ge:keywords neighbours beside walk best start
// ge:skill sectors
// ge:test tests/sectors_movers_test.cpp
#include "sectors/neighbours.hpp"

#include <algorithm>

namespace ge::sectors {

namespace {

template <class Visit>
void each_beside(const Form& form, int room, Visit&& visit) {
  for (const int line : room_lines(form, room)) {
    const int other = room_beyond(form.lines[size_t(line)], room);
    if (other != kNone) visit(form.rooms[size_t(other)]);
  }
}

}  // namespace

Fixed lowest_floor(const Form& form, int room, Fixed start) {
  each_beside(form, room, [&](const Room& r) { start = std::min(start, r.floor.height); });
  return start;
}

Fixed highest_floor(const Form& form, int room, Fixed start) {
  each_beside(form, room, [&](const Room& r) { start = std::max(start, r.floor.height); });
  return start;
}

Fixed lowest_ceiling(const Form& form, int room, Fixed start) {
  each_beside(form, room, [&](const Room& r) { start = std::min(start, r.ceiling.height); });
  return start;
}

Fixed highest_ceiling(const Form& form, int room, Fixed start) {
  each_beside(form, room, [&](const Room& r) { start = std::max(start, r.ceiling.height); });
  return start;
}

int darkest_beside(const Form& form, int room, int start) {
  each_beside(form, room, [&](const Room& r) { start = std::min(start, r.light); });
  return start;
}

int brightest_beside(const Form& form, int room, int start) {
  each_beside(form, room, [&](const Room& r) { start = std::max(start, r.light); });
  return start;
}

Fixed next_floor(const Form& form, int room, int most) {
  const Fixed own = form.rooms[size_t(room)].floor.height;
  Fixed best = own;
  each_beside(form, room, [&](const Room& r) {
    if (most <= 0 || r.floor.height <= own) return;
    best = best == own ? r.floor.height : std::min(best, r.floor.height);
    most--;
  });
  return best;
}

Fixed shortest_lower(const Form& form, int room, std::span<const Fixed> heights, Fixed start) {
  for (const int i : room_lines(form, room)) {
    const Line& line = form.lines[size_t(i)];
    if (room_beyond(line, room) == kNone) continue;
    for (const int side : {line.front, line.back}) {
      const size_t picture = size_t(form.sides[size_t(side)].lower);
      if (picture < heights.size()) start = std::min(start, heights[picture]);
    }
  }
  return start;
}

}  // namespace ge::sectors
