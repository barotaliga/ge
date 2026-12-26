// The middle of a thin floor (pilot_rim.hpp).
//
// ge:summary The pilot's aim on a floor beside lava or slime moved off its lip: the sides looked at
// ge:keywords pilot fly_back air-brake overshoot wades_over ankle-slime off_lid trap-door
// ge:keywords rim beam ledge lip middle centre thin-floor thinfloor lava slime mid_floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#include "bot/brain/pilot_rim.hpp"

#include <algorithm>
#include <cmath>

#include "bot/brain/look_ahead.hpp"
#include "bot/brain/pilot_step_parts.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr float kRimNear = 64;        // looked at only this near a harm node, units across
constexpr float kRimStep = 8;         // the side looked along in these steps, units
constexpr int kRimSteps = 5;          // this many of them each side for harm
constexpr int kFallSteps = 9;         // and for a deep fall, units
constexpr float kRimClear = 24;       // off a lip by this much where the floor has the room, units
constexpr float kWayPast = 48;        // `way_floor`: a box and a half past the flight
constexpr float kHopOut_s = 0.4f;     // `hop_out`: no nearer for this long first, s
constexpr double kHopLeaves_s = 0.2;  // off the floor this soon after he means the jump, s
constexpr float kHopOutMost = 42;    // and the way no further over his feet's level, units (a jump)
constexpr double kBodyWait = 2;      // `walks_at_body`: waited for a player this long, seconds,
constexpr double kBodyPush = 2;      // then walked at him this long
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
constexpr float kKillFall = 400;    // `falls_to_kill`: looked for this far down, units
constexpr float kKillBank = 64;     // and a killing box this near where he lands, units
constexpr float kDropFrom = 48;     // proved from this near its lip, units
constexpr float kDropFacing = 15;   // and with the view this near its way, degrees
constexpr float kWadeLong = 48;     // `wades_over`: a walk past the next cell, units
constexpr float kFeetIn = -22;      // his feet, under his origin, units
constexpr float kAnkles = -10;      // and over the ankles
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

// Whether the player's box taken from `from` by (x, y) comes down over a killing trigger's box or
// beside one, where the floor may slope into it (ware1's tracks, between two banks 70 units under
// the ledge past them).
bool falls_to_kill(const NavGraph& g, const MoveWorld& world, Vec3f from, float x, float y) {
  if (g.hurt_boxes.empty() || !falls_deep(world, from, x, y, 0, kDropDeep)) return false;
  const Vec3f off{from.x + x, from.y + y, from.z};
  const Vec3f end = player_trace(world, off, {off.x, off.y, off.z - kKillFall}).endpos;
  for (size_t k = 0; k < g.hurt_boxes.size(); k++) {
    if (g.hurt_off != nullptr && k < g.hurt_off->size() &&
        (*g.hurt_off)[k].load(std::memory_order_relaxed) != 0)
      continue;
    const NavBox& b = g.hurt_boxes[k];
    if (end.x > b.mins.x - kKillBank && end.x < b.maxs.x + kKillBank &&
        end.y > b.mins.y - kKillBank && end.y < b.maxs.y + kKillBank && b.mins.z < from.z &&
        b.maxs.z > end.z - kKillBank)
      return true;
  }
  return false;
}

// The fall that costs him: a short one too while his way climbs, for its foot is where he starts
// again (city1's rubble, wound up 170 units, slid off time after time at a run).
float costly_fall(const Pilot& p, Vec3f at) {
  for (size_t i = p.k + 1; i < p.route.size() && i <= p.k + kClimbLinks; i++)
    if (node(*p.g, p.route[i]).origin.z - at.z >= kClimbs) return kClimbFall;
  return kDeepFall;
}

