// The middle of a thin floor (pilot_rim.hpp).
//
// ge:summary The pilot's aim on a floor beside lava or slime moved off its lip: the sides looked at
// ge:keywords pilot rim beam ledge lip middle centre thin-floor thinfloor lava slime mid_floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#include "bot/brain/pilot_rim.hpp"

#include <algorithm>
#include <cmath>

#include "bot/brain/look_ahead.hpp"
#include "bot/brain/pilot_step_parts.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr float kRimNear = 64;       // looked at only this near a harm node, units across
constexpr float kRimStep = 8;        // the side looked along in these steps, units
constexpr int kRimSteps = 5;         // this many of them each side for harm
constexpr int kFallSteps = 9;        // and for a deep fall, units
constexpr float kRimClear = 24;      // off a lip by this much where the floor has the room, units
constexpr float kWayPast = 48;       // `way_floor`: a box and a half past the flight
constexpr float kHopOut_s = 0.4f;    // `hop_out`: no nearer for this long first, s
constexpr float kHopOutMost = 42;    // and the way no further over his feet's level, units (a jump)
constexpr double kBodyWait = 2;       // `walks_at_body`: waited for a player this long, seconds,
constexpr double kBodyPush = 2;       // then walked at him this long
constexpr float kDeepFall = 128;     // `eased_pace`: a fall this far down costs a climb, units
constexpr float kClimbFall = 64;     // and this far while the way climbs, units
constexpr float kClimbs = 24;        // it climbs where it stands this far over his feet, units
constexpr size_t kClimbLinks = 6;    // within this many links on
constexpr double kLedgeAir_s = 0.3;  // a hop off a ledge's bumps is still the ledge's this long, s
constexpr float kFallSide = 60;      // looked for this far to his sides, units
constexpr float kFallAhead = 96;     // and this far ahead of his run, units
constexpr float kFallClear = 56;  // `mid_floor`: off its lip by this much, units (24 of it his box)
constexpr float kDropFar = 96;    // a way down at least this far is eased onto, units
constexpr float kDropEase = 96;   // from this near its lip, units
constexpr float kDropPace = 0.3f;  // no slower than this share of the run
constexpr float kLandNear =
    12;  // `fall_onto`: a landing this near the ledge's node is right, units
constexpr float kFellNear = 80;  // `note_fall`: within this of a place fallen from, units
constexpr float kFellFar = 512;  // further across than this he was carried off, not fallen, units
constexpr float kFellPace = 0.35f;  // this share of the run
constexpr float kFallRun = 100;     // a run slower than this needs no easing ahead, units/s
constexpr size_t kLedgeAhead = 4;   // `kept_ledge`: the way's height over this many links on
constexpr float kLedgeDrop = 48;    // and a floor this far under its lowest is off it, units
constexpr float kDropDeep = 48;     // `drop_clears_harm`: a way down at least this far, units
constexpr float kDropFrom = 48;     // proved from this near its lip, units
constexpr float kDropFacing = 15;   // and with the view this near its way, degrees
constexpr float kRimAcross = 12;    // the aim nearer than this: the run's way read, not the aim's

// Whether the player's box taken from `from` by (x, y), over a stair or up `rise`, comes out over a
// fall of `deep` or more; a wall on the way is no fall.
bool falls_deep(const MoveWorld& world, Vec3f from, float x, float y, float rise,
                float deep = kDeepFall) {
  const Vec3f a{from.x, from.y, from.z + kStepHeight + rise};
  const Vec3f b{a.x + x, a.y + y, a.z};
  const HullTrace go = player_trace(world, a, b);
  if (go.startsolid || go.fraction < 1) return false;
  return player_trace(world, b, {b.x, b.y, from.z - deep}).fraction >= 1;
}

// The fall that costs him: a short one too while his way climbs, for its foot is where he starts
// again (city1's rubble, wound up 170 units, slid off time after time at a run).
float costly_fall(const Pilot& p, Vec3f at) {
  for (size_t i = p.k + 1; i < p.route.size() && i <= p.k + kClimbLinks; i++)
    if (node(*p.g, p.route[i]).origin.z - at.z >= kClimbs) return kClimbFall;
  return kDeepFall;
}

}  // namespace

// How long a fall of `down` units takes with `vz` up to begin with, s.
float fall_s(float down, float vz, float gravity) {
  return (vz + std::sqrt(std::fmax(0.f, vz * vz + 2 * gravity * down))) / gravity;
}

void note_fall(Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2) {
  if (p.set.fall_walk <= 0 || !s.onground) return;
  if (p.ledge_at.z - s.origin.z > kDeepFall && s.waterlevel == 0 &&
      across(p.ledge_at, s.origin) < kFellFar)
    p.fell_at[p.falls++ % kFellKept] = p.ledge_at;
  const bool down = l.kind == NavKind::drop || (l2 != nullptr && l2->kind == NavKind::drop) ||
                    l.mover >= 0 || l.ladder;
  p.ledge_at = down ? Vec3f{0, 0, -1e9f} : s.origin;
}

