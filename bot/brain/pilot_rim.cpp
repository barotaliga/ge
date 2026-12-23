// The middle of a thin floor (pilot_rim.hpp).
//
// ge:summary The pilot's aim on a floor beside lava or slime moved off its lip: the sides looked at
// ge:keywords pilot rim beam ledge lip middle centre thin-floor thinfloor lava slime mid_floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#include "bot/brain/pilot_rim.hpp"

#include <cmath>

#include "bot/brain/look_ahead.hpp"
#include "bot/brain/pilot_step_parts.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr float kRimNear = 64;     // looked at only this near a harm node, units across
constexpr float kRimStep = 8;      // the side looked along in these steps, units
constexpr int kRimSteps = 5;       // this many of them each side
constexpr float kRimClear = 24;    // off a lip by this much where the floor has the room, units
constexpr float kWayPast = 48;     // `way_floor`: a box and a half past the flight
constexpr size_t kLedgeAhead = 4;  // `kept_ledge`: the way's height over this many links on
constexpr float kLedgeDrop = 48;   // and a floor this far under its lowest is off it, units
constexpr float kDropDeep = 48;    // `drop_clears_harm`: a way down at least this far, units
constexpr float kDropFrom = 48;    // proved from this near its lip, units
constexpr float kDropFacing = 15;  // and with the view this near its way, degrees
constexpr float kRimAcross = 12;   // the aim nearer than this: the run's way read, not the aim's

}  // namespace

Vec3f mid_floor(const Pilot& p, const MoveWorld& world, Vec3f from, Vec3f aim) {
  if (!nav_harm_near(*p.g, aim, kRimNear)) return aim;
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
    for (int i = 1; i <= kRimSteps; i++) {
      const float d = kRimStep * static_cast<float>(i) * (side == 0 ? 1.f : -1.f);
      if (nav_falls_in_harm(world, aim, {aim.x + rx * d, aim.y + ry * d, aim.z})) break;
      room[side] = kRimStep * static_cast<float>(i);
    }
  const float middle = (room[0] - room[1]) / 2;
  float off = 0;
  if (room[0] < kRimClear && room[1] < kRimClear)
    off = middle;
  else if (room[1] < kRimClear)
    off = std::fmin(kRimClear - room[1], middle);
  else if (room[0] < kRimClear)
    off = std::fmax(room[0] - kRimClear, middle);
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
