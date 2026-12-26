// ge:summary Watching the ways in: the spots seen from where a bot stands, and the one watched now
// ge:keywords watch watch_spots watch_choose doorway first-seen line-of-sight ways-in
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_fight_test.cpp
#include "bot/brain/watch.hpp"

#include <cmath>

#include "bot/brain/map_plan.hpp"
#include "bot/brain/openings.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

// Two spots this near in bearing from the eye are one, degrees.
constexpr double kSameSpot_deg = 20;
// A spot is watched this long before the next, s (drawn between).
constexpr double kWatchMin_s = 1.5, kWatchMax_s = 4;
// A spot this near the eye is no doorway (it stands in it), units.
constexpr float kTooNear = 96;
// Where a head shows over a node, units above its origin.
constexpr float kHead = 22;
// A sound this lately turns a standing player's view to it, s.
constexpr double kHeardTurn_s = 3;
// The spots watched are worked out again at most this often, s.
constexpr double kWatchAgain_s = 0.5;
// `noback` (M18r.md 0w): moving, no spot watched more than this far off the way walked, degrees (a
// person walks forward-facing; the back key only for a chaser he fires at).
constexpr double kWatchBack_deg = 100;
// `levelview`: a spot watched is looked at within this pitch of level (its tangent), the view
// tending straight ahead.
constexpr double kLevelTan = 0.2679;  // 15 degrees

sh::Vec3f at_of(const ge::ai::Memory& m) {
  return {static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(m.z)};
}

double bearing(sh::Vec3f from, sh::Vec3f to) {
  return ge::core::libm::atan2(static_cast<double>(to.y - from.y),
                               static_cast<double>(to.x - from.x)) *
         (180.0 / ge::core::kPi);
}

double apart(double a, double b) {
  double d = std::fmod(a - b, 360.0);
  if (d > 180) d -= 360;
  if (d < -180) d += 360;
  return std::fabs(d);
}

bool sees(const ge::shooterbots::BotView& s, int me, sh::Vec3f eye, sh::Vec3f p) {
  return sh::trace_move(s.sv, eye, {}, {}, p, sh::kTraceNoMonsters, me).fraction >= 1;
}

}  // namespace

void watch_spots(Fighter& f, const ge::shooterbots::BotView& s, int me, int32_t node,
                 sh::Vec3f eye) {
  f.watch.clear();
  f.watch_node = node;
  f.watch_pick = -1;
  if (!f.plan || node < 0) return;
  const int32_t a = plan_area_of(*f.plan, node);
  if (a < 0) return;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  for (const int32_t entry : f.plan->areas[static_cast<size_t>(a)].entries) {
    const sb::NavRoute r = sb::nav_route(g, entry, node, f.watch_search);
    if (r.nodes.size() < 2) continue;
    // From him back along the way in: the last node still in sight.
    int32_t spot = -1;
    for (size_t k = r.nodes.size() - 1; k-- > 0;) {
      const sh::Vec3f o = g.nodes[static_cast<size_t>(r.nodes[k])].origin;
      if (!sees(s, me, eye, {o.x, o.y, o.z + kHead})) break;
      spot = r.nodes[k];
    }
    if (spot < 0) continue;
    const sh::Vec3f o = g.nodes[static_cast<size_t>(spot)].origin;
    const sh::Vec3f at{o.x, o.y, o.z + kHead};
    const float dx = at.x - eye.x, dy = at.y - eye.y;
    if (dx * dx + dy * dy < kTooNear * kTooNear) continue;
    bool same = false;
    for (const sh::Vec3f& w : f.watch)
      same = same || apart(bearing(eye, w), bearing(eye, at)) < kSameSpot_deg;
    if (!same) f.watch.push_back(at);
  }
}

int32_t watch_choose(Fighter& f, sh::Vec3f eye, double t, const sh::Vec3f* heard) {
  if (f.watch.empty()) return f.watch_pick = -1;
  const auto n = static_cast<int32_t>(f.watch.size());
  if (heard) {
    // The spot nearest the sound's bearing, held a while as any.
    int32_t best = 0;
    for (int32_t k = 1; k < n; k++)
      if (apart(bearing(eye, f.watch[static_cast<size_t>(k)]), bearing(eye, *heard)) <
          apart(bearing(eye, f.watch[static_cast<size_t>(best)]), bearing(eye, *heard)))
        best = k;
    if (best != f.watch_pick) {
      f.watch_pick = best;
      f.watch_until = t + kWatchMax_s;
    }
    return f.watch_pick;
  }
  if (f.watch_pick < 0 || f.watch_pick >= n || t >= f.watch_until) {
    int32_t next = ge::core::int_in(f.rng, 0, n - 1);
    if (n > 1 && next == f.watch_pick) next = (next + 1) % n;
    f.watch_pick = next;
    f.watch_until = t + ge::core::range(f.rng, kWatchMin_s, kWatchMax_s);
  }
  return f.watch_pick;
}

