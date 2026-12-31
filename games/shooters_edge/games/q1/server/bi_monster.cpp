// THE MONSTER MOVES: walkmove (#32), checkbottom (#40), changeyaw (#49) and movetogoal (#67), on
// the loop's entities through its traces.
//
// THE STEP MOVE of entity E by m: FLYING OR SWIMMING (flag fly or swim) tries twice: the first try,
// when E has an enemy, corrects the height toward it (E more than 40 above it: 8 down; less than
// 30: 8 up); E's box is traced from its origin to origin + m (+ the correction); a full move
// succeeds (a swimmer whose end is in empty contents fails instead: it left the water), moving E
// to the end (relinked with trigger touches when asked); with no enemy there is no second try.
// WALKING: from origin + m raised 18, E's box is traced down 36; all solid fails; started in solid,
// it retries from 18 lower and fails if still in solid; hitting nothing, a partial-ground E moves
// by m, loses on-ground and succeeds, any other fails (it walked off an edge); otherwise E moves to
// the end, and when `checkbottom` then fails a partial-ground E succeeds anyway and any other is
// put back and fails; success clears partial-ground and sets `groundentity` to what was hit.
//
// CHECKBOTTOM: the four points 1 unit below the box's bottom corners all in solid: yes. Otherwise
// a line from the bottom centre down 36 units must hit, and one from each bottom corner down to the
// same depth must hit within 18 units below the centre's hit.
//
// CHANGEYAW turns the yaw toward `ideal_yaw` by at most `yaw_speed`, the short way round, each
// angle wrapped into 0..360 on the protocol's 16-bit grid (360/65536 degrees; `wrap_angle`).
//
// MOVETOGOAL (dist): see the steps in `new_chase_dir`. Every draw (one in four, the coins) comes
// from the game's generator in the order the rules make them, so a replay holds.
//
// The flag numbers the rules read: fly 1, swim 2, on-ground 512, partial-ground 1024.
//
// ge:summary The monster moves: the step move, walkmove, checkbottom, changeyaw, movetogoal
// ge:keywords walkmove movetogoal checkbottom changeyaw step-move chase-direction partial-ground
// ge:keywords ideal_yaw yaw_speed goalentity enemy wrap_angle monster-ai
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qc_monster_test.cpp
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"
#include "quakec/stdlib.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/games/q1/server/builtins.hpp"

