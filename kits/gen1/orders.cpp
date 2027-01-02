// An order's goals worked out and its movers made; the searches of stairs and ring (orders.hpp).
//
// ge:summary Works out goals, starts movers by tag, and finds the rooms of stairs and ring
// ge:keywords order goal start tag stairs ring search lowest-picture listed
// ge:skill gen1
// ge:test tests/gen1_orders_test.cpp
#include "gen1/orders.hpp"

#include <algorithm>

#include "sectors/neighbours.hpp"

namespace ge::gen1 {

namespace {

using sectors::Form;
using sectors::Mover;

// With no neighbour a highest floor is this, and a highest ceiling 0.
constexpr Fixed kDeepest = from_units(-500);
constexpr int kMostHigher = 20;

Fixed measured(const Play& play, int room, From from) {
  const Form& form = play.level.map.form;
  const Fixed floor = form.rooms[size_t(room)].floor.height;
  switch (from) {
    case From::nowhere:
    case From::own_floor:
      return floor;
    case From::own_ceiling:
      return form.rooms[size_t(room)].ceiling.height;
    case From::lowest_floor:
      return sectors::lowest_floor(form, room, floor);
    case From::highest_floor:
      return sectors::highest_floor(form, room, kDeepest);
    case From::next_floor:
      return sectors::next_floor(form, room, kMostHigher);
    case From::lowest_ceiling:
      return sectors::lowest_ceiling(form, room, core::kFixedMax);
    case From::highest_ceiling:
      return sectors::highest_ceiling(form, room, {});
    case From::shortest_lower:
      return floor + sectors::shortest_lower(form, room, play.picture_heights, core::kFixedMax);
  }
  return floor;
}

// The picture and the kind of a room beside whose floor is at `goal`. The count of lines to look at
// is that of the room last looked at, so the search may end early or run on into the lines of
// the rooms that follow; maps show the difference.
void take_lowest(const Form& form, Mover& m, Fixed goal) {
  const sectors::RoomLines& own = form.room_groups[size_t(m.room)];
  m.picture = form.rooms[size_t(m.room)].floor.picture;
  uint32_t count = own.count;
  for (uint32_t i = 0; i < count && own.first + i < form.room_line_list.size(); i++) {
    const Line& line = form.lines[size_t(form.room_line_list[own.first + i])];
    const int other = sectors::room_beyond(line, m.room);
    if (other == kNone) continue;
    const sectors::Room& r = form.rooms[size_t(other)];
    if (r.floor.height == goal) {
      m.picture = r.floor.picture;
      m.kind = r.kind;
      return;
    }
    count = form.room_groups[size_t(other)].count;
  }
}

void take_over(Play& play, Takes takes, Mover& m, int line) {
  Form& form = play.level.map.form;
  sectors::Room& room = form.rooms[size_t(m.room)];
  if (takes == Takes::nothing) return;
  if (takes == Takes::lowest_when_done) return take_lowest(form, m, m.low);
  if (takes == Takes::front_picture_no_kind) room.kind = 0;
  if (line == kNone) return;
  const sectors::Room& front = form.rooms[size_t(form.lines[size_t(line)].front_room)];
  if (takes == Takes::front_picture_and_kind) room.kind = front.kind;
  sectors::set_surface_picture(form, play.level.changes, m.room, sectors::Plane::floor,
                               front.floor.picture);
}

// One past the list can not be stopped, and holds its place instead of ending.
void list_it(const Play& play, const MoveOrder& order, Mover& m) {
  if (order.most_listed == 0) return;
  const auto& all = play.movers.movers;
  const auto listed = std::count_if(all.begin(), all.end(), [&](const Mover& other) {
    return other.live && other.listed && other.family == order.family;
  });
  if (listed < order.most_listed) return;
  m.listed = false;
  if (m.at_low == sectors::AtEnd::done) m.at_low = sectors::AtEnd::hold;
  if (m.at_high == sectors::AtEnd::done) m.at_high = sectors::AtEnd::hold;
}

Mover mover_of(const MoveOrder& order, int number, int room, int tag) {
  Mover m;
  m.room = room;
  m.plane = order.plane;
  m.way = order.way;
  m.speed = m.full = order.speed;
  m.slow = order.slow;
  m.low_is_floor = order.low_is_floor;
  m.picks_way = order.picks_way;
  m.harms = order.harms;
  m.at_low = order.at_low;
  m.at_high = order.at_high;
  m.when_held = order.when_held;
  m.wait_high = order.wait;
  m.wait_low = order.wait_low != 0 ? order.wait_low : order.wait;
  m.family = order.family;
  m.tag = tag;
  m.order = number;
  return m;
}

// The next step after `room`: across the first line that has it in front and a room behind it with
// the picture looked for. `height` grows for each such room, also one that is busy.
int next_step(const Play& play, int room, int picture, Fixed rise, Fixed* height) {
  const Form& form = play.level.map.form;
  for (const int i : sectors::room_lines(form, room)) {
    const Line& line = form.lines[size_t(i)];
    if ((line.flags & sectors::kTwoSided) == 0 || line.front_room != room) continue;
    if (form.rooms[size_t(line.back_room)].floor.picture != picture) continue;
    *height += rise;
    if (!sectors::is_moving(play.movers, line.back_room)) return line.back_room;
  }
  return kNone;
}

// The room outside the ring round `middle`, or kNone.
int outside_ring(const Form& form, int ring, int middle) {
  for (const int i : sectors::room_lines(form, ring)) {
    const int behind = form.lines[size_t(i)].back_room;
    if (behind != middle && behind != kNone) return behind;
  }
  return kNone;
}

}  // namespace

Fixed goal_of(const Play& play, int room, const Goal& goal) {
  const sectors::Room& r = play.level.map.form.rooms[size_t(room)];
  Fixed at = measured(play, room, goal.from);
  if (goal.cut == Cut::at_own_ceiling) at = std::min(at, r.ceiling.height);
  if (goal.cut == Cut::at_own_floor) at = std::max(at, r.floor.height);
  if (goal.keeps_level && at == r.floor.height) return at;
  return at + goal.more;
}

int start_room(Play& play, const MoveOrder& order, int number, int room, const Given& by) {
  Mover m = mover_of(order, number, room, by.tag);
  m.low = goal_of(play, room, order.low);
  m.high = goal_of(play, room, order.high);
  if (order.way_by_chance)
    m.way = (play.chance.play() & 1) != 0 ? sectors::Way::down : sectors::Way::up;
  take_over(play, order.takes, m, by.line);
  list_it(play, order, m);
  return start_mover(play, m);
}

bool start_stairs(Play& play, const MoveOrder& order, int number, Fixed rise, int tag) {
  const Form& form = play.level.map.form;
  bool any = false;
  for (int room = 0; room < int(form.rooms.size()); room++) {
    if (form.rooms[size_t(room)].tag != tag || sectors::is_moving(play.movers, room)) continue;
    any = true;
    const int picture = form.rooms[size_t(room)].floor.picture;
    Fixed height = form.rooms[size_t(room)].floor.height + rise;
    for (int step = room; step != kNone;) {
      Mover m = mover_of(order, number, step, tag);
      m.high = height;
      start_mover(play, m);
      room = step;
      step = next_step(play, step, picture, rise, &height);
    }
  }
  return any;
}

bool start_ring(Play& play, const MoveOrder& rises, const MoveOrder& sinks, int number, int tag) {
  const Form& form = play.level.map.form;
  bool any = false;
  rooms_tagged(play, tag, [&](int middle) {
    if (sectors::is_moving(play.movers, middle)) return;
    any = true;
    const auto lines = sectors::room_lines(form, middle);
    const int ring =
        lines.empty() ? kNone : sectors::room_beyond(form.lines[size_t(lines[0])], middle);
    const int outside = ring == kNone ? kNone : outside_ring(form, ring, middle);
    if (outside == kNone) return;
    const sectors::Surface& floor = form.rooms[size_t(outside)].floor;
    Mover up = mover_of(rises, number, ring, tag);
    up.high = floor.height;
    up.picture = floor.picture;
    up.kind = 0;
    Mover down = mover_of(sinks, number, middle, tag);
    down.low = floor.height;
    start_mover(play, up);
    start_mover(play, down);
  });
  return any;
}

}  // namespace ge::gen1