// Whether his walk `l` along a moving platform's top ends where the jump `l2` leaves it well off to
// the side: at a run he was over its edge before he had turned (hangar2's loaders in the pool: the
// run north to the jump back south-east).
bool turns_to_jump(const Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2) {
  constexpr float kNear = 64;      // this near the jump's start, units
  constexpr float kTurned = 0.6f;  // the cosine of the turn from which he slows for it
  if (l2 == nullptr || l2->kind != NavKind::jump || l.kind != NavKind::walk) return false;
  const NavNode &a = node(*p.g, p.route[p.k]), &b = node(*p.g, l.to), &c = node(*p.g, l2->to);
  const NavMover* m = mover_of(p.g->movers, b.mover);
  if (a.mover != b.mover || m == nullptr || !moving_platform(*m)) return false;
  Vec3f way{b.origin.x - s.origin.x, b.origin.y - s.origin.y, 0};
  Vec3f leap{c.origin.x - b.origin.x, c.origin.y - b.origin.y, 0};
  if (normalize(way) > kNear) return false;
  normalize(leap);
  return dot(way, leap) < kTurned;
}

}  // namespace

bool over_kill(const NavGraph& g, const MoveWorld& world, Vec3f at) {
  return falls_to_kill(g, world, at, 0, 0);
}

// How long a fall of `down` units takes with `vz` up to begin with, s.
float fall_s(float down, float vz, float gravity) {
  return (vz + std::sqrt(std::fmax(0.f, vz * vz + 2 * gravity * down))) / gravity;
}

namespace {
// A campaign's bot walks where he fell before; a match's keeps his pace.
bool remembers_falls(const Pilot& p) { return p.set.fall_walk > 0 || p.set.lip_walk > 0; }
}  // namespace

