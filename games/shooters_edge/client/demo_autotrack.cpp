// Autotrack: the hottest player's cuts over a multiview recording (demo_autotrack.hpp).
//
// ge:summary Autotrack over a multiview recording: each sample's players and kit for the planner
// ge:keywords autotrack autotrack_plan autotrack_kit kit armour powerups quad shield
// ge:skill shooter replay
#include "shooters_edge/client/demo_autotrack.hpp"

#include <array>

#include "shooters_edge/client/timedemo.hpp"

namespace shooters_edge::client {

namespace {

constexpr int kSlots = 32;
// The classic item bits.
constexpr int32_t kScattergun = 1, kDouble = 2, kSpiker = 4, kHeavy = 8, kGrenades = 16,
                  kLauncher = 32, kArc = 64, kBlade = 4096;
constexpr int32_t kArmourGreen = 8192, kArmourYellow = 16384, kArmourRed = 32768;
constexpr int32_t kRing = 524288, kShield = 1048576, kQuad = 4194304;

}  // namespace

double autotrack_kit(int32_t items, int32_t armour, int32_t frags) {
  const double aw = (items & kArmourRed)      ? 3
                    : (items & kArmourYellow) ? 2
                    : (items & kArmourGreen)  ? 1
                                              : 0;
  const double ww = (items & kLauncher)     ? 10
                    : (items & kArc)        ? 10
                    : (items & kGrenades)   ? 6
                    : (items & kHeavy)      ? 4
                    : (items & kSpiker)     ? 2
                    : (items & kDouble)     ? 4
                    : (items & kScattergun) ? 2
                    : (items & kBlade)      ? 1
                                            : 0;
  double pw = 0;
  if (items & kRing) pw += 500;
  if (items & kQuad) pw += 900;
  if (items & kShield) pw += 1000;
  return aw * armour + 50 * ww + pw + frags;
}

bool autotrack_plan(const Demo& opened, const DemoScan& scan, const AutotrackSettings& set,
                    AutotrackPlan& out, std::string& error) {
  out = AutotrackPlan{};
  if (opened.state.format != DemoFormat::multiview && opened.multiview_source.empty()) {
    error =
        "autotrack needs a multiview recording (an .mvd or .mvd2) with every player's stats in it; "
        "pick one player with --track instead";
    return false;
  }
  const std::vector<ge::shooter::MatchKill> kills(scan.kills.begin(), scan.kills.end());
  ge::shooter::AutotrackPlanner plan(set, kills);
  Timedemo t;
  t.demo = opened;
  const Demo& d = t.demo;
  const DemoState& s = d.state;
  std::array<ge::shooter::TrackPlayer, kSlots> now{};
  std::array<int32_t, kSlots> items{}, was{};
  double next = 0;
  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const double at = t.timeline.t;
    if (at < next) continue;
    next = at + set.every_s;
    was = items;
    for (int i = 0; i < kSlots; i++) {
      ge::shooter::TrackPlayer& p = now[static_cast<size_t>(i)];
      p = ge::shooter::TrackPlayer{};
      p.team = s.teams[static_cast<size_t>(i)];
      items[static_cast<size_t>(i)] = 0;
      if (static_cast<size_t>(i) >= d.player_stats.size()) continue;
      const auto& st_i = d.player_stats[static_cast<size_t>(i)];
      const bool seen =
          static_cast<size_t>(i) < s.players.size() && s.players[static_cast<size_t>(i)].present;
      p.playing = seen;
      p.alive = seen && st_i[kStatHealth] > 0 && !s.players[static_cast<size_t>(i)].dead;
      const int32_t it = st_i[kStatItems];
      items[static_cast<size_t>(i)] = it;
      p.kit = autotrack_kit(it, st_i[kStatArmour], s.frags[static_cast<size_t>(i)]);
      // The powerups that cut at once: the quad, then the shield.
      const int32_t took = it & ~was[static_cast<size_t>(i)];
      p.took = (took & kQuad) != 0 ? "quad" : (took & kShield) != 0 ? "shield" : nullptr;
    }
    plan.sample(at, now);
  }
  out = plan.finish(t.timeline.t);
  return true;
}

}  // namespace shooters_edge::client
