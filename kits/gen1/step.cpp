// The sideways move, falling and floating (step.hpp). The slide is slide.cpp's.
//
// ge:summary The halved sideways move, what stops each kind of body, gravity and floating
// ge:keywords step halves truncation missile sky burst gravity floor ceiling charge bounce
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#include "gen1/step.hpp"

#include <algorithm>

#include "gen1/fit.hpp"

namespace ge::gen1 {

namespace {

constexpr Fixed kLongStep = from_units(15);

void stand_still(Body& body) { body.vx = body.vy = body.vz = {}; }

// Whether the wall that stopped the last try is the edge of a room under open sky.
bool stopped_by_sky(const Level& level) {
  if (level.tried.ceiling_line == kNone) return false;
  const Line& line = level.line(level.tried.ceiling_line);
  return line.back_room != kNone && is_sky(level.map.form, level.room(line.back_room).ceiling);
}

void stopped(Level& level, Body& body) {
  if (body.player != kNone) {
    slide_along(level, body);
  } else if (!body.is(kMissile)) {
    body.vx = body.vy = {};
  } else if (stopped_by_sky(level)) {
    remove_body(level, body);
  } else {
    burst(level, body);
  }
}

// Up or down toward the height of whom it is after, once it is near enough for the difference.
void float_to_target(Level& level, Body& body) {
  const Body& target = level.bodies[size_t(body.target)];
  const Fixed distance = rough_distance(target.x - body.x, target.y - body.y);
  const Fixed gap = target.z + Fixed{target.height.raw >> 1} - body.z;
  const Fixed near = size_of(gap + gap + gap);
  if (gap.raw == 0 || distance >= near) return;
  body.z += gap.raw < 0 ? -kFloatSpeed : kFloatSpeed;
}

// True when it burst.
bool meet_floor(Level& level, Body& body) {
  if (body.is(kCharging) && level.charge_bounces) body.vz = -body.vz;
  if (body.vz.raw < 0) {
    if (body.player != kNone && level.hooks.landed != nullptr) {
      level.hooks.landed(level.hooks.game, level, body, body.vz);
    }
    body.vz = {};
  }
  body.z = body.floor;
  if (!body.is(kMissile) || body.is(kGhost)) return false;
  burst(level, body);
  return true;
}

void meet_ceiling(Level& level, Body& body) {
  if (body.vz.raw > 0) body.vz = {};
  body.z = body.ceiling - body.height;
  if (body.is(kCharging)) body.vz = -body.vz;
  if (body.is(kMissile) && !body.is(kGhost)) burst(level, body);
}

}  // namespace

void burst(Level& level, Body& missile) {
  stand_still(missile);
  missile.flags &= ~kMissile;
  if (level.hooks.burst != nullptr) level.hooks.burst(level.hooks.game, level, missile);
}

void move_sideways(Level& level, Body& body) {
  if (body.vx.raw == 0 && body.vy.raw == 0) {
    if (!body.is(kCharging)) return;
    body.flags &= ~kCharging;
    stand_still(body);
    if (level.hooks.charge_ended != nullptr) {
      level.hooks.charge_ended(level.hooks.game, level, body);
    }
    return;
  }
  body.vx = std::clamp(body.vx, -kTopSpeed, kTopSpeed);
  body.vy = std::clamp(body.vy, -kTopSpeed, kTopSpeed);
  // The speed is not read again: a second half goes the way the first did, whatever it met.
  Fixed left_x = body.vx, left_y = body.vy;
  while (left_x.raw != 0 || left_y.raw != 0) {
    Fixed x = left_x, y = left_y;
    if (left_x > kLongStep || left_y > kLongStep) {
      x = {left_x.raw / 2};
      y = {left_y.raw / 2};
      left_x = {left_x.raw >> 1};
      left_y = {left_y.raw >> 1};
    } else {
      left_x = left_y = {};
    }
    if (!move_to(level, body, body.x + x, body.y + y)) stopped(level, body);
    if (!body.live) return;
  }
}

void move_up_down(Level& level, Body& body) {
  if (body.player != kNone && body.z < body.floor && level.hooks.stepped_up != nullptr) {
    level.hooks.stepped_up(level.hooks.game, level, body, body.floor - body.z);
  }
  body.z += body.vz;
  if (body.is(kFloats) && body.target != kNone && !body.is(kCharging | kSteering)) {
    float_to_target(level, body);
  }
  if (body.z <= body.floor) {
    if (meet_floor(level, body)) return;
  } else if (!body.is(kWeightless)) {
    body.vz -= body.vz.raw == 0 ? kPull + kPull : kPull;
  }
  if (body.head() > body.ceiling) meet_ceiling(level, body);
}

}  // namespace ge::gen1
