// ONTO A PLATFORM THAT COMES AND GOES, and from one onto another (map_nav_transfers.cpp's jumps):
// waited for on the floor, or ridden on till the two are
// in step, as a person watches the far one come while he keeps his feet on the near one. He leaps
// when, by the way each has just been going, his own stands at its stop as he leaves it and the
// other at its own as he lands.
//
// ge:summary The pilot's jumps onto platforms that come and go, held until they will be in step
// ge:keywords pilot transfer passing_in_step moving-platform train two-platforms timing jump
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_movers_test.cpp
#include <algorithm>
#include <optional>

#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_parts.hpp"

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

}  // namespace ge::shooterbots::pilot_parts
