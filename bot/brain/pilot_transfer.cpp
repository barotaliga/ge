// ONTO A PLATFORM THAT COMES AND GOES, and from one onto another (map_nav_transfers.cpp's jumps):
// waited for on the floor, or ridden on till the two are in step, as a person watches the far one
// come while he keeps his feet on the near one. He leaps when, by the way each has just been going,
// his own stands at its stop as he leaves it and the other at its own as he lands.
//
// ge:summary The pilot's jumps onto platforms that come and go, held until they will be in step
// ge:keywords pilot transfer passing_in_step moving-platform train two-platforms timing jump
// ge:keywords await_transfer transfer_hop hop-across step-off-while-carried
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_movers_test.cpp
#include <algorithm>
#include <cmath>
#include <optional>

#include "bot/brain/pilot_gaps.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "bot/brain/pilot_step_parts.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

// How far platform `ent` will stand from its stop `k` in `in_s` seconds, by where it is and how it
// has been going: it runs on, to the stop if it is on its way there, waits there and leaves.
float off_stop_in(const Pilot& p, const PilotSense& s, int32_t ent, size_t k, float in_s) {
  constexpr float kFar = 1e9f;
  constexpr double kStill_s = 0.15;  // not moved for this long it stands
  constexpr float kAt = 2;           // this near its stop it is at it, units
  const NavMover* rest = mover_of(p.g->movers, ent);
  const NavMover* now = mover_of(s.movers, ent);
  if (rest == nullptr || now == nullptr || k >= rest->stops.size()) return kFar;
  const Pilot::MoverSeen* seen = nullptr;
  for (const Pilot::MoverSeen& v : p.movers_seen)
    if (v.ent == ent) seen = &v;
  if (seen == nullptr) return kFar;
  const Vec3f d = rest->stops[k] - platform_at(*rest, *now);
  const float off = length(d);
  const float speed = std::max(rest->speed, 1.f);
  const float wait = k < rest->stop_wait_s.size() ? std::max(rest->stop_wait_s[k], 0.f) : 0.f;
  const double stood = p.clock_s - seen->at_s;
  const bool still = stood > kStill_s;
  if (off <= kAt)  // at it: till its wait is over
    return std::max(0.f, in_s - (wait - (still ? static_cast<float>(stood) : 0.f))) * speed;
  if (still) return off;
  if (dot(seen->vel, d) <= 0) return off + in_s * speed;  // on its way from it
  const float there = off / speed;                        // when it gets there
  return in_s <= there ? off - in_s * speed : std::max(0.f, in_s - there - wait) * speed;
}

// Whether `m` runs round on its own across the floor: a ferry, a block in the water, no lift.
bool crosses(const NavMover* m) {
  if (m == nullptr || !moving_platform(*m) || elevator(*m)) return false;
  return std::any_of(m->stops.begin(), m->stops.end(),
                     [&](const Vec3f& at) { return across(at, m->stops[0]) > 1; });
}

// Whether he stands on the floor that node `n` is on, carried on platform `now` (a car's floor lies
// under its box's top by the chain it hangs on): over the box, at the node's height as it is now.
bool stands_with(const PilotSense& s, const NavNode& n, const NavMover& rest, const NavMover& now) {
  constexpr float kHalf = 16;  // his box about him
  constexpr float kUp = 10;    // his height off the node's: the client's lag, a slope
  if (n.stop < 0 || static_cast<size_t>(n.stop) >= rest.stops.size()) return false;
  const float z = n.origin.z + platform_at(rest, now).z - rest.stops[static_cast<size_t>(n.stop)].z;
  return std::abs(s.origin.z - z) < kUp && s.origin.x > now.absmin.x - kHalf &&
         s.origin.x < now.absmax.x + kHalf && s.origin.y > now.absmin.y - kHalf &&
         s.origin.y < now.absmax.y + kHalf;
}

// Where platform `m` stands at its stop `k`: its box there.
struct BoxAt {
  Vec3f lo, hi;
};
BoxAt box_at_stop(const NavMover& m, int32_t k) {
  const Vec3f shift = m.stops[static_cast<size_t>(k)] - m.rest;
  return {m.absmin + shift, m.absmax + shift};
}

