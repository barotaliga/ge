// Quake II's move behind the kit's seam (q2_step.hpp).
//
// ge:summary The kit's move state packed into Quake II's and back, a command at a time
// ge:keywords q2 q2_plays move-step seam pack unpack solids contents
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_way_test.cpp
#include "shooters_edge/games/q2/defs/q2_step.hpp"

#include <algorithm>
#include <cmath>

#include "shooter/body_boxes.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/world.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"

namespace ge::classic {

namespace {

namespace sh = ge::shooter;

constexpr float kTimeUnit = 0.008f;  // the packed timer's, s

Q2Trace trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end) {
  const sh::HullTrace t =
      sh::player_trace(*static_cast<const sh::MoveWorld*>(ctx), start, end, mins, maxs);
  Q2Trace out;
  out.all_solid = t.allsolid;
  out.start_solid = t.startsolid;
  out.fraction = t.fraction;
  out.end = t.fraction >= 1 ? end : t.endpos;
  out.normal = t.plane.normal;
  out.plane_dist = t.plane.dist;
  out.surface_flags = t.surface_flags;
  out.contents = t.brush_bits;
  out.entity = t.fraction < 1 || t.startsolid ? 0 : -1;
  return out;
}

// The map's own bits at a point, all of them: a water jump needs nothing at all over the bank. A
// hull map's number is put as the bit it stands for.
int32_t contents(void* ctx, Vec3f p) {
  const sh::MoveWorld& world = *static_cast<const sh::MoveWorld*>(ctx);
  if (world.count > 0 && world.solids[0].kind == sh::SolidKind::brushes)
    return sh::brush_bits_at(world, p);
  switch (sh::water_contents(world, p)) {
    case sh::kContentsWater:
      return sh::kSqWater;
    case sh::kContentsSlime:
      return sh::kSqSlime;
    case sh::kContentsLava:
      return sh::kSqLava;
    case sh::kContentsSolid:
      return sh::kSqSolid;
    default:
      return 0;
  }
}

sh::MoveResult step(sh::MoveState& state, const MoveCmd& cmd, const sh::MoveSettings& set,
                    const sh::MoveWorld& world) {
  Q2Move pm;
  Q2State& s = pm.s;
  s.type = state.type == sh::MoveType::dead ? Q2Type::dead : Q2Type::normal;
  for (int k = 0; k < 3; k++) {
    s.origin[k] = static_cast<int32_t>(std::lround(state.origin[k] * 8));
    s.velocity[k] = static_cast<int32_t>(state.velocity[k] * 8);
  }
  if (state.ducked) s.flags |= kSqDucked;
  if (state.jump_held) s.flags |= kSqJumpHeld;
  if (state.ground >= 0) s.flags |= kSqOnGround;
  const float timer = std::max(state.waterjump_time, state.land_time);
  if (timer > 0) {
    s.flags |= state.waterjump_time > 0 ? kSqTimeWaterJump : kSqTimeLand;
    s.time = static_cast<uint16_t>(std::clamp(std::lround(timer / kTimeUnit), 1L, 255L));
  }
  s.gravity = static_cast<int16_t>(set.gravity * state.entgravity);
  pm.cmd = q2_command(cmd);
  pm.air_accelerate = set.air_wish_cap > 0 ? set.air_accel : 0;
  pm.max_speed = std::min(set.maxspeed, state.maxspeed);
  pm.body = set.body;
  Q2World w;
  w.ctx = const_cast<sh::MoveWorld*>(&world);
  w.trace = trace;
  w.contents = contents;
  q2_move(pm, w);

  for (int k = 0; k < 3; k++) {
    state.origin[k] = static_cast<float>(s.origin[k]) * 0.125f;
    state.velocity[k] = static_cast<float>(s.velocity[k]) * 0.125f;
  }
  state.angles = pm.view_angles;
  state.ground = pm.ground_entity;
  state.ground_normal = pm.ground_plane.normal;
  state.ducked = (s.flags & kSqDucked) != 0;
  state.jump_held = (s.flags & kSqJumpHeld) != 0;
  const float left = static_cast<float>(s.time) * kTimeUnit;
  state.waterjump_time = (s.flags & kSqTimeWaterJump) != 0 ? left : 0;
  state.land_time = (s.flags & kSqTimeLand) != 0 ? left : 0;
  state.waterlevel = pm.water_level;
  state.watertype = (pm.water_type & sh::kSqLava) != 0    ? sh::kContentsLava
                    : (pm.water_type & sh::kSqSlime) != 0 ? sh::kContentsSlime
                    : (pm.water_type & sh::kSqWater) != 0 ? sh::kContentsWater
                                                          : sh::kContentsEmpty;
  sh::MoveResult r;
  for (int i = 0; i < pm.touches; i++) r.touches.add(pm.touch[i]);
  return r;
}

}  // namespace

void q2_plays(sh::MoveSettings& set) {
  set.step = &step;
  set.body = &sh::kQ2Body;
  set.maxspeed = 300;
  set.swimscale = 0.5;
  // The packed move reads his middle just under his origin, and climbs a bank 20 over its own.
  set.water_waist = -1;
  set.waterjump_open = 20;
  set.waterjump_clear = true;
  set.waterjump = 350;
  // With no air acceleration set the air gives the whole wish, a little at a time.
  set.air_accel = 1;
  set.air_wish_cap = 0;
}

}  // namespace ge::classic
