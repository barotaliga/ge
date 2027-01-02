// The setters of a form in play and its list of changes (change.hpp).
//
// ge:summary Sets heights, pictures, shifts and lights and writes each change down
// ge:keywords change news cursor forget set
// ge:skill sectors
// ge:test tests/sectors_change_test.cpp
#include "sectors/change.hpp"

#include <algorithm>

namespace ge::sectors {

namespace {

template <class T>
bool put(T& to, T value, Changes& changes, What what, int of) {
  if (to == value) return false;
  to = value;
  changes.list.push_back({what, of});
  return true;
}

Surface& surface(Form& form, int room, Plane plane) {
  Room& r = form.rooms[size_t(room)];
  return plane == Plane::floor ? r.floor : r.ceiling;
}

}  // namespace

bool set_height(Form& form, Changes& changes, int room, Plane plane, Fixed height) {
  return put(surface(form, room, plane).height, height, changes,
             plane == Plane::floor ? What::floor_height : What::ceiling_height, room);
}

bool set_surface_picture(Form& form, Changes& changes, int room, Plane plane, int picture) {
  return put(surface(form, room, plane).picture, picture, changes,
             plane == Plane::floor ? What::floor_picture : What::ceiling_picture, room);
}

bool set_light(Form& form, Changes& changes, int room, int light) {
  return put(form.rooms[size_t(room)].light, light, changes, What::light, room);
}

bool set_side_picture(Form& form, Changes& changes, int side, Part part, int picture) {
  Side& s = form.sides[size_t(side)];
  int& to = part == Part::upper ? s.upper : part == Part::lower ? s.lower : s.middle;
  return put(to, picture, changes, What::side_picture, side);
}

bool set_side_shift(Form& form, Changes& changes, int side, Fixed x, Fixed y) {
  Side& s = form.sides[size_t(side)];
  if (s.shift_x == x && s.shift_y == y) return false;
  s.shift_x = x;
  s.shift_y = y;
  changes.list.push_back({What::side_shift, side});
  return true;
}

News news_since(const Changes& changes, uint64_t* cursor) {
  const uint64_t end = changes.dropped + changes.list.size();
  const bool whole = *cursor < changes.dropped;
  const size_t from =
      whole ? changes.list.size() : size_t(std::min(*cursor, end) - changes.dropped);
  *cursor = end;
  return {std::span<const Change>(changes.list).subspan(from), whole};
}

void forget(Changes* changes, uint64_t before) {
  if (before <= changes->dropped) return;
  const uint64_t count = std::min<uint64_t>(before - changes->dropped, changes->list.size());
  changes->list.erase(changes->list.begin(), changes->list.begin() + std::ptrdiff_t(count));
  changes->dropped += count;
}

}  // namespace ge::sectors
