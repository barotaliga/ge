// A train across his way let by: rules and declarations in train_by.hpp.
//
// ge:summary The train that stands or comes in his way, the place beside its track, and the moment
// ge:keywords train_by track sweep stops shoved func_train step-aside
// ge:skill shooterbots bots
// ge:test tests/shooterbots_train_by_test.cpp
#include "bot/brain/train_by.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "bot/brain/pilot_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kFace = 14;        // its face is this near his box: it stops or shoves him, units
constexpr double kShoved_s = 1.5;  // for this long before he thinks of standing aside
constexpr double kLapse_s = 0.5;   // away from it this long, that is forgotten
constexpr size_t kOn = 5;          // the nodes of his way on that it may stand on
constexpr float kAside = 260;    // a place beside its track is looked for this far round him, units
constexpr float kLevel = 40;     // as high or low as this from him, units
constexpr float kClear = 4;      // and this far off its track, units
constexpr float kGone = 40;      // it has left the place he is bound for by this much, units
constexpr float kThere = 12;     // he stands at his place, units
constexpr double kWaits_s = 14;  // he waits for it this long at the most,
constexpr double kAgain_s = 6;   // and then has this long to go in behind it
constexpr float kUnderfoot = 18;
constexpr double kDeg = 180.0 / ge::core::kPi;

struct Box {
  sh::Vec3f lo, hi;
};

// Whether his box at `at` meets `b` grown by `room` across.
bool meets(const Box& b, sh::Vec3f at, float room) {
  return at.x + sh::kPlayerMaxs.x + room > b.lo.x && at.x + sh::kPlayerMins.x - room < b.hi.x &&
         at.y + sh::kPlayerMaxs.y + room > b.lo.y && at.y + sh::kPlayerMins.y - room < b.hi.y &&
         at.z + sh::kPlayerMaxs.z > b.lo.z && at.z + sh::kPlayerMins.z + kUnderfoot < b.hi.z;
}

// Whether the train's box, anywhere on its round, meets his at `at`.
bool on_track(const NavMover& m, const sh::Edict& e, sh::Vec3f at, float room) {
  for (size_t k = 0; k < m.stops.size(); k++) {
    const sh::Vec3f a = m.stops[k] - e.origin, b = m.stops[(k + 1) % m.stops.size()] - e.origin;
    // A leg along an axis is its box from end to end; one across is walked.
    const sh::Vec3f leg = b - a;
    const float across = std::min(std::fabs(leg.x), std::fabs(leg.y));
    const int parts = 1 + static_cast<int>(across / 16);
    for (int i = 0; i < parts; i++) {
      const sh::Vec3f p = a + leg * (static_cast<float>(i) / static_cast<float>(parts));
      const sh::Vec3f q = a + leg * (static_cast<float>(i + 1) / static_cast<float>(parts));
      const Box swept{{e.absmin.x + std::min(p.x, q.x), e.absmin.y + std::min(p.y, q.y),
                       e.absmin.z + std::min(p.z, q.z)},
                      {e.absmax.x + std::max(p.x, q.x), e.absmax.y + std::max(p.y, q.y),
                       e.absmax.z + std::max(p.z, q.z)}};
      if (meets(swept, at, room)) return true;
    }
  }
  return false;
}

float across(sh::Vec3f a, sh::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y;
  return std::sqrt(dx * dx + dy * dy);
}

// One that goes up and down in its place (cool1's pumps) never makes room by going on.
bool goes_across(const NavMover& m) {
  constexpr float kTravel = 64;
  return std::any_of(m.stops.begin(), m.stops.end(),
                     [&](sh::Vec3f p) { return across(p, m.stops.front()) >= kTravel; });
}

void keys_to(sh::Vec3f at, sh::Vec3f to, sh::MoveCmd& cmd) {
  cmd.forward = cmd.side = 0;
  if (across(at, to) < kThere) return;
  const double way =
      ge::core::libm::atan2(static_cast<double>(to.y - at.y), static_cast<double>(to.x - at.x)) -
      static_cast<double>(cmd.angles.y) / kDeg;
  cmd.forward = sh::quantize_axis(static_cast<float>(ge::core::libm::cos(way)) * 400);
  cmd.side = sh::quantize_axis(static_cast<float>(-ge::core::libm::sin(way)) * 400);
}

// Whether he stands on the train `ent`: by its number, or, where the game doesn't tell a client
// what he stands on (Quake II), by his feet at its top.
bool stood_on(const sh::Edict& e, int ent, const sh::Edict& self) {
  constexpr float kFeet = 12;  // it goes on this far between two updates, units
  if (ent == self.groundentity) return true;
  const float up = self.origin.z + sh::kPlayerMins.z - e.absmax.z;
  return (self.flags & sh::kFlagOnGround) != 0 && up > -kFeet && up < kFeet &&
         self.origin.x + sh::kPlayerMaxs.x > e.absmin.x &&
         self.origin.x + sh::kPlayerMins.x < e.absmax.x &&
         self.origin.y + sh::kPlayerMaxs.y > e.absmin.y &&
         self.origin.y + sh::kPlayerMins.y < e.absmax.y;
}

