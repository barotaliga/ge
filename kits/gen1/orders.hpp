// WHAT A LINE STARTS, AS DATA: an order says which plane moves, how fast, between which places
// and what it does at each end. The places are asked of the level when the order is given, once,
// so a room that moves later changes nothing. A game's doors, lifts, floors and crushers are rows
// of one table of these, and its line kinds name a row.
//
//   start_tagged(play, order, n, {line, tag}, f)  every room with the tag, by number; busy ones are
//   left
//
// A room that something moves already is busy. An order answers whether any room started, and a
// switch is pressed in only then.
//
// Stairs and the ring are their own searches over the rooms. Both keep what maps were built
// around: a step is counted before its room is refused, stairs go on from the room of the last
// step, and a room's kind is taken over as it is at that moment.
//
// ge:summary Orders a line gives to rooms: doors, lifts, floors, crushers, stairs and the ring
// ge:keywords order tag door lift floor ceiling stairs donut ring goal start_tagged start_room
// ge:keywords start_stairs start_ring rooms_tagged goal_of room-busy moveorder
// ge:skill gen1
// ge:test tests/gen1_orders_test.cpp
#pragma once

#include <cstdint>

#include "gen1/play.hpp"

namespace ge::gen1 {

// Where a goal is measured from.
enum class From : uint8_t {
  nowhere,  // never gone to
  own_floor,
  own_ceiling,
  lowest_floor,  // the room's own counts
  highest_floor,
  next_floor,
  lowest_ceiling,
  highest_ceiling,
  shortest_lower,  // the own floor, higher by the shortest lower wall picture round the room
};

enum class Cut : uint8_t { none, at_own_ceiling, at_own_floor };  // not over it, not under it

struct Goal {
  From from = From::nowhere;
  Fixed more{};  // added after the cut
  Cut cut = Cut::none;
  bool keeps_level = false;  // nothing is added when it is the own floor
};

// What the floor takes over.
enum class Takes : uint8_t {
  nothing,
  front_picture,           // of the line's front room, at once
  front_picture_no_kind,   // and the room's own kind is cleared
  front_picture_and_kind,  // both of the front room's, at once
  lowest_when_done,        // of a room beside at the low goal, when it arrives
};

struct MoveOrder {
  int family = 0;
  sectors::Plane plane = sectors::Plane::floor;
  sectors::Way way = sectors::Way::up;
  bool way_by_chance = false;
  Fixed speed{};
  Goal low{}, high{};
  sectors::AtEnd at_low = sectors::AtEnd::done, at_high = sectors::AtEnd::done;
  int wait = 0;
  int wait_low = 0;  // when it is not `wait`
  bool picks_way = false;
  sectors::WhenHeld when_held = sectors::WhenHeld::press;
  Fixed slow{};
  bool harms = false;
  Takes takes = Takes::nothing;
  bool low_is_floor = false;
  bool wakes = false;  // first wakes the stopped ones of its family with the tag
  // At most this many of its family are listed to be stopped; one more never ends. 0: no limit.
  int most_listed = 0;
};

// Who gives it: the line, or none, and the tag of the rooms.
struct Given {
  int line = kNone;
  int tag = 0;
};

// One room, busy or not. `number` is kept as `Mover::order`. Returns the mover's place.
int start_room(Play& play, const MoveOrder& order, int number, int room, const Given& by);

Fixed goal_of(const Play& play, int room, const Goal& goal);

// Rooms beside one another with one floor picture, each `rise` higher than the last.
bool start_stairs(Play& play, const MoveOrder& order, int number, Fixed rise, int tag);

// The tagged room sinks by `sinks` as the ring round it rises by `rises`, both to the floor outside
// the ring, whose picture the ring takes when it is there.
bool start_ring(Play& play, const MoveOrder& rises, const MoveOrder& sinks, int number, int tag);

// Calls `visit(room)` for every room with the tag, by number.
template <class Visit>
void rooms_tagged(const Play& play, int tag, Visit&& visit) {
  const sectors::Form& form = play.level.map.form;
  for (size_t i = 0; i < form.rooms.size(); i++)
    if (form.rooms[i].tag == tag) visit(int(i));
}

// Calls `started(mover)` for each room it starts. True when there was one.
template <class Started>
bool start_tagged(Play& play, const MoveOrder& order, int number, const Given& by,
                  Started&& started) {
  if (order.wakes) sectors::wake_movers(play.movers, order.family, by.tag);
  bool any = false;
  rooms_tagged(play, by.tag, [&](int room) {
    if (sectors::is_moving(play.movers, room)) return;
    const int mover = start_room(play, order, number, room, by);
    started(play.movers.movers[size_t(mover)]);
    any = true;
  });
  return any;
}

}  // namespace ge::gen1