// Whether the leap from one platform to another (`transfer`'s link) is over a gap a few steps'
// speed clears with their two sides together: hopped from beside the gap, no run at it.
bool hop_wide(const NavGraph& g, const NavLink& l, int32_t a) {
  constexpr float kHop = 64;  // from side to side, units
  const NavNode& from = g.nodes[static_cast<size_t>(a)];
  const NavMover *near = mover_of(g.movers, from.mover), *far = mover_of(g.movers, l.mover);
  if (near == nullptr || far == nullptr || static_cast<size_t>(from.stop) >= near->stops.size() ||
      static_cast<size_t>(l.stop) >= far->stops.size())
    return false;
  const BoxAt n = box_at_stop(*near, from.stop), f = box_at_stop(*far, l.stop);
  const float x = std::max({f.lo.x - n.hi.x, n.lo.x - f.hi.x, 0.f});
  const float y = std::max({f.lo.y - n.hi.y, n.lo.y - f.hi.y, 0.f});
  return x * x + y * y <= kHop * kHop;
}

}  // namespace

bool transfer(const NavGraph& g, const NavLink& l, int32_t a) {
  if (l.kind != NavKind::jump || l.mover < 0 || l.stop < 0) return false;
  const NavNode& from = g.nodes[static_cast<size_t>(a)];
  if (from.mover < 0 || from.mover == l.mover || from.stop < 0) return false;
  const NavMover *near = mover_of(g.movers, from.mover), *far = mover_of(g.movers, l.mover);
  return near != nullptr && far != nullptr && moving_platform(*near) && moving_platform(*far);
}

std::optional<bool> passing_in_step(const Pilot& p, const PilotSense& s, const NavLink& l,
                                    int32_t a, int32_t b) {
  constexpr float kRun = 300;        // the run to the lip and the flight, units a second
  constexpr float kStart_s = 0.15f;  // his hands, and getting up to speed
  constexpr float kNearOff = 20;     // his own platform this near its stop as he leaps, units
  constexpr float kFarOff = 32;      // the other this near its own as he lands
  constexpr float kRunning = 150;    // on his run already, units/s: not called off for a little
  constexpr float kMore = 20;        // more of either, units
  if (l.kind != NavKind::jump || l.mover < 0 || l.stop < 0) return std::nullopt;
  const NavNode& from = p.g->nodes[static_cast<size_t>(a)];
  const bool both = transfer(*p.g, l, a);
  if (from.mover == l.mover || (!both && !crosses(mover_of(p.g->movers, l.mover))))
    return std::nullopt;
  // Over a narrow gap he hops from beside it (transfer_hop), with no line to run at it on.
  if (const NavMover* near = both ? mover_of(s.movers, from.mover) : nullptr;
      near != nullptr && s.onground && hop_wide(*p.g, l, a) &&
      stands_with(s, from, *mover_of(p.g->movers, from.mover), *near))
    return false;
  const Vec3f to = p.g->nodes[static_cast<size_t>(b)].origin;
  const float speed = across({}, s.velocity);
  const float leap =
      across(s.origin, from.origin) / kRun + kStart_s * std::max(0.f, 1 - speed / kRun);
  const float more = p.mode == PilotMode::jump && speed > kRunning ? kMore : 0;
  const float land = leap + across(from.origin, to) / kRun;
  if (both && off_stop_in(p, s, from.mover, static_cast<size_t>(from.stop), leap) > kNearOff + more)
    return false;
  return off_stop_in(p, s, l.mover, static_cast<size_t>(l.stop), land) <= kFarOff + more;
}

