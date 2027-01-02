// A mover's tic and the list of movers (movers.hpp).
//
// ge:summary Steps a plane, and a mover through its ends, waits and turns
// ge:keywords mover step plane closing held reached wait turn stop wake free-room
// ge:skill sectors
// ge:test tests/sectors_movers_test.cpp
#include "sectors/movers.hpp"

namespace ge::sectors {

namespace {

Way other(Way way) { return way == Way::up ? Way::down : Way::up; }

Fixed height_of(const Form& form, int room, Plane plane) {
  const Room& r = form.rooms[size_t(room)];
  return plane == Plane::floor ? r.floor.height : r.ceiling.height;
}

bool all_fit(const MoverHooks& hooks, int room, bool harms) {
  return hooks.fits == nullptr || hooks.fits(hooks.game, room, harms);
}

void tell(const MoverHooks& hooks, Mover& mover, MoverEvent event) {
  if (hooks.told != nullptr) hooks.told(hooks.game, mover, event);
}

void rest_over(Mover& m, const Form& form, const MoverHooks& hooks) {
  m.resting = false;
  if (m.picks_way) m.way = height_of(form, m.room, m.plane) == m.low ? Way::up : Way::down;
  tell(hooks, m, MoverEvent::left);
}

void finish(Movers& all, int index, Form& form, Changes& changes) {
  Mover& m = all.movers[size_t(index)];
  if (m.kind != kUnchanged) form.rooms[size_t(m.room)].kind = m.kind;
  if (m.picture != kUnchanged) set_surface_picture(form, changes, m.room, Plane::floor, m.picture);
  all.of_room[size_t(m.room)] = kNone;
  m.live = false;
  all.spare.push_back(index);
}

// What follows at the end it has reached. False when it is done.
bool go_on(Mover& m, bool at_low) {
  if (m.when_held == WhenHeld::slow) m.speed = m.full;
  switch (at_low ? m.at_low : m.at_high) {
    case AtEnd::done:
      return false;
    case AtEnd::hold:
      return true;
    case AtEnd::wait:
      m.resting = true;
      m.count = at_low ? m.wait_low : m.wait_high;
      break;
    case AtEnd::turn:
      break;
  }
  m.way = other(m.way);
  return true;
}

}  // namespace

Movers make_movers(const Form& form) {
  Movers all;
  all.of_room.assign(form.rooms.size(), kNone);
  return all;
}

int add_mover(Movers& all, const Mover& mover) {
  int place = int(all.movers.size());
  if (all.spare.empty()) {
    all.movers.push_back(mover);
  } else {
    place = all.spare.back();
    all.spare.pop_back();
    all.movers[size_t(place)] = mover;
  }
  all.movers[size_t(place)].live = true;
  all.of_room[size_t(mover.room)] = place;
  return place;
}

Went move_plane(Form& form, Changes& changes, int room, Plane plane, Way way, Fixed speed,
                Fixed goal, bool harms, const MoverHooks& hooks) {
  const Fixed was = height_of(form, room, plane);
  const Fixed next = way == Way::up ? was + speed : was - speed;
  const bool there = way == Way::up ? next > goal : next < goal;
  const bool closes = (plane == Plane::floor) == (way == Way::up);
  const Went went = there ? Went::reached : Went::on;
  set_height(form, changes, room, plane, there ? goal : next);
  if (all_fit(hooks, room, harms && closes)) return went;
  if (!there && closes && harms) return Went::held;
  if (!there && !closes && plane == Plane::ceiling) return went;
  set_height(form, changes, room, plane, was);
  all_fit(hooks, room, harms && closes);
  return there ? went : Went::held;
}

bool step_mover(Movers& all, int index, Form& form, Changes& changes, const MoverHooks& hooks) {
  Mover& m = all.movers[size_t(index)];
  if (m.stopped) return true;
  if (m.resting) {
    if (--m.count == 0) rest_over(m, form, hooks);
    return true;
  }
  const bool down = m.way == Way::down;
  const Fixed low = m.low_is_floor ? height_of(form, m.room, Plane::floor) : m.low;
  const Went went = move_plane(form, changes, m.room, m.plane, m.way, m.speed, down ? low : m.high,
                               m.harms, hooks);
  tell(hooks, m, MoverEvent::stepped);
  if (went == Went::on) return true;
  if (went == Went::held) {
    const bool closes = (m.plane == Plane::ceiling) == down;
    if (closes && m.when_held == WhenHeld::slow) m.speed = m.slow;
    if (closes && m.when_held == WhenHeld::turn) {
      m.way = other(m.way);
      tell(hooks, m, MoverEvent::turned);
    }
    return true;
  }
  tell(hooks, m, down ? MoverEvent::low : MoverEvent::high);
  if (go_on(m, down)) return true;
  finish(all, index, form, changes);
  return false;
}

void stop_movers(Movers& all, int family, int tag) {
  for (Mover& m : all.movers)
    if (m.live && m.listed && m.family == family && m.tag == tag) m.stopped = true;
}

void wake_movers(Movers& all, int family, int tag) {
  for (Mover& m : all.movers)
    if (m.live && m.family == family && m.tag == tag) m.stopped = false;
}

}  // namespace ge::sectors