namespace shooters_edge::server {

namespace {

using sim::flush_to_world;
using sim::qc_of;
using sim::refresh_from_world;

constexpr int kFlagPartialGround = 1024;
constexpr float kStepSize = 18;
constexpr double kRadians = 3.14159265358979323846 * 2 / 360;

float vm_f(const pg::Vm& vm, int e, int f) { return pg::as_float(*pg::entity_field(vm, e, f)); }
void vm_set_f(pg::Vm& vm, int e, int f, float v) { *pg::entity_field(vm, e, f) = pg::as_word(v); }
int vm_e(const pg::Vm& vm, int e, int f) {
  const int n = pg::entity_number(vm, static_cast<int32_t>(*pg::entity_field(vm, e, f)));
  return n < 0 ? 0 : n;
}

}  // namespace

// An angle wrapped into 0..360 on the 16-bit grid.
float wrap_angle(float a) {
  const double steps = static_cast<double>(a) * (65536.0 / 360.0);
  const auto k = static_cast<int64_t>(steps) & 65535;
  return static_cast<float>((360.0 / 65536.0) * static_cast<double>(k));
}

// The turn from `from` to `to` the shorter way round.
float shorter_turn(float from, float to) {
  const float turn = to - from;
  if (to > from) return turn >= 180 ? turn - 360 : turn;
  return turn <= -180 ? turn + 360 : turn;
}

// A turn held to `most` either way.
float held_to(float turn, float most) {
  if (turn > 0) return turn > most ? most : turn;
  return turn < -most ? -most : turn;
}

// The yaw turned toward `ideal` by at most `speed` (changeyaw's rule).
float turned_yaw(float yaw, float ideal, float speed) {
  const float facing = wrap_angle(yaw);
  if (facing == ideal) return yaw;
  return wrap_angle(facing + held_to(shorter_turn(facing, ideal), speed));
}

bool check_bottom(sh::Server& sv, int e) {
  const sh::Edict& ed = sv.edicts[static_cast<size_t>(e)];
  const sh::Vec3f mins = ed.origin + ed.mins, maxs = ed.origin + ed.maxs;
  sh::Vec3f start;
  start.z = mins.z - 1;
  bool all_solid = true;
  for (int x = 0; x <= 1 && all_solid; x++)
    for (int y = 0; y <= 1 && all_solid; y++) {
      start.x = x != 0 ? maxs.x : mins.x;
      start.y = y != 0 ? maxs.y : mins.y;
      if (sh::world_contents(sv, start) != sh::kContentsSolid) all_solid = false;
    }
  if (all_solid) return true;

  start.z = mins.z;
  start.x = (mins.x + maxs.x) * 0.5f;
  start.y = (mins.y + maxs.y) * 0.5f;
  sh::Vec3f stop = start;
  stop.z = start.z - 2 * kStepSize;
  sh::HullTrace tr = sh::trace_move(sv, start, {}, {}, stop, sh::kTraceNoMonsters, e);
  if (tr.fraction == 1) return false;
  const float mid = tr.endpos.z;
  for (int x = 0; x <= 1; x++)
    for (int y = 0; y <= 1; y++) {
      start.x = stop.x = x != 0 ? maxs.x : mins.x;
      start.y = stop.y = y != 0 ? maxs.y : mins.y;
      tr = sh::trace_move(sv, start, {}, {}, stop, sh::kTraceNoMonsters, e);
      if (tr.fraction == 1 || mid - tr.endpos.z > kStepSize) return false;
    }
  return true;
}

// The step move of `e` by `move` (the rules above); `enemy` is E's enemy (0 none).
bool step_move(sh::Server& sv, int e, sh::Vec3f move, int enemy, bool relink) {
  sh::Edict& ed = sv.edicts[static_cast<size_t>(e)];
  if ((ed.flags & (sh::kFlagFly | sh::kFlagSwim)) != 0) {
    for (int i = 0; i < 2; i++) {
      sh::Vec3f to = ed.origin + move;
      if (i == 0 && enemy != 0) {
        const float dz = ed.origin.z - sv.edicts[static_cast<size_t>(enemy)].origin.z;
        if (dz > 40) to.z = to.z - 8;
        if (dz < 30) to.z = to.z + 8;
      }
      const sh::HullTrace tr =
          sh::trace_move(sv, ed.origin, ed.mins, ed.maxs, to, sh::kTraceNormal, e);
      if (tr.fraction == 1) {
        if ((ed.flags & sh::kFlagSwim) != 0 &&
            sh::world_contents(sv, tr.endpos) == sh::kContentsEmpty)
          return false;  // a swimmer may not leave the water
        ed.origin = tr.endpos;
        if (relink) sh::link_edict(sv, e, true);
        return true;
      }
      if (enemy == 0) break;
    }
    return false;
  }

  sh::Vec3f from = ed.origin + move;
  from.z = from.z + kStepSize;
  sh::Vec3f end = from;
  end.z = end.z - 2 * kStepSize;
  sh::HullTrace tr = sh::trace_move(sv, from, ed.mins, ed.maxs, end, sh::kTraceNormal, e);
  if (tr.allsolid) return false;
  if (tr.startsolid) {
    from.z = from.z - kStepSize;
    tr = sh::trace_move(sv, from, ed.mins, ed.maxs, end, sh::kTraceNormal, e);
    if (tr.allsolid || tr.startsolid) return false;
  }
  if (tr.fraction == 1) {
    if ((ed.flags & kFlagPartialGround) != 0) {
      ed.origin = ed.origin + move;
      if (relink) sh::link_edict(sv, e, true);
      sv.edicts[static_cast<size_t>(e)].flags &= ~sh::kFlagOnGround;
      return true;
    }
    return false;  // walked off an edge
  }
  const sh::Vec3f old = ed.origin;
  ed.origin = tr.endpos;
  if (!check_bottom(sv, e)) {
    if ((ed.flags & kFlagPartialGround) != 0) {
      if (relink) sh::link_edict(sv, e, true);
      return true;
    }
    sv.edicts[static_cast<size_t>(e)].origin = old;
    return false;
  }
  sh::Edict& after = sv.edicts[static_cast<size_t>(e)];
  after.flags &= ~kFlagPartialGround;
  after.groundentity = tr.ent < 0 ? 0 : tr.ent;
  if (relink) sh::link_edict(sv, e, true);
  return true;
}

namespace {

float chase_ideal(const ChaseFields& f, int e) { return f.ideal_yaw(f.ctx, e); }

// Steps `self` toward `yaw` by `dist`: ideal_yaw set, turned, moved without relinking; a move
// that leaves the yaw more than 45 degrees off the ideal is undone (turned, not moved). Relinked.
bool step_direction(sh::Server& sv, const ChaseFields& f, int self, float yaw, float dist) {
  f.set_ideal_yaw(f.ctx, self, yaw);
  sh::Edict& ed = sv.edicts[static_cast<size_t>(self)];
  ed.angles.y = turned_yaw(ed.angles.y, yaw, f.yaw_speed(f.ctx, self));
  const double r = static_cast<double>(yaw) * kRadians;
  const sh::Vec3f move{static_cast<float>(ge::core::libm::cos(r) * dist),
                       static_cast<float>(ge::core::libm::sin(r) * dist), 0};
  const sh::Vec3f old = ed.origin;
  const bool ok = step_move(sv, self, move, f.enemy(f.ctx, self), false);
  sh::Edict& now = sv.edicts[static_cast<size_t>(self)];
  if (ok) {
    const float delta = now.angles.y - chase_ideal(f, self);
    if (delta > 45 && delta < 315) now.origin = old;
  }
  sh::link_edict(sv, self, true);
  return ok;
}

bool draw_is(ge::core::Rng& rng, int32_t hi, int32_t want) {
  return ge::core::int_in(rng, 0, hi) == want;
}

// The compass, as yaws. A monster walks along one of these eight; the south-west diagonal is 215,
// not 225, as the rule has it.
constexpr float kEast = 0, kNorth = 90, kWest = 180, kSouth = 270;
constexpr float kNorthEast = 45, kNorthWest = 135, kSouthEast = 315, kSouthWestAsRuled = 215;
constexpr float kNoWay = -1;
constexpr float kNearEnough = 10;  // an axis this close to the goal's asks for no way along it

// A NEW WAY TO CHASE: the ways are tried in this order until a step succeeds, never the way
// straight back until the last: the diagonal toward the goal; the two axis ways toward it (the
// longer axis first, or swapped on a coin); the way it was going; all eight round the compass
// (which way round, on a coin); then straight back. With none, it keeps its way and may be
// marked as standing on a ledge.
void new_chase_dir(sh::Server& sv, ge::core::Rng& rng, const ChaseFields& f, int self, int goal,
                   float dist) {
  const float kept =
      wrap_angle(static_cast<float>(static_cast<int>(chase_ideal(f, self) / 45) * 45));
  const float back = wrap_angle(kept - 180);
  const auto steps = [&](float way) { return step_direction(sv, f, self, way, dist); };
  const auto tries = [&](float way) { return way != kNoWay && way != back && steps(way); };

  const sh::Vec3f to = sv.edicts[static_cast<size_t>(goal)].origin;
  const sh::Vec3f at = sv.edicts[static_cast<size_t>(self)].origin;
  const float east = to.x - at.x, north = to.y - at.y;
  float along_x = east > kNearEnough ? kEast : east < -kNearEnough ? kWest : kNoWay;
  float along_y = north < -kNearEnough ? kSouth : north > kNearEnough ? kNorth : kNoWay;
  if (along_x != kNoWay && along_y != kNoWay) {
    const bool northward = along_y == kNorth;
    const float diagonal = along_x == kEast ? (northward ? kNorthEast : kSouthEast)
                                            : (northward ? kNorthWest : kSouthWestAsRuled);
    if (tries(diagonal)) return;
  }

  const bool swapped = draw_is(rng, 1, 1);
  // A single-player program's chase compares the distances in whole units.
  const bool whole = sv.set.single_player_clock;
  const float far_north = whole ? std::fabs(std::trunc(north)) : std::fabs(north);
  const float far_east = whole ? std::fabs(std::trunc(east)) : std::fabs(east);
  if (swapped || far_north > far_east) std::swap(along_x, along_y);
  if (tries(along_x) || tries(along_y) || steps(kept)) return;

  const bool rising = draw_is(rng, 1, 1);
  for (int n = 0; n < 8; n++) {
    const auto way = static_cast<float>((rising ? n : 7 - n) * 45);
    if (way != back && steps(way)) return;
  }
  if (steps(back)) return;
  f.set_ideal_yaw(f.ctx, self, kept);
  if (!check_bottom(sv, self)) sv.edicts[static_cast<size_t>(self)].flags |= kFlagPartialGround;
}

}  // namespace

void move_to_goal(sh::Server& sv, ge::core::Rng& rng, const ChaseFields& f, int self, int goal,
                  float dist) {
  const sh::Edict& ed = sv.edicts[static_cast<size_t>(self)];
  if ((ed.flags & (sh::kFlagOnGround | sh::kFlagFly | sh::kFlagSwim)) == 0) return;
  // With an enemy, close enough (its box grown by dist meets the goal's): stop.
  const sh::Edict& g = sv.edicts[static_cast<size_t>(goal)];
  bool close = f.enemy(f.ctx, self) != 0;
  for (int i = 0; i < 3 && close; i++)
    if (g.absmin[i] > ed.absmax[i] + dist || g.absmax[i] < ed.absmin[i] - dist) close = false;
  if (close) return;
  if (draw_is(rng, 3, 1) || !step_direction(sv, f, self, chase_ideal(f, self), dist))
    new_chase_dir(sv, rng, f, self, goal, dist);
}

namespace {

// `self` for a monster move; -1 after a fault.
int self_of(pg::Vm& vm, const char* name) {
  const int self = pg::entity_number(vm, pg::global_int(vm, pg::vm_layout(vm).g.self));
  if (self < 0) {
    const std::string m = std::string(name) + ": self is not an entity in use";
    pg::vm_error(vm, m.c_str());
  }
  return self;
}

}  // namespace

void bi_walkmove(pg::Vm& vm) {
  QcServer& s = server_of(vm);
  const int self = self_of(vm, "walkmove");
  if (self < 0) return;
  const float yaw = pg::arg_float(vm, 0), dist = pg::arg_float(vm, 1);
  flush_to_world(qc_of(vm));
  const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(self)];
  if ((ed.flags & (sh::kFlagOnGround | sh::kFlagFly | sh::kFlagSwim)) == 0) {
    pg::return_float(vm, 0);
    return;
  }
  const double r = static_cast<double>(yaw) * kRadians;
  const sh::Vec3f move{static_cast<float>(ge::core::libm::cos(r) * dist),
                       static_cast<float>(ge::core::libm::sin(r) * dist), 0};
  const SavedGlobals saved = save_globals(vm);
  const bool ok = step_move(s.sv, self, move, vm_e(vm, self, pg::vm_layout(vm).f.enemy), true);
  restore_globals(vm, saved);
  refresh_from_world(qc_of(vm));
  pg::return_float(vm, ok ? 1.0f : 0.0f);
}