std::optional<bool> stepping_in_step(const Pilot& p, const PilotSense& s, const NavLink& l,
                                     int32_t a, int32_t b) {
  constexpr float kRun = 300;       // the run to it, units a second
  constexpr float kStart_s = 0.2f;  // his hands, and getting up to speed
  constexpr float kFar = 72;       // a place on it further off takes more than a step or two, units
  constexpr float kNearOff = 28;   // it is this near its stop as he comes down on it, units
  constexpr float kRunning = 150;  // on his run already, units/s: not called off for a little
  constexpr float kMore = 16;      // more of it, units
  if (l.kind != NavKind::walk || l.mover < 0 || l.stop < 0) return std::nullopt;
  const NavNode &from = p.g->nodes[static_cast<size_t>(a)],
                &to = p.g->nodes[static_cast<size_t>(b)];
  const NavMover* rest = mover_of(p.g->movers, l.mover);
  if (from.mover == l.mover || to.mover != l.mover || !crosses(rest) || !never_waits(*rest) ||
      across(from.origin, to.origin) < kFar || across(s.origin, to.origin) < kFar)
    return std::nullopt;
  const float speed = across({}, s.velocity);
  const float more = p.mode == PilotMode::walk && speed > kRunning ? kMore : 0;
  const float land =
      across(s.origin, to.origin) / kRun + kStart_s * std::max(0.f, 1 - speed / kRun);
  return off_stop_in(p, s, l.mover, static_cast<size_t>(l.stop), land) <= kNearOff + more;
}

void await_transfer(Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b, int msec,
                    Want& w) {
  constexpr float kIn = 8;       // his run starts this far in from his platform's edge, units
  constexpr float kOnLine = 10;  // this near the leap's line he is on it, units
  constexpr float kThere = 12;   // and this near his run's start he stays where he is
  constexpr float kStep = 60;    // a step at a time: quicker than this the keys are let go, units/s
  const NavNode& from = p.g->nodes[static_cast<size_t>(a)];
  const NavMover* rest = mover_of(p.g->movers, from.mover);
  const NavMover* now = mover_of(s.movers, from.mover);
  if (rest == nullptr || now == nullptr || !s.onground || s.waterlevel > 0 ||
      !stands_with(s, from, *rest, *now))
    return;
  // The leap's start as it is carried along now, and the run's behind it.
  const Vec3f S =
      from.origin + platform_at(*rest, *now) - rest->stops[static_cast<size_t>(from.stop)];
  const Vec3f to = p.g->nodes[static_cast<size_t>(b)].origin - from.origin;
  const float len = std::max(across({}, to), 1.f);
  const Vec3f dir{to.x / len, to.y / len, 0};
  Vec3f P = l.speed <= kHopRun ? S : S - dir * p.g->set.run_up;
  const bool hop = hop_wide(*p.g, l, a);
  if (hop) {                     // beside the gap, in the middle of that side
    constexpr float kSide = 24;  // his place this far in from it, units
    const NavMover& far = *mover_of(p.g->movers, l.mover);
    const BoxAt f = box_at_stop(far, l.stop), n = box_at_stop(*rest, from.stop);
    P = (now->absmin + now->absmax) * 0.5f;
    if (f.lo.x >= n.hi.x) P.x = now->absmax.x - kSide;
    if (f.hi.x <= n.lo.x) P.x = now->absmin.x + kSide;
    if (f.lo.y >= n.hi.y) P.y = now->absmax.y - kSide;
    if (f.hi.y <= n.lo.y) P.y = now->absmin.y + kSide;
  }
  P.x = std::clamp(P.x, now->absmin.x + kIn, std::max(now->absmin.x + kIn, now->absmax.x - kIn));
  P.y = std::clamp(P.y, now->absmin.y + kIn, std::max(now->absmin.y + kIn, now->absmax.y - kIn));
  const float down = yaw_at({}, dir);
  w.yaw = unwrap(down, p.yaw);
  const float lat = hop ? 0 : (s.origin.x - S.x) * dir.y - (s.origin.y - S.y) * dir.x;
  p.carried_wait_s = p.clock_s;
  const float d = across(s.origin, P);
  if ((d > kThere || lat > kOnLine || lat < -kOnLine) && across({}, s.velocity) < kStep &&
      !coasts_to(s, P, d))
    step_back(p, s, P, down, msec, false, w);
}