void watch_look(Fighter& f, const ge::shooterbots::BotView& s, int me, bool dead, double t,
                ge::ai::Why* why) {
  namespace ai = ge::ai;
  const sb::PilotMode pm = f.bot.pilot.pilot.mode;
  const bool standing = pm == sb::PilotMode::arrived || pm == sb::PilotMode::idle;
  // A holder walking about its own area watches the ways in as it goes.
  // (`circleaim`: not while it curves into a hop: the circle's view is the hand's.)
  const bool holding = f.role == Role::hold &&
                       (pm == sb::PilotMode::walk || pm == sb::PilotMode::hop) && f.plan &&
                       f.mind.claim >= 0 && !(f.bot.circleaim && f.bot.pilot.pilot.circling_now);
  f.bot.look = false;
  f.bot.look_by = nullptr;
  // Running with no one about, in a match: into the opening his way comes to next (openings.hpp).
  // A campaign's player has the ledges and traps of his way to look at.
  const bool running = pm == sb::PilotMode::walk || pm == sb::PilotMode::hop;
  if (!dead && running && !f.items_once && f.mode == FightMode::roam && !f.unlocking &&
      f.escort.leader < 0 && s.world.entities[static_cast<size_t>(me)].waterlevel < 2) {
    const sh::Vec3f at = s.world.entities[static_cast<size_t>(me)].origin;
    const sh::Vec3f eye{at.x, at.y, at.z + f.bot.senses.set.view_height};
    sh::Vec3f spot;
    if (opening_look(f, s, me, at, eye, t, spot)) {
      f.bot.look = true;
      f.bot.look_at = spot;
      f.bot.look_by = "opening";
      f.stats.watching++;
      if (why) {
        why->decide("watch");
        why->choose("opening", "the opening his way comes to next");
      }
      return;
    }
  }
  if (!dead && (standing || holding) && f.mode == FightMode::roam && !f.unlocking &&
      f.escort.leader < 0 && s.world.entities[static_cast<size_t>(me)].waterlevel < 2) {
    const sh::Vec3f at = s.world.entities[static_cast<size_t>(me)].origin;
    const sh::Vec3f eye{at.x, at.y, at.z + f.bot.senses.set.view_height};
    const int32_t node = pm == sb::PilotMode::arrived && f.goal_node >= 0
                             ? f.goal_node
                             : sb::nav_nearest(*f.bot.pilot.pilot.g, at);
    const int32_t area = holding ? plan_area_of(*f.plan, node) : -1;
    const bool in_claim =
        area >= 0 && plan_area_of(*f.plan, f.items[static_cast<size_t>(f.mind.claim)].node) == area;
    if (standing || in_claim) {
      if (node != f.watch_node && t - f.watch_at >= kWatchAgain_s) {
        watch_spots(f, s, me, node, eye);
        f.watch_at = t;
      }
      const sh::Vec3f* heard = nullptr;
      sh::Vec3f sound;
      for (const sb::Contact& k : f.bot.senses.contacts)
        if (ai::known(k.heard) && ai::age(k.heard, t) < kHeardTurn_s) {
          sound = at_of(k.heard);
          heard = &sound;
        }
      const int32_t pick = watch_choose(f, eye, t, heard);
      sh::Vec3f spot = pick >= 0 ? f.watch[static_cast<size_t>(pick)] : sh::Vec3f{};
      bool behind = false;
      if (pick >= 0 && holding && f.features[sb::Feature::noback]) {
        // Walking: a spot off behind the way is not watched (the view stays on the way).
        const double dx = spot.x - eye.x, dy = spot.y - eye.y;
        double off = ge::core::libm::atan2(dy, dx) * (180 / ge::core::kPi) -
                     static_cast<double>(f.bot.pilot.pilot.yaw);
        while (off > 180) off -= 360;
        while (off < -180) off += 360;
        behind = std::fabs(off) > kWatchBack_deg;
      }
      if (pick >= 0 && f.features[sb::Feature::levelview]) {
        // Looked at near level: the spot raised or lowered to `kLevelTan` of the eye.
        const double dx = spot.x - eye.x, dy = spot.y - eye.y;
        const double flat = std::sqrt(dx * dx + dy * dy);
        const double most = flat * kLevelTan;
        const double dz = spot.z - eye.z;
        if (dz < -most) spot.z = static_cast<float>(eye.z - most);
        if (dz > most) spot.z = static_cast<float>(eye.z + most);
      }
      if (pick >= 0 && !behind) {
        f.bot.look = true;
        f.bot.look_at = spot;
        f.bot.look_by = holding ? "watch-hold" : "watch";
        f.stats.watching++;
        if (why) {
          why->decide("watch");
          why->fact("spots", static_cast<double>(f.watch.size()));
          why->fact("spot", pick);
          why->choose(heard ? "sound" : "way-in",
                      heard ? "the way in nearest a sound" : "a way into its area");
        }
      }
    }
  }
}

}  // namespace ge::shooterbots
