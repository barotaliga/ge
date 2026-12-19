// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bots moving, the hands of each kind of way (q3_bot_move.hpp): walk, crouch,
// barriers, swimming, water jumps, ledges, jumps, ladders, teleporters, elevators and bobbing
// platforms, each on the ground and in the air.
//
// ge:summary Quake III Arena's bots moving: each way's hands (walk, jump, ladder, elevator, bob)
// ge:keywords q3 bot-move travel-walk travel-jump travel-elevator travel-func-bob ladder teleport
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_bot_move_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_bot_moving;

namespace detail::q3_bot_moving {

Mover::R Mover::walk(const Q3AasWay& w) {
  R r;
  sh::Vec3f dir = flat_to(w.start, ms.origin);
  float d = sh::normalize(dir);
  check_blocked(dir, true, r);
  if (d < 10) {
    dir = flat_to(w.end, ms.origin);
    d = sh::normalize(dir);
  }
  if (!(settings(w.area).presence & kQ3AasPresenceStand) && d < 20) act(q3act::kCrouch);
  const float gap = gap_distance(ms.origin, dir, ms.entity);
  float speed;
  if (ms.flags & q3mfl::kWalk) {
    speed = gap > 0 ? 200 - (180 - 1 * gap) : 200;
    act(q3act::kWalk);
  } else {
    speed = gap > 0 ? 400 - (360 - 2 * gap) : 400;
  }
  move(dir, speed);
  r.dir = dir;
  return r;
}

Mover::R Mover::crouch(const Q3AasWay& w) {
  R r;
  sh::Vec3f dir = flat_to(w.end, ms.origin);
  sh::normalize(dir);
  check_blocked(dir, true, r);
  act(q3act::kCrouch);
  move(dir, 400);
  r.dir = dir;
  return r;
}

Mover::R Mover::barrier(const Q3AasWay& w) {
  R r;
  sh::Vec3f dir = flat_to(w.start, ms.origin);
  const float d = sh::normalize(dir);
  check_blocked(dir, true, r);
  r.dir = dir;
  const bool at_foot = d < 9;  // close enough to jump onto it
  if (at_foot)
    act(q3act::kJump);
  else
    move(dir, approach_speed(360, 360, 6, d, 60));
  return r;
}

Mover::R Mover::barrier_air(const Q3AasWay& w) {
  R r;
  if (ms.velocity.z < 250) {
    sh::Vec3f dir = flat_to(w.end, ms.origin);
    sh::normalize(dir);
    check_blocked(dir, true, r);
    move(dir, 400);
    r.dir = dir;
  }
  return r;
}

Mover::R Mover::swim(const Q3AasWay& w) {
  R r;
  sh::Vec3f dir = w.start - ms.origin;
  sh::normalize(dir);
  check_blocked(dir, true, r);
  move(dir, 400);
  r.dir = dir;
  r.view = gc::q3_to_angles(dir);
  r.flags |= q3mr::kSwimView;
  return r;
}

Mover::R Mover::water_jump(const Q3AasWay& w) {
  R r;
  sh::Vec3f dir = w.end - ms.origin;
  sh::Vec3f flat{dir.x, dir.y, 0};
  dir.z += 15 + crandom() * 40;
  sh::normalize(dir);
  const float d = sh::normalize(flat);
  act(q3act::kForward);
  if (d < 40) act(q3act::kUp);
  r.view = gc::q3_to_angles(dir);
  r.flags |= q3mr::kMovementView;
  r.dir = dir;
  return r;
}

Mover::R Mover::water_jump_air(const Q3AasWay& w) {
  R r;
  if (ms.flags & q3mfl::kWaterJump) return r;
  // Not in a liquid any more (32 below): nothing to do.
  if (!(contents({ms.origin.x, ms.origin.y, ms.origin.z - 32}) & kLiquids)) return r;
  sh::Vec3f dir = w.end - ms.origin;
  dir.x += crandom() * 10;
  dir.y += crandom() * 10;
  dir.z += 70 + crandom() * 10;
  sh::normalize(dir);
  move(dir, 400);
  r.view = gc::q3_to_angles(dir);
  r.flags |= q3mr::kMovementView;
  r.dir = dir;
  return r;
}

Mover::R Mover::off_ledge(const Q3AasWay& w) {
  R r;
  sh::Vec3f towards = w.start - ms.origin;
  sh::normalize(towards);
  check_blocked(towards, true, r);
  const bool short_drop = sh::length(flat_to(w.end, w.start)) < 20;
  sh::Vec3f flat = flat_to(w.start, ms.origin);
  const float d = sh::normalize(flat);
  float speed = 400;
  if (d >= 48) {
    // Still on the way to the edge: easing down towards a short drop, full speed otherwise.
    if (short_drop) speed = approach_speed(400, 256, 4, d, 64);
  } else {
    // At the edge: over it towards the landing, slowly for a short drop, else as fast as a run
    // off it must be to land there.
    flat = flat_to(w.end, ms.origin);
    sh::normalize(flat);
    if (short_drop)
      speed = 100;
    else if (!ge::gen3::aas_jump_run_speed(lib.physics, 0, w.start, w.end, speed))
      speed = 400;
  }
  check_blocked(flat, true, r);
  move(flat, speed);
  r.dir = flat;
  return r;
}

Mover::R Mover::off_ledge_air(const Q3AasWay& w) {
  R r;
  const sh::Vec3f dir = w.end - ms.origin;
  check_blocked(dir, true, r);
  sh::Vec3f back = flat_to(w.end, ms.origin);
  const float d = sh::normalize(back);
  const sh::Vec3f aim = d > 16 ? sh::mad(w.end, 16, back) : w.end;
  sh::Vec3f steer;
  float speed;
  if (!air_control(aim, steer, speed)) {
    steer = {dir.x, dir.y, 0};
    sh::normalize(steer);
    speed = 400;
  }
  move(steer, speed);
  r.dir = steer;
  return r;
}

// Where a jump's run-up starts: 80 units back from the way's start, away from where the jump
// lands, or nearer where the floor leaves the area the bot chose the way in (tried every 10).
sh::Vec3f Mover::run_up_point(const Q3AasWay& w) const {
  sh::Vec3f away = flat_to(ge::gen3::aas_jump_run_start(aas, lib.world, lib.physics, w), w.start);
  sh::normalize(away);
  constexpr int kSteps = 8;
  constexpr float kStep = 10;
  for (int n = 1; n <= kSteps; ++n) {
    sh::Vec3f probe = sh::mad(w.start, kStep * static_cast<float>(n), away);
    probe.z += 2;  // a unit above the way's start, and one more
    if (ge::gen3::aas_area_at(aas, probe) != ms.way_area)
      return sh::mad(w.start, kStep * static_cast<float>(n - 1), away);
  }
  return sh::mad(w.start, kStep * kSteps, away);
}

// Off the ground towards the way's end: at once when near its start, a little later when nearly
// there, and running hard over it either way.
sh::Vec3f Mover::take_off(const Q3AasWay& w, float from_start) {
  const int32_t press = from_start < 24 ? q3act::kJump : from_start < 32 ? q3act::kDelayedJump : 0;
  if (press != 0) act(press);
  ms.jumped_way = ms.last_way;
  sh::Vec3f over = flat_to(w.end, ms.origin);
  sh::normalize(over);
  move(over, 600);
  return over;
}

Mover::R Mover::jump(const Q3AasWay& w) {
  const sh::Vec3f run_from = run_up_point(w);
  sh::Vec3f to_start = flat_to(ms.origin, w.start), to_run = flat_to(ms.origin, run_from);
  const float from_start = sh::normalize(to_start);
  const float from_run = sh::normalize(to_run);
  R r;
  // Once at the run-up's start, or with it behind the way's start, the jump goes.
  const bool lined_up = from_run < 5 || sh::dot(to_start, to_run) < -0.8f;
  if (lined_up) {
    r.dir = take_off(w, from_start);
    return r;
  }
  sh::Vec3f dir = flat_to(run_from, ms.origin);
  sh::normalize(dir);
  move(dir, approach_speed(400, 400, 5, from_run, 80));  // slower the nearer it comes
  r.dir = dir;
  return r;
}

Mover::R Mover::jump_air(const Q3AasWay& w) {
  R r;
  if (!ms.jumped_way) return r;
  sh::Vec3f dir = flat_to(w.end, ms.origin);
  const float d = sh::normalize(dir);
  sh::Vec3f across = flat_to(w.end, w.start);
  sh::normalize(across);
  if (sh::dot(dir, across) < -0.5f && d < 24) return r;  // past the end already
  move(dir, 800);
  r.dir = dir;
  return r;
}

Mover::R Mover::ladder(const Q3AasWay& w) {
  R r;
  sh::Vec3f dir = w.end - ms.origin;
  sh::normalize(dir);
  r.view = gc::q3_to_angles({dir.x, dir.y, 3 * dir.z});  // face the ladder, up or down
  move({}, 0);
  act(q3act::kForward);
  r.flags |= q3mr::kMovementView;
  r.dir = dir;
  return r;
}

Mover::R Mover::teleport(const Q3AasWay& w) {
  R r;
  if (ms.flags & q3mfl::kTeleported) return r;
  sh::Vec3f dir = w.start - ms.origin;
  if (!(ms.flags & q3mfl::kSwimming)) dir.z = 0;
  const float d = sh::normalize(dir);
  check_blocked(dir, true, r);
  move(dir, d < 30 ? 200.0f : 400.0f);
  if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
  r.dir = dir;
  return r;
}

// Towards a point (horizontally unless swimming), slowing within 60 units, with a barrier
// jump on the way unless swimming.
void Mover::approach(sh::Vec3f dir, float d, float top, float least, R& r) {
  if (d > 60) d = 60;
  const float speed = top - (top - 6 * d);
  if (!(ms.flags & q3mfl::kSwimming) && !barrier_jump(dir, 50)) {
    if (speed > least) move(dir, speed);
  }
  r.dir = dir;
  if (ms.flags & q3mfl::kSwimming) r.flags |= q3mr::kSwimView;
}

// Riding a mover: to its end when near it, else to its centre.
void Mover::ride(const Q3AasWay& w, bool at_end, R& r) {
  if (at_end) {
    sh::Vec3f dir = flat_to(w.end, ms.origin);
    sh::normalize(dir);
    if (!barrier_jump(dir, 100)) move(dir, 400);
    r.dir = dir;
    return;
  }
  sh::Vec3f dir = flat_to(mover_bottom(w), ms.origin);
  float d = sh::normalize(dir);
  if (d > 10) {
    if (d > 100) d = 100;
    move(dir, 400 - (400 - 4 * d));
    r.dir = dir;
  }
}

// Near the way's end off the mover: step off and stop using the way.
bool Mover::near_end(const Q3AasWay& w, R& r) {
  const sh::Vec3f dir = w.end - ms.origin;
  const float d = sh::length(dir);
  if (d >= 64) return false;
  const bool swimming = (ms.flags & q3mfl::kSwimming) != 0;
  const float speed = approach_speed(360, 360, 6, d, 60);
  const bool over_barrier = !swimming && barrier_jump(dir, 50);
  if (!over_barrier && speed > 5) move(dir, speed);
  r.dir = dir;
  r.flags |= swimming ? q3mr::kSwimView : 0;
  ms.way_until = 0;
  return true;
}

// Waiting at the way's start for the mover to come.
void Mover::wait_for(sh::Vec3f to_start, float d, int32_t why, R& r) {
  check_blocked(to_start, false, r);
  approach(to_start, d, 360, 5, r);
  r.why = why;
  r.flags |= q3mr::kWaiting;
}

// Onto the mover: to its centre when close to the start, nearer the centre, or past it.
void Mover::board(const Q3AasWay& w, sh::Vec3f to_start, float d1, R& r) {
  const bool swimming = (ms.flags & q3mfl::kSwimming) != 0;
  sh::Vec3f to_mid = mover_bottom(w) - ms.origin;
  if (!swimming) to_mid.z = 0;
  const float d2 = sh::normalize(to_mid);
  // Onto the middle once near the start, when the middle is nearer, or when it lies behind.
  const bool middle = d1 < 20 || d2 < d1 || sh::dot(to_start, to_mid) < 0;
  const sh::Vec3f dir = middle ? to_mid : to_start;
  const float speed = approach_speed(400, 400, 6, middle ? d2 : d1, 60);
  check_blocked(dir, false, r);
  r.dir = dir;
  r.flags |= swimming ? q3mr::kSwimView : 0;
  if (!swimming && !barrier_jump(dir, 50)) move(dir, speed);
}

sh::Vec3f Mover::towards_start(const Q3AasWay& w, float& d) const {
  sh::Vec3f dir = w.start - ms.origin;
  if (!(ms.flags & q3mfl::kSwimming)) dir.z = 0;
  d = sh::normalize(dir);
  return dir;
}

Mover::R Mover::elevator(const Q3AasWay& w) {
  R r;
  if (on_mover(w)) {
    // The distance cut to whole units, as shipped.
    const int up = static_cast<int>(ms.origin.z - w.end.z);
    ride(w, static_cast<float>(std::abs(up)) < lib.barrier, r);
    return r;
  }
  if (near_end(w, r)) return r;
  float d1 = 0;
  const sh::Vec3f to_start = towards_start(w, d1);
  if (!mover_down(w)) {
    wait_for(to_start, d1, q3mr::kElevatorUp, r);
    return r;
  }
  board(w, to_start, d1, r);
  return r;
}

Mover::R Mover::elevator_air(const Q3AasWay& w) {
  R r;
  sh::Vec3f bottom = mover_bottom(w) - ms.origin, top = w.end - ms.origin;
  sh::Vec3f& dir = std::fabs(bottom.z) < std::fabs(top.z) ? bottom : top;
  sh::normalize(dir);
  move(dir, 300);
  return r;
}

Mover::R Mover::bob(const Q3AasWay& w) {
  R r;
  sh::Vec3f start, end, now;
  bob_ends(w, start, end, now);
  if (on_mover(w)) {
    ride(w, sh::length(now - end) < 24, r);
    return r;
  }
  if (near_end(w, r)) return r;
  float d1 = 0;
  const sh::Vec3f to_start = towards_start(w, d1);
  if (sh::length(now - start) > 16 || !beside_start(w)) {
    wait_for(to_start, d1, q3mr::kWaitForBob, r);
    return r;
  }
  board(w, to_start, d1, r);
  return r;
}

Mover::R Mover::bob_air(const Q3AasWay& w) {
  R r;
  sh::Vec3f start, end, now;
  bob_ends(w, start, end, now);
  const bool swimming = (ms.flags & q3mfl::kSwimming) != 0;
  const auto heading = [&](sh::Vec3f to, float& d) {
    sh::Vec3f dir = to - ms.origin;
    if (!swimming) dir.z = 0;
    d = sh::normalize(dir);
    return dir;
  };
  const sh::Vec3f off_end = now - end;
  float d = 0;
  if (sh::length(off_end) >= 16) {
    // The platform is away from its end: back to beneath it.
    const sh::Vec3f dir = heading(mover_bottom(w), d);
    if (d <= 5) return r;
    move(dir, approach_speed(400, 400, 4, d, 100));
    r.dir = dir;
    return r;
  }
  heading(w.end, d);
  const float speed = approach_speed(360, 360, 6, d, 60);
  // As shipped: the move goes along the platform's offset, not towards the way's end.
  if (speed > 5) move(off_end, speed);
  r.dir = off_end;
  r.flags |= swimming ? q3mr::kSwimView : 0;
  return r;
}

// Whether the view the bot has is within 5 degrees of `want` in pitch and yaw.

}  // namespace detail::q3_bot_moving

}  // namespace shooters_edge::server