bool walks_at_body(Pilot& p, bool no_room) {
  if (!no_room) return false;
  if (p.clock_s - p.body_at_s > 1 || p.clock_s - p.body_from_s > kBodyWait + kBodyPush)
    p.body_from_s = p.clock_s;
  p.body_at_s = p.clock_s;
  return p.clock_s - p.body_from_s > kBodyWait;
}

float eased_pace(const Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2) {
  if (!s.onground)
    return p.set.fall_walk > 0 && p.clock_s - p.ledge_s < kLedgeAir_s ? p.set.fall_walk : 1.f;
  for (int32_t n = 0; p.set.fall_walk > 0 && n < std::min(p.falls, kFellKept); n++)
    if (length(p.fell_at[n] - s.origin) < kFellNear) return kFellPace;
  if (p.set.fall_walk > 0 && s.waterlevel < 2 && s.maxspeed > 0) {
    const bool now = l.kind == NavKind::drop;
    if (now || (l2 != nullptr && l2->kind == NavKind::drop)) {
      const Vec3f lip_at = node(*p.g, now ? p.route[p.k] : l.to).origin;
      const Vec3f down = node(*p.g, now ? l.to : l2->to).origin;
      if (lip_at.z - down.z >= kDropFar && across(s.origin, lip_at) < kDropEase) {
        const float t = fall_s(lip_at.z - down.z, 0, p.g->move.gravity);
        return std::clamp(across(lip_at, down) / t / s.maxspeed, kDropPace, 1.f);
      }
    }
  }
  if (p.set.lip_walk > 0 && (lip(p, l) || (l2 != nullptr && lip(p, *l2)))) return p.set.lip_walk;
  if (p.set.fall_walk <= 0 || s.waterlevel >= 2 || l.kind != NavKind::walk ||
      (l2 != nullptr && l2->kind != NavKind::walk))
    return 1;
  const Vec3f a = node(*p.g, p.route[p.k]).origin, b = node(*p.g, l.to).origin;
  Vec3f way{b.x - a.x, b.y - a.y, 0};
  if (across({}, way) < 1) return 1;
  normalize(way);
  const float x = way.y * kFallSide, y = -way.x * kFallSide;
  const float deep = costly_fall(p, s.origin);
  if (falls_deep(*s.world, s.origin, x, y, 0, deep) ||
      falls_deep(*s.world, s.origin, -x, -y, 0, deep))
    return p.set.fall_walk;
  const float run = across({}, s.velocity);
  if (run < kFallRun) return 1;
  const float on = kFallAhead / run;
  const float rise = std::fmax(0.f, s.velocity.z * on);
  return falls_deep(*s.world, s.origin, s.velocity.x * on, s.velocity.y * on, rise, deep)
             ? p.set.fall_walk
             : 1.f;
}

Vec3f mid_floor(const Pilot& p, const MoveWorld& world, Vec3f from, Vec3f aim) {
  const bool harm = nav_harm_near(*p.g, aim, kRimNear);
  const bool deep = !harm && p.set.fall_walk > 0;
  if (!harm && !deep) return aim;
  const float clear = deep ? kFallClear : kRimClear;
  // Across the way: along the route's leg where the aim is underfoot.
  Vec3f way{aim.x - from.x, aim.y - from.y, 0};
  if (across({}, way) < kRimAcross && p.k + 1 < p.route.size()) {
    const Vec3f a = node(*p.g, p.route[p.k]).origin, b = node(*p.g, p.route[p.k + 1]).origin;
    way = {b.x - a.x, b.y - a.y, 0};
  }
  if (across({}, way) < 1) return aim;
  normalize(way);
  const float rx = way.y, ry = -way.x;
  float room[2] = {0, 0};  // the floor to the right and to the left, units
  for (int side = 0; side < 2; side++)
    for (int i = 1; i <= (deep ? kFallSteps : kRimSteps); i++) {
      const float d = kRimStep * static_cast<float>(i) * (side == 0 ? 1.f : -1.f);
      if (deep ? falls_deep(world, aim, rx * d, ry * d, 0, costly_fall(p, from))
               : nav_falls_in_harm(world, aim, {aim.x + rx * d, aim.y + ry * d, aim.z}))
        break;
      room[side] = kRimStep * static_cast<float>(i);
    }
  const float middle = (room[0] - room[1]) / 2;
  float off = 0;
  if (room[0] < clear && room[1] < clear)
    off = middle;
  else if (room[1] < clear)
    off = std::fmin(clear - room[1], middle);
  else if (room[0] < clear)
    off = std::fmax(room[0] - clear, middle);
  return {aim.x + rx * off, aim.y + ry * off, aim.z};
}

