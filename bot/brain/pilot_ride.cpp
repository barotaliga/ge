// Carried on a mover (pilot_step_parts.hpp): a plat, a moving platform, an elevator.
//
// ge:summary The pilot carried: onto the car's middle and held there, an elevator's button pressed
// ge:keywords pilot ride ride_along plat train car platform elevator middle carried small-car
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#include <algorithm>

#include "bot/brain/pilot_step_parts.hpp"
#include "shooter/server.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr float kSmallCar =
    72;  // a moving top a player is hardly narrower than, its margins in, units
constexpr float kSmallStill = 20;  // stood still on within this of it, units
constexpr float kPlatAtRest = 12;  // a plat this near its rest has not started up, units
constexpr size_t kOffAhead = 12;   // nodes along his route looked at for one beside a raised lift
constexpr float kOffFall = 240;  // the most he steps off it down, units (a fall that hurts nobody)

// Whether `at` is clear of the box by a player's half width across: a step to it leaves the top.
bool off_top(Vec3f at, Vec3f lo, Vec3f hi) {
  return at.x + kPlayerMins.x >= hi.x || at.x + kPlayerMaxs.x <= lo.x ||
         at.y + kPlayerMins.y >= hi.y || at.y + kPlayerMaxs.y <= lo.y;
}

}  // namespace

bool lifted_off_his_way(const Pilot& p, const PilotSense& s, float dt) {
  constexpr float kRising = 20;  // going up this fast, units/s
  constexpr float kHurts = 200;  // a ride this high: a step off its top hurts, units
  if (p.set.lip_walk <= 0 || p.mode != PilotMode::walk || !s.onground || s.waterlevel >= 2 ||
      dt <= 0 || p.k + 1 >= p.route.size() || (s.origin.z - p.belt_from.z) / dt < kRising ||
      s.origin.z - node(*p.g, p.route[p.k + 1]).origin.z <= kStepHeight)
    return false;
  return std::ranges::any_of(s.movers, [&](const NavMover& m) {
    const NavMover* rest = mover_of(p.g->movers, m.ent);
    return rest != nullptr && ridden(*rest) && !moving_platform(*rest) &&
           std::abs(rest->travel.z) >= kHurts && aboard(p, s, m.ent) &&
           m.absmin.z - rest->absmin.z > kStepHeight;
  });
}

size_t off_raised_lift(const Pilot& p, const PilotSense& s) {
  const NavGraph& g = *p.g;
  if (s.world == nullptr || !s.onground || s.waterlevel >= 2 || p.k + 2 >= p.route.size())
    return p.k;
  const NavMover* now = nullptr;
  for (const NavMover& m : s.movers) {
    const NavMover* rest = mover_of(g.movers, m.ent);
    if (rest == nullptr || !ridden(*rest) || moving_platform(*rest) || !aboard(p, s, m.ent) ||
        m.absmin.z - rest->absmin.z <= kStepHeight)
      continue;
    now = &m;
    break;
  }
  if (now == nullptr) return p.k;
  for (size_t j = p.k + 1; j < p.route.size() && j <= p.k + kOffAhead; j++) {
    // Only along the floor under him: a ride, a jump or a drop has a start of its own.
    const NavLink* l = link_of(g, p.route[j - 1], p.route[j]);
    if (l == nullptr || l->kind != NavKind::walk || l->teleport) return p.k;
    const Vec3f to = node(g, p.route[j]).origin;
    const float down = s.origin.z - to.z;
    if (down <= kStepHeight || down > kOffFall) return p.k;
    if (!off_top(to, now->absmin, now->absmax)) continue;
    if (static_cast<size_t>(p.route[j]) < g.harm.size() &&
        g.harm[static_cast<size_t>(p.route[j])] != 0)
      return p.k;
    const Vec3f over{to.x, to.y, s.origin.z};
    if (ge::shooter::player_trace(*s.world, s.origin, over).fraction < 1) continue;
    if (ge::shooter::player_trace(*s.world, over, to).fraction < 1) continue;
    return j - 1;
  }
  return p.k;
}