void bi_checkbottom(pg::Vm& vm) {
  QcServer& s = server_of(vm);
  const int e = sim::entity_parm(vm, 0, "checkbottom");
  if (e < 0) return;
  flush_to_world(qc_of(vm));
  pg::return_float(vm, check_bottom(s.sv, e) ? 1.0f : 0.0f);
}

void bi_changeyaw(pg::Vm& vm) {
  const int self = self_of(vm, "changeyaw");
  if (self < 0) return;
  uint32_t* yaw = pg::entity_field(vm, self, pg::vm_layout(vm).f.angles + 1);
  *yaw = pg::as_word(turned_yaw(pg::as_float(*yaw), vm_f(vm, self, pg::vm_layout(vm).f.ideal_yaw),
                                vm_f(vm, self, pg::vm_layout(vm).f.yaw_speed)));
}

void bi_movetogoal(pg::Vm& vm) {
  QcServer& s = server_of(vm);
  const int self = self_of(vm, "movetogoal");
  if (self < 0) return;
  const float dist = pg::arg_float(vm, 0);
  const int goal = vm_e(vm, self, pg::vm_layout(vm).f.goalentity);
  flush_to_world(qc_of(vm));
  pg::return_float(vm, 0);
  const ChaseFields f{
      &vm,
      [](void* c, int e) {
        return vm_f(*static_cast<pg::Vm*>(c), e,
                    pg::vm_layout(*static_cast<pg::Vm*>(c)).f.ideal_yaw);
      },
      [](void* c, int e, float yaw) {
        auto& v = *static_cast<pg::Vm*>(c);
        vm_set_f(v, e, pg::vm_layout(v).f.ideal_yaw, yaw);
      },
      [](void* c, int e) {
        return vm_f(*static_cast<pg::Vm*>(c), e,
                    pg::vm_layout(*static_cast<pg::Vm*>(c)).f.yaw_speed);
      },
      [](void* c, int e) {
        return vm_e(*static_cast<pg::Vm*>(c), e, pg::vm_layout(*static_cast<pg::Vm*>(c)).f.enemy);
      },
  };
  const SavedGlobals saved = save_globals(vm);
  move_to_goal(s.sv, s.q.rng, f, self, goal, dist);
  restore_globals(vm, saved);
  refresh_from_world(qc_of(vm));
}

}  // namespace shooters_edge::server