// A place he can go straight to that no part of its round comes over, the least of a way round to
// `bound`.
bool place_aside(const NavGraph& g, const sh::Server& sv, const NavMover& m, const sh::Edict& e,
                 sh::Vec3f at, sh::Vec3f bound, int me, sh::Vec3f& spot) {
  float best = 2 * kAside;
  for (const NavNode& n : g.nodes) {
    const float off = across(n.origin, at), far = off + across(n.origin, bound);
    if (off > kAside || far >= best || std::fabs(n.origin.z - at.z) > kLevel ||
        on_track(m, e, n.origin, kClear))
      continue;
    const sh::Vec3f to{n.origin.x, n.origin.y, at.z};
    if (sh::trace_move(sv, at, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNoMonsters, me)
            .fraction < 1)
      continue;
    best = far;
    spot = n.origin;
  }
  return best < 2 * kAside;
}

// One that never waits stands still with him on it: he holds it up, his head under an edge. To the
// nearest place on it with more room over it than here; true when the keys are taken.
bool car_jammed(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  constexpr double kStill_s = 0.7;  // it moves on every tick of the server's, 0.1 s
  constexpr float kGrid = 16, kRoomUp = 128;
  TrainBy& b = f.train;
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  const sh::MoveWorld* world = f.bot.pilot.world;
  for (const NavMover& m : f.bot.pilot.pilot.g->movers) {
    if (!moving_platform(m) || m.ent <= 0 || m.ent >= s.sv.num_edicts ||
        !pilot_parts::never_waits(m))
      continue;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(m.ent)];
    if (e.free || !stood_on(e, m.ent, self)) continue;
    const sh::Vec3f moved = e.absmin - b.jam_at;
    if (b.jam != m.ent || sh::dot(moved, moved) > 1) {
      b.jam = m.ent;
      b.jam_at = e.absmin;
      b.jam_since = t;
    }
    if (t - b.jam_since < kStill_s || world == nullptr) return false;
    const sh::Vec3f at = self.origin;
    const auto room = [&](sh::Vec3f o) {
      const sh::HullTrace up = sh::player_trace(*world, o, {o.x, o.y, o.z + kRoomUp});
      return up.startsolid ? 0.f : up.fraction * kRoomUp;
    };
    const float here = room(at);
    sh::Vec3f to = at;
    float best = 1e9f;
    for (int i = 0; e.absmin.x + kGrid * static_cast<float>(i) < e.absmax.x; i++)
      for (int k = 0; e.absmin.y + kGrid * static_cast<float>(k) < e.absmax.y; k++) {
        const sh::Vec3f o{e.absmin.x + kGrid * static_cast<float>(i),
                          e.absmin.y + kGrid * static_cast<float>(k), at.z};
        const float d = across(o, at);
        if (d < best && room(o) > here + kGrid) {
          best = d;
          to = o;
        }
      }
    if (best >= 1e9f) return false;
    keys_to(at, to, cmd);
    return true;
  }
  b.jam = 0;
  return false;
}

}  // namespace

bool train_by(Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  const Pilot& p = f.bot.pilot.pilot;
  if (!f.ledge_guard || p.g == nullptr) return false;
  if (car_jammed(f, s, me, t, cmd)) return true;
  TrainBy& b = f.train;
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  const sh::Vec3f at = self.origin;
  if (b.ent > 0) {
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(b.ent)];
    // It has left the place he is bound for, and is still on its way from it.
    const sh::Vec3f from = b.bound - (e.absmin + e.absmax) * 0.5f;
    const bool leaves = from.x * e.velocity.x + from.y * e.velocity.y < 0;
    // (Nor is one he stands on let by: he is on his way with it. Fact2's lift: he held still on it
    // as it carried him past the floor, up into the top of its shaft.)
    if (e.free || t > b.until || stood_on(e, b.ent, self) ||
        (leaves && !meets({e.absmin, e.absmax}, b.bound, kGone))) {
      b.ent = 0;
      b.again = t + kAgain_s;
      b.shoved = 0;
      return false;
    }
    keys_to(at, b.spot, cmd);
    return true;
  }
  if (t < b.again || p.route.empty()) return false;
  for (const NavMover& m : p.g->movers) {
    if (!moving_platform(m) || m.ent <= 0 || m.ent >= s.sv.num_edicts || !goes_across(m)) continue;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(m.ent)];
    const Box box{e.absmin, e.absmax};
    if (e.free || !meets(box, at, kFace) || stood_on(e, m.ent, self)) continue;
    // On his way on: the first of its nodes that it stands on or comes over.
    const sh::Vec3f* bound = nullptr;
    for (size_t k = p.k; k < p.route.size() && k < p.k + kOn && bound == nullptr; k++) {
      const sh::Vec3f& n = p.g->nodes[static_cast<size_t>(p.route[k])].origin;
      if (across(n, at) > kThere && meets(box, n, 0)) bound = &n;
      // Up onto it, or off it: his ride.
      if (k + 1 < p.route.size()) {
        const NavLink* l = pilot_parts::link_of(*p.g, p.route[k], p.route[k + 1]);
        if (l != nullptr && l->mover == m.ent) return false;
      }
    }
    if (bound == nullptr) continue;
    if (t - b.seen > kLapse_s) b.shoved = 0;
    b.shoved += std::min(t - b.seen, 0.1);
    b.seen = t;
    if (b.shoved < kShoved_s) return false;
    b.shoved = 0;
    if (!place_aside(*p.g, s.sv, m, e, at, *bound, me, b.spot)) {
      b.again = t + 1;
      return false;
    }
    b.bound = *bound;
    b.ent = m.ent;
    b.until = t + kWaits_s;
    keys_to(at, b.spot, cmd);
    return true;
  }
  return false;
}

}  // namespace ge::shooterbots