const char* ride_along(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f B, Want& w) {
  const NavGraph& g = *p.g;
  const char* why = nullptr;
  // Over to the top node while carried: the links off the top start there, and a player who
  // boarded at an edge (late hands) walks off the far side of it. On a moving platform the
  // spot is the top node's place on its top wherever it is now (he stands still on it).
  Vec3f spot = B;
  bool platform = false;
  bool press = false, small_car = false;  // into an elevator's button; a small moving top
  if (const NavMover* rm = mover_of(g.movers, l.mover);
      rm != nullptr && moving_platform(*rm) && l.stop >= 0)
    if (const NavMover* nm = mover_of(s.movers, l.mover); nm != nullptr) {
      spot = B - rm->stops[static_cast<size_t>(l.stop)] + platform_at(*rm, *nm);
      platform = true;
      // One that rises up a shaft is ridden at its middle (boss1's pillar up to the boss,
      // ridden near its edge from the top node's place there, jammed 40 units up under the
      // shaft's rim and stood there for good). A small car too (mine4's: 6 units of him on it).
      Vec3f lo, hi;
      small_car = !elevator(*rm) && nm->absmax.x - nm->absmin.x <= kSmallCar &&
                  nm->absmax.y - nm->absmin.y <= kSmallCar;
      if (small_car || rises(*rm, s.origin, lo, hi))
        spot = {(nm->absmin.x + nm->absmax.x) * 0.5f, (nm->absmin.y + nm->absmax.y) * 0.5f, spot.z};
      // An ELEVATOR standing still at a floor short of the one ridden to: walked into the
      // button beside its top there that sends it that way (it moves only for its rider's
      // press, a floor at a time).
      if (elevator(*rm) && silent(p, l.mover)) {
        const Vec3f at = platform_at(*rm, *nm);
        const float want = rm->stops[static_cast<size_t>(l.stop)].z;
        const bool up = want > at.z + kAtFloor, down = want < at.z - kAtFloor;
        for (const NavMover::Call& c : rm->calls) {
          const Vec3f d = at - rm->stops[static_cast<size_t>(c.stop)];
          if (c.beside || dot(d, d) > kAtFloor * kAtFloor || !(c.up ? up : down)) continue;
          spot = {(c.lo.x + c.hi.x) * 0.5f, (c.lo.y + c.hi.y) * 0.5f, spot.z};
          press = true;
        }
      }
    }
  // A plat still at its rest starts up only for a rider in the field over its middle (its
  // edges are left out of it): with `under_plat`, onto its middle first (bunk1's small
  // plat t69, whose top node stood 36 units off its middle, never rose under him).
  if (!platform && p.set.under_plat)
    if (const NavMover* rm = mover_of(g.movers, l.mover); rm != nullptr && ridden(*rm))
      if (const NavMover* nm = mover_of(s.movers, l.mover);
          nm != nullptr && nm->absmin.z - rm->absmin.z <= kPlatAtRest &&
          nm->absmin.z - rm->absmin.z >= -kPlatAtRest)
        spot = {(nm->absmin.x + nm->absmax.x) * 0.5f, (nm->absmin.y + nm->absmax.y) * 0.5f, B.z};
  const float still =
      small_car ? kSmallStill : ride_middle(p, s, l.mover, !platform && !press, B, spot);
  const bool over = !platform && !press && over_plat_edge(p, s, l.mover, spot);
  const float d = across(s.origin, spot);
  // Come onto a moving platform fast (off a hop): keys let go until friction has the run
  // down, as its top is no wider than a few steps (dm2's: 94 units; at 375 he ran off it).
  if (platform && s.onground && across({}, s.velocity) > kPlatformBrake) {
    w.forward = 0;
    w.side = 0;
    why = "on a moving platform too fast: braking";
  } else if (press) {
    w.yaw = unwrap(yaw_at(s.origin, spot), p.yaw);
    w.forward = facing(w.yaw, p.yaw);
    why = "on an elevator, pressing its button";
  } else if (s.onground && (d > still || over) && coasts_to(s, spot, d)) {
    w.forward = 0;
    w.side = 0;
    why = "carried up, his run takes him to the middle";
  } else if (d > still || over) {
    w.yaw = unwrap(yaw_at(s.origin, spot), p.yaw);
    w.forward = facing(w.yaw, p.yaw) * std::clamp(d / p.set.look, kBrake, 1.f);
    why = "carried up, stepping to the middle";
  }
  // A plat in the water (`floor_swim`): a swimmer over its top swims down onto it, as a plat
  // goes up only for a player standing on it.
  const NavMover* now = mover_of(s.movers, l.mover);
  if (p.set.floor_swim && now != nullptr && s.waterlevel >= 2 && !s.onground &&
      s.origin.z > now->absmax.z - kPlayerMins.z + kStandUp) {
    w.yaw = unwrap(yaw_at(s.origin, B), p.yaw);
    w.pitch = kSwimPitch;
    w.forward = 1;
    why = "swimming down onto the plat";
  }
  return why;
}

}  // namespace ge::shooterbots::pilot_parts