bool transfer_hop(Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b, int msec,
                  Want& w) {
  // The far one is at its stop as he comes down on it, by the way it has been going: asked to stand
  // there from his jump on, one that stops for a second (hangar2's loaders) hardly ever does so
  // while the one he is on is near.
  constexpr float kPress_s = 0.1f;   // the jump key's way to the leg
  constexpr float kFlight_s = 0.6f;  // from there till he is down
  constexpr float kSteps_s = 0.25f;  // the steps to a run before it
  constexpr float kFarOff = 16;      // at it: this near it, units
  constexpr float kReach = 140;      // to a place on its top at most this far off, units
  constexpr float kIn = 24;          // that place this far in from its edge
  constexpr float kFace = 20;        // the view this near it before he steps off, degrees
  constexpr float kSpeed = 200;      // a few steps' speed
  constexpr float kSteps = 16;       // and the way they take
  constexpr double kKey_s = 0.3;     // the jump key's way to the leg: on the ground still
  if (s.onground && p.clock_s - p.hop_across_s > kKey_s) p.hop_across = false;
  if (s.world == nullptr || !transfer(*p.g, l, a)) return false;
  const NavMover* far = mover_of(s.movers, l.mover);
  const NavNode &from = p.g->nodes[static_cast<size_t>(a)],
                &end = p.g->nodes[static_cast<size_t>(b)];
  const NavMover* near = mover_of(s.movers, from.mover);
  const NavMover* near_rest = mover_of(p.g->movers, from.mover);
  const NavMover* far_rest = mover_of(p.g->movers, l.mover);
  if (far == nullptr || near == nullptr || near_rest == nullptr || far_rest == nullptr)
    return false;
  // Landed on it, wherever on its top: over, and never another leap from there over its far side.
  // (Walked to the link's end instead, that place was left behind as it bore him on: he walked off
  // hangar2's loader after it.)
  if (s.onground && stands_with(s, end, *far_rest, *far)) {
    p.hop_across = false;
    advance(p, s);
    return true;
  }
  // Its top as it stands at that stop, and the nearest place on it. (One too narrow: its middle.)
  const Vec3f stop = far_rest->stops[static_cast<size_t>(l.stop)];
  const auto [lo, hi] = box_at_stop(*far_rest, l.stop);
  const auto in = [](float v, float from_v, float to_v) {
    return to_v - from_v <= 2 * kIn ? (from_v + to_v) * 0.5f
                                    : std::clamp(v, from_v + kIn, to_v - kIn);
  };
  const Vec3f T{in(s.origin.x, lo.x, hi.x), in(s.origin.y, lo.y, hi.y), end.origin.z};
  const float yaw = yaw_at(s.origin, T);
  if (p.hop_across) {
    w.yaw = unwrap(yaw, p.yaw);
    w.forward = 1;
    return true;
  }
  if (!s.onground || across(s.origin, T) > kReach || !stands_with(s, from, *near_rest, *near))
    return false;
  const auto stands = [&](float from_s) {
    return off_stop_in(p, s, l.mover, static_cast<size_t>(l.stop), from_s + kFlight_s) <= kFarOff;
  };
  const bool ready = stands(kPress_s);
  if (!ready && !stands(kPress_s + kSteps_s)) return false;
  // Flown in the world with both of them stood up in it where they are now.
  if (s.world->count + 2 > ge::shooter::kMaxSolids) return false;
  ge::shooter::MoveWorld there = *s.world;
  there.solids[there.count++] = mover_solid(*near_rest, platform_at(*near_rest, *near));
  there.solids[there.count++] = mover_solid(*far_rest, stop);
  MoveSettings move = p.g->move;
  move.maxspeed = s.maxspeed;
  const Vec3f way{T.x - s.origin.x, T.y - s.origin.y, 0};
  const float len = std::max(across(s.origin, T), 1.f);
  const Vec3f dir{way.x / len, way.y / len, 0};
  const bool now = ready && gap_lands(there, move, s.origin, s.velocity, T, msec, p.set.gap_past);
  if (!now &&
      !gap_lands(there, move, s.origin + dir * kSteps, dir * kSpeed, T, msec, p.set.gap_past))
    return false;
  w.yaw = unwrap(yaw, p.yaw);
  const float off = wrap(p.yaw - yaw);
  const bool faces = off < kFace && off > -kFace;
  w.forward = faces ? 1.f : 0.f;
  if (now && faces) {
    p.mode = PilotMode::jump;
    p.hop_across = true;
    p.hop_across_s = p.clock_s;
    w.jump = true;
  }
  return true;
}

}  // namespace ge::shooterbots::pilot_parts