bool drop_clears_harm(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B) {
  // (A deep way down is a walk to the nav where the walk itself runs off the lip: e3m2.)
  if ((l.kind != NavKind::drop && l.kind != NavKind::walk) || S.z - B.z < kDropDeep ||
      s.world == nullptr || !over_harm(*p.g, s.world, S, B))
    return false;
  if (!s.onground) return true;
  if (across(s.origin, S) > kDropFrom) return false;
  const float off = wrap(p.yaw - yaw_at(s.origin, B));
  if (off > kDropFacing || off < -kDropFacing) return false;
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  return prove_link(*s.world, move, s.origin, B, NavKind::drop, 0, p.g->set).reached;
}

Vec3f corner_target(const PilotSense& s, Vec3f b, Vec3f c) {
  constexpr float kAtCorner = 20;  // this near the corner it is turned, units
  const float past = (s.origin.x - b.x) * (c.x - b.x) + (s.origin.y - b.y) * (c.y - b.y);
  return across(s.origin, b) < kAtCorner || past > 0 ? c : b;
}

bool hangs_on_ladder(const PilotSense& s, Vec3f to) {
  constexpr float kHangs = 20;  // slower than this he hangs, units/s: a fall passes it in 25 ms
  return !s.onground && s.waterlevel < 2 && to.z > s.origin.z + 1 && length(s.velocity) < kHangs;
}

bool fall_onto(Pilot& p, const PilotSense& s, Want& w) {
  if (p.set.fall_walk <= 0 || s.onground || s.waterlevel > 0 || p.airborne) return false;
  for (size_t k = p.k; k < p.k + 3 && k + 1 < p.route.size(); k++) {
    const NavLink* l = link_of(*p.g, p.route[k], p.route[k + 1]);
    if (l == nullptr) return false;
    const Vec3f lip_at = node(*p.g, p.route[k]).origin, down = node(*p.g, l->to).origin;
    if (l->kind == NavKind::walk) continue;
    if (l->kind != NavKind::drop || l->mover >= 0 || lip_at.z - down.z < kDropFar ||
        s.origin.z <= down.z || across(s.origin, lip_at) > kDropEase)
      return false;
    p.k = k;
    const float t = fall_s(s.origin.z - down.z, s.velocity.z, p.g->move.gravity);
    const Vec3f off{down.x - s.origin.x - s.velocity.x * t, down.y - s.origin.y - s.velocity.y * t,
                    0};
    w.yaw = p.yaw;
    w.forward = 0;
    w.side = 0;
    if (across({}, off) > kLandNear) {
      const double rel = static_cast<double>(heading(off.x, off.y) - p.yaw) * (core::kPi / 180);
      w.forward = static_cast<float>(core::libm::cos(rel));
      w.side = static_cast<float>(-core::libm::sin(rel));
    }
    return true;
  }
  return false;
}

bool hop_out(const Pilot& p, const PilotSense& s, float t, Want& w) {
  if (p.g == nullptr || p.airborne || p.jump_pressed || p.mode != PilotMode::walk || !s.onground ||
      s.waterlevel >= 2 || t - p.best_s < kHopOut_s || p.k + 1 >= p.route.size())
    return false;
  const Vec3f a = node(*p.g, p.route[p.k]).origin, b = node(*p.g, p.route[p.k + 1]).origin;
  const float up = std::fmin(a.z, b.z) - s.origin.z;
  if (up <= kStepHeight || up > kHopOutMost) return false;
  const Vec3f to = across(s.origin, a) > across(a, b) ? a : b;
  w.yaw = unwrap(yaw_at(s.origin, to), p.yaw);
  w.forward = 1;
  w.side = 0;
  w.jump = true;
  return true;
}

float way_floor(const Pilot& p, Vec3f at, float reach) {
  if (p.g == nullptr || p.airborne || p.mode != PilotMode::walk) return kNoPit;
  float lowest = at.z;
  for (size_t j = p.k; j < p.route.size(); j++) {
    const Vec3f n = node(*p.g, p.route[j]).origin;
    lowest = std::fmin(lowest, n.z);
    if (j > p.k && across(at, n) > reach + kWayPast) break;
    if (j + 1 >= p.route.size()) break;
    const NavLink* l = link_of(*p.g, p.route[j], p.route[j + 1]);
    if (l == nullptr || l->kind != NavKind::walk) return kNoPit;
  }
  return lowest - kLedgeDrop;
}

float kept_ledge(const Pilot& p, Vec3f at) {
  if (p.g == nullptr || p.airborne || (p.mode != PilotMode::walk && p.mode != PilotMode::run_up) ||
      p.k + 1 >= p.route.size())
    return 0;
  float lowest = at.z;
  for (size_t j = p.k; j < p.route.size() && j <= p.k + kLedgeAhead; j++)
    lowest = std::fmin(lowest, node(*p.g, p.route[j]).origin.z);
  return at.z - lowest + kLedgeDrop;
}

}  // namespace ge::shooterbots::pilot_parts