void note_fall(Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2) {
  if (!remembers_falls(p) || !s.onground) return;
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

Vec3f slid_with(const Pilot& p, Vec3f at, Vec3f target) {
  constexpr float kBorne = 36;   // units
  constexpr float kAhead = 256;  // units: as far on as he looks along his way
  constexpr float kLevel = 18;   // units: a step
  if (!p.floor_slides() || p.g == nullptr) return target;
  Vec3f to = target;
  for (size_t i = p.k + 1; i < p.route.size(); i++) {
    const Vec3f n = node(*p.g, p.route[i]).origin;
    if (std::fabs(n.z - target.z) > kLevel || across(n, target) > kAhead) break;
    to = n;
  }
  const float n = std::sqrt(p.floor_goes.x * p.floor_goes.x + p.floor_goes.y * p.floor_goes.y);
  const Vec3f way{p.floor_goes.x / n, p.floor_goes.y / n, 0};
  // Never back against the way it goes, or he comes off the wall before he is over.
  const float on = std::max(kBorne, (at.x - to.x) * way.x + (at.y - to.y) * way.y);
  return {to.x + way.x * on, to.y + way.y * on, target.z};
}

float eased_pace(const Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2) {
  if (p.floor_slides()) return 1;
  // Off a platform that passes the floor without waiting: at a run, or it is past the opening
  // before he is through it (fact2's cars, over their deep shaft).
  if (p.set.board_free && l.kind == NavKind::walk && l.mover >= 0 &&
      node(*p.g, l.to).mover != l.mover) {
    const NavMover* m = mover_of(p.g->movers, l.mover);
    if (m != nullptr && moving_platform(*m) && never_waits(*m) &&
        steps_off_now(p, s, *m, node(*p.g, l.to)))
      return 1;
  }
  if (!s.onground)
    return p.set.fall_walk > 0 && p.clock_s - p.ledge_s < kLedgeAir_s ? p.set.fall_walk : 1.f;
  for (int32_t n = 0; remembers_falls(p) && n < std::min(p.falls, kFellKept); n++)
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
  if (p.set.lip_walk > 0 && turns_to_jump(p, s, l, l2)) return 0.4f;  // the run's share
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
               : nav_falls_in_harm(world, aim, {aim.x + rx * d, aim.y + ry * d, aim.z}) ||
                     falls_to_kill(*p.g, world, aim, rx * d, ry * d))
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

int32_t off_lid(const NavGraph& g, int32_t from, Vec3f at, const ClearWay& clear, bool door) {
  // The node this far under him or more, units: over a step up under a door known to be there.
  const float kUnderLid = door ? 24.f : 32.f;
  // The floor beside it looked for this far across, units (cool1's grate is 488 by 220).
  const float kAside = door ? 256.f : 128.f;
  if (from < 0) return from;
  const NavNode& n = node(g, from);
  if (n.swim || at.z - n.origin.z < kUnderLid) return from;
  // Off a ledge's edge the fall to it is open: that node is where he goes.
  if (!door && clear({n.origin.x, n.origin.y, at.z}, n.origin)) return from;
  const Vec3f up{0, 0, kStepHeight};
  int32_t best = from;
  float best_d = kAside;
  for (size_t k = 0; k < g.nodes.size(); k++) {
    const NavNode& c = g.nodes[k];
    const float dz = c.origin.z - at.z, d = across(at, c.origin);
    if (c.swim || c.links == 0 || dz > kStepHeight || dz < -kStepHeight || d >= best_d) continue;
    if (!clear(at + up, c.origin + up)) continue;
    best = static_cast<int32_t>(k);
    best_d = d;
  }
  return best;
}

int32_t off_ledge(const NavGraph& g, int32_t from, Vec3f at, const ClearWay& clear, float over,
                  float rise) {
  constexpr float kAside = 96;  // the floor below looked for this far aside
  constexpr float kUnder = 96;  // and this far under him
  constexpr float kOver = 4;    // the node over him more than this past a step up
  if (from < 0) return -1;
  const NavNode& n = node(g, from);
  if (n.swim || n.origin.z <= at.z + kStepHeight + kOver) return -1;
  int32_t best = -1;
  float best_d = kAside;
  for (size_t k = 0; k < g.nodes.size(); k++) {
    const NavNode& c = g.nodes[k];
    const float dz = at.z - c.origin.z, d = across(at, c.origin);
    if (c.swim || c.mover >= 0 || dz < -rise || dz > kUnder || d >= best_d) continue;
    const Vec3f high{c.origin.x, c.origin.y, at.z + over};
    if (!clear(at + Vec3f{0, 0, over}, high) || !clear(high, c.origin + Vec3f{0, 0, 1})) continue;
    best = static_cast<int32_t>(k);
    best_d = d;
  }
  return best;
}

bool nav_harm_at(const NavGraph& g, int32_t node) {
  return node >= 0 && static_cast<size_t>(node) < g.harm.size() &&
         g.harm[static_cast<size_t>(node)] != 0;
}

bool wades_over(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B) {
  if (l.kind != NavKind::walk || s.world == nullptr || p.g == nullptr || across(S, B) < kWadeLong)
    return false;
  const Vec3f mid{(S.x + B.x) / 2, (S.y + B.y) / 2, S.z < B.z ? S.z : B.z};
  const auto in = [&](float dz) { return water_contents(*s.world, {mid.x, mid.y, mid.z + dz}); };
  return in(kFeetIn) == kContentsSlime && in(kAnkles) != kContentsSlime;
}

bool drop_by_harm(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B) {
  // (A deep way down is a walk to the nav where the walk itself runs off the lip: e3m2.)
  return (l.kind == NavKind::drop || l.kind == NavKind::walk) && S.z - B.z >= kDropDeep &&
         s.world != nullptr && over_harm(*p.g, s.world, S, B) &&
         (!s.onground || across(s.origin, S) <= kDropFrom);
}

bool drop_clears_harm(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B) {
  if (!drop_by_harm(p, s, l, S, B)) return false;
  if (!s.onground) return true;
  const float off = wrap(p.yaw - yaw_at(s.origin, B));
  if (off > kDropFacing || off < -kDropFacing) return false;
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  return prove_link(*s.world, move, s.origin, B, NavKind::drop, 0, p.g->set).reached;
}

Vec3f corner_target(const PilotSense& s, Vec3f b, Vec3f c) {
  constexpr float kAtCorner = 20;  // this near the corner it is turned, units
  // Not from above it: a corner he comes down to is come down to first (base1's ledge over the
  // first hall: "past" the landing under him he pressed into the wall toward the place after it).
  if (s.origin.z - b.z > kStepHeight) return b;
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

bool hop_out(Pilot& p, const PilotSense& s, float t, Want& w) {
  if (p.g == nullptr || p.airborne || p.jump_pressed || p.mode != PilotMode::walk || !s.onground ||
      s.waterlevel >= 2 || t - p.best_s < kHopOut_s || p.k + 1 >= p.route.size())
    return false;
  const Vec3f a = node(*p.g, p.route[p.k]).origin, b = node(*p.g, p.route[p.k + 1]).origin;
  const float up = std::fmin(a.z, b.z) - s.origin.z;
  if (up <= kStepHeight || up > kHopOutMost) return false;
  Vec3f to = across(s.origin, a) > across(a, b) ? a : b;
  // Not at the end a jump does not reach: with one rim 48 over him and the other 32, he jumped at
  // the higher one until the time ran out.
  if (to.z - s.origin.z > kHopOutMost) {
    to = a.z < b.z ? a : b;
    // In the air the keys stay on it, off his way (`hop_on`).
    p.pocket_to = to;
    p.pocket_s = p.clock_s;
  }
  w.yaw = unwrap(yaw_at(s.origin, to), p.yaw);
  w.forward = 1;
  w.side = 0;
  w.jump = true;
  return true;
}

bool hop_on(Pilot& p, const PilotSense& s, Want& w) {
  if (p.pocket_s < 0) return false;
  if ((s.onground && p.clock_s - p.pocket_s > kHopLeaves_s) || s.waterlevel >= 2 ||
      across(s.origin, p.pocket_to) < kLandNear) {
    p.pocket_s = -1;
    return false;
  }
  w.yaw = unwrap(yaw_at(s.origin, p.pocket_to), p.yaw);
  w.forward = 1;
  w.side = 0;
  return true;
}

namespace {

// Whether there is floor to stand on under `at`, within a step under `z`: a wall's bevelled side is
// none (ware1's middle wall, its top half as wide as its foot).
bool stands_at(const MoveWorld& world, Vec3f at, float z) {
  constexpr float kFlat = 0.7f;  // the steepest floor's normal
  const HullTrace tr = player_trace(world, at, {at.x, at.y, z - kStepHeight});
  return tr.fraction < 1 && (tr.startsolid || tr.plane.normal.z >= kFlat);
}

}  // namespace

Vec3f mid_landing(const PilotSense& s, Vec3f b) {
  constexpr float kFloorStep = 4;   // the floor felt along in these steps, units
  constexpr int kFloorSteps = 12;   // no further each way: wide enough to stop on
  constexpr float kSlides = 0.35f;  // come down on this share of it: he slides on over the rest
  constexpr float kRim = 20;        // and at least this far on over its near rim, units
  const float v = root_of(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
  if (s.world == nullptr || v < 1) return b;
  const float x = s.velocity.x / v, y = s.velocity.y / v;
  // How far the floor under `b` goes on toward his flight (-1) or with it (+1).
  const auto floor_to = [&](float side) {
    float far = 0;
    for (int i = 1; i <= kFloorSteps; i++) {
      const float d = kFloorStep * static_cast<float>(i);
      const Vec3f at{b.x + side * d * x, b.y + side * d * y, b.z + 1};
      if (player_trace(*s.world, {b.x, b.y, b.z + 1}, at).fraction < 1) break;  // a wall
      if (!stands_at(*s.world, at, b.z)) break;
      far = d;
    }
    return far;
  };
  const float on = floor_to(1);
  const float before = floor_to(-1);
  // A node on the near rim: a little on over it, or the last of the flight comes down short of it
  // by a unit or two, his feet at the side (ware1's middle wall between the tracks).
  if (before < kRim) {
    const float over = std::fmin(kRim - before, kSlides * on);
    return {b.x + over * x, b.y + over * y, b.z};
  }
  if (on >= kFloorStep * kFloorSteps) return b;
  const float back = std::fmax(before - kSlides * (before + on), 0.f);
  return {b.x - back * x, b.y - back * y, b.z};
}

namespace {

constexpr float kAnyPace = 1e9f;
constexpr float kNarrow = 48;  // a platform with this much floor past it takes any run, units

// The fastest off the ground that comes down within half of the `on` units of floor past a landing
// `across` away and `down` below him, the air's keys braking him.
float pace_down_on(const MoveSettings& move, float across, float down, float on) {
  constexpr float kLeapSpeed = 270;  // a jump's rise, units/s
  constexpr float kBraked = 30;      // the air's keys take this off with no trouble, units/s
  const float g = move.gravity > 0 ? move.gravity : 800;
  const float rise = kLeapSpeed * kLeapSpeed + 2 * g * down;
  if (rise <= 0) return kAnyPace;
  return (across + on * 0.5f) * g / (kLeapSpeed + root_of(rise)) + kBraked;
}

}  // namespace

float narrow_pace(const MoveSettings& move, const PilotSense& s, Vec3f to) {
  constexpr float kStep = 4;  // the floor felt along in these steps, units
  // This much floor past it takes any run. (Half as much is flown past at a full run by a short
  // jump: ware1's rail 64 units wide, 115 from the edge, crossed in the air at 307 units/s.)
  constexpr float kWide = 96;
  Vec3f way{to.x - s.origin.x, to.y - s.origin.y, 0};
  const float across = normalize(way);
  if (!air_carries(move) || s.world == nullptr || across < 1) return kAnyPace;
  float on = 0;
  while (on < kWide) {
    const Vec3f at{to.x + way.x * (on + kStep), to.y + way.y * (on + kStep), to.z + 1};
    if (player_trace(*s.world, {to.x, to.y, to.z + 1}, at).fraction < 1) return kAnyPace;  // a wall
    if (!stands_at(*s.world, at, to.z)) break;
    on += kStep;
  }
  return on >= kWide ? kAnyPace : pace_down_on(move, across, s.origin.z - to.z, on);
}

float platform_pace(const Pilot& p, const PilotSense& s) {
  constexpr float kSlides = 32;  // kept of the floor past the node to come to a stand on, units
  if (p.g == nullptr || p.k + 1 >= p.route.size() || !air_carries(p.g->move)) return kAnyPace;
  const NavNode& b = node(*p.g, p.route[p.k + 1]);
  const NavLink* l = link_of(*p.g, p.route[p.k], p.route[p.k + 1]);
  const NavMover* m = mover_of(p.g->movers, b.mover);
  if (l == nullptr || l->kind != NavKind::jump || l->mover != b.mover || l->stop < 0 ||
      m == nullptr || !moving_platform(*m) || static_cast<size_t>(l->stop) >= m->stops.size())
    return kAnyPace;
  Vec3f way{b.origin.x - s.origin.x, b.origin.y - s.origin.y, 0};
  const float across = normalize(way);
  if (across < 1) return kAnyPace;
  // Its top where he lands on it: what is left of it past the node along his way.
  const Vec3f off = m->stops[static_cast<size_t>(l->stop)] - m->rest;
  const Vec3f lo = m->absmin + off, hi = m->absmax + off;
  float on = kNarrow + kSlides;
  if (way.x > 0.01f) on = std::fmin(on, (hi.x - b.origin.x) / way.x);
  if (way.x < -0.01f) on = std::fmin(on, (lo.x - b.origin.x) / way.x);
  if (way.y > 0.01f) on = std::fmin(on, (hi.y - b.origin.y) / way.y);
  if (way.y < -0.01f) on = std::fmin(on, (lo.y - b.origin.y) / way.y);
  // (It moves on under him, and the view of it lags: his feet slide some of that floor.)
  if (on >= kNarrow + kSlides) return kAnyPace;
  return pace_down_on(p.g->move, across, s.origin.z - b.origin.z, std::fmax(on - kSlides, 0.f));
}

bool small_platform(const Pilot& p) {
  if (p.g == nullptr || p.k + 1 >= p.route.size()) return false;
  // From where the jump leaves: what the floor past its node can stop at the end of that flight.
  PilotSense from;
  from.origin = node(*p.g, p.route[p.k]).origin;
  return platform_pace(p, from) < p.g->move.maxspeed;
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

bool wait_off_lip(const Pilot& p, const PilotSense& s, Want& w) {
  constexpr float kStill = 40;      // slower than this he stands, units/s
  constexpr float kSlide_s = 0.2f;  // a slide goes on about this long, the hand's time in it, s
  constexpr float kMiddle = 17;     // this far that way his box is off a floor that ends under him
  constexpr float kBack = 0.3f;     // the share of the run he steps back at
  if (p.set.lip_walk <= 0 || p.mode != PilotMode::wait || s.world == nullptr || s.waterlevel >= 2 ||
      w.jump || nav_on_mover_top(s.movers, s.origin))
    return false;
  const float speed = across({}, s.velocity);
  if (speed > kStill) {
    const float on = kSlide_s + kMiddle / speed;
    if (!falls_deep(*s.world, s.origin, s.velocity.x * on, s.velocity.y * on, 0)) return false;
    brake_keys(p, s, w);
    return true;
  }
  if (!s.onground || w.forward != 0 || w.side != 0) return false;
  Vec3f away;
  for (int k = 0; k < 8; k++) {
    const double a = k * (core::kPi / 4);
    const float x = static_cast<float>(core::libm::cos(a)),
                y = static_cast<float>(core::libm::sin(a));
    if (!falls_deep(*s.world, s.origin, x * kMiddle, y * kMiddle, 0)) continue;
    away.x -= x;
    away.y -= y;
  }
  const float far = across({}, away);
  if (far < 0.5f ||
      falls_deep(*s.world, s.origin, away.x / far * kMiddle, away.y / far * kMiddle, 0))
    return false;
  const double rel = static_cast<double>(heading(away.x, away.y) - p.yaw) * (core::kPi / 180);
  w.forward = kBack * static_cast<float>(core::libm::cos(rel));
  w.side = -kBack * static_cast<float>(core::libm::sin(rel));
  return true;
}

float kept_ledge(const Pilot& p, Vec3f at) {
  if (p.g == nullptr || p.airborne ||
      (p.mode != PilotMode::walk && p.mode != PilotMode::run_up && p.mode != PilotMode::wait) ||
      p.k + 1 >= p.route.size())
    return 0;
  float lowest = at.z;
  for (size_t j = p.k; j < p.route.size() && j <= p.k + kLedgeAhead; j++) {
    lowest = std::fmin(lowest, node(*p.g, p.route[j]).origin.z);
    // Where a platform takes him down to is no floor to step off onto before it is here (e3m4's
    // train in its well: he fell the 370 units to the water some ten times a map).
    const NavLink* l = j + 1 < p.route.size() ? link_of(*p.g, p.route[j], p.route[j + 1]) : nullptr;
    if (l != nullptr && l->kind == NavKind::ride) break;
  }
  return at.z - lowest + kLedgeDrop;
}

bool fly_back(const MoveSettings& move, const Pilot& p, const PilotSense& s, Vec3f B, int msec,
              Want& w) {
  constexpr float kSlides = 24;     // a floor there this much further on holds him, units
  constexpr float kUnder = 24;      // and one no further under `B`'s, units,
  constexpr float kClimbed = 90;    // or this far where only a long way back is at stake
  constexpr float kNoBrake = 60;    // slower than this he comes down where he is, units/s
  constexpr float kNearView = 32;   // nearer than this across, the view is left where it is
  constexpr double kPressed = 0.5;  // a key counts as down past this much of its axis
  if (move.air_wish_cap <= 0 || s.world == nullptr || msec <= 0) return false;
  const float grav = move.gravity > 0 ? move.gravity : 800;
  const float dt = static_cast<float>(msec) * 0.001f;
  const float accel = move.air_accel != 0 ? move.air_accel : move.accelerate;
  // Flown on to where keys pressed now come down, with the ones asked for before them.
  Vec3f o = s.origin, v = s.velocity;
  ai::Hands h = p.hands;
  const double wanted[4] = {p.wanted[0], p.wanted[1], p.wanted[2], 0};
  double out[4] = {};
  const size_t n = h.axes() < 4 ? h.axes() : 4;
  const double late = h.spec(1).delay_s;
  for (int i = 0; (i + 0.5) * msec < late * 1000; i++) {
    h.step(std::span<const double>(wanted, n), std::span<double>(out, n));
    const float f = out[1] > kPressed ? 1.f : out[1] < -kPressed ? -1.f : 0.f;
    const float r = out[2] > kPressed ? 1.f : out[2] < -kPressed ? -1.f : 0.f;
    if (f != 0 || r != 0) {
      const ViewAxes ax = angle_vectors({0, static_cast<float>(out[0]), 0});
      Vec3f dir{ax.forward.x * f + ax.right.x * r, ax.forward.y * f + ax.right.y * r, 0};
      normalize(dir);
      const float room = move.air_wish_cap - (v.x * dir.x + v.y * dir.y);
      if (room > 0) v = v + dir * std::min(room, accel * move.maxspeed * dt);
    }
    v.z -= grav * dt;
    o = o + v * dt;
  }
  const float disc = v.z * v.z + 2 * grav * (o.z - B.z);
  const float speed = across({}, v);
  if (disc < 0 || speed < kNoBrake) return false;
  const float t = (v.z + std::sqrt(disc)) / grav;
  if (t <= 0) return false;
  // Down at `B`'s height, and a little further on: a floor under both, or a wall before them.
  const float on = kSlides / speed;
  const Vec3f past{o.x + v.x * t, o.y + v.y * t, B.z + 1};
  if (across(o, past) <= across(o, B)) return false;
  const float under = p.harm_far || p.deep_jump ? kUnder : kClimbed;
  const auto held = [&](Vec3f at) {
    return player_trace(*s.world, {B.x, B.y, B.z + 1}, at).fraction < 1 ||
           player_trace(*s.world, at, {at.x, at.y, at.z - under}).fraction < 1;
  };
  if (held(past) && held({past.x + v.x * on, past.y + v.y * on, past.z})) return false;
  w.yaw = across(s.origin, B) > kNearView ? unwrap(yaw_at(s.origin, B), p.yaw) : p.yaw;
  const float rel = wrap(heading(-v.x, -v.y) - view_when_keys_land(p, w.yaw, msec)) * kDegToRad;
  w.forward = static_cast<float>(core::libm::cos(rel));
  w.side = -static_cast<float>(core::libm::sin(rel));
  return true;
}

Vec3f step_from(const MoveWorld& world, Vec3f S, Vec3f dir) {
  constexpr float kRoom = 24;  // to the lip, units
  constexpr float kLook = 4;   // looked at this far apart
  const auto floored = [&](Vec3f at) {
    const HullTrace tr = player_trace(world, at, {at.x, at.y, at.z - kStepHeight - 2});
    return !tr.startsolid && tr.fraction < 1;
  };
  float lip = kLook;
  while (lip < kRoom && floored(S + dir * lip)) lip += kLook;
  float back = 0;
  while (back + lip < kRoom) {
    const Vec3f at = S - dir * (back + kLook);
    if (player_trace(world, S, at).fraction < 1 || !floored(at)) break;
    back += kLook;
  }
  return S - dir * back;
}

}  // namespace ge::shooterbots::pilot_parts
