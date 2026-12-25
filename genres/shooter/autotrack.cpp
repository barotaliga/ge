// Autotrack's planner: the hottest player's cuts over a match (autotrack.hpp).
//
// ge:summary AutotrackPlanner: each sample rated by kit and streaks, the cuts it makes
// ge:keywords autotrack autotrack_at hottest-player streak cuts dwell margin
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_autotrack_test.cpp
#include "shooter/autotrack.hpp"

#include <algorithm>
#include <utility>

namespace ge::shooter {

AutotrackPlanner::AutotrackPlanner(const AutotrackSettings& set, std::span<const MatchKill> kills,
                                   std::span<const ge::replay::Highlight> moments)
    : set_(set) {
  known(kills, moments);
}

void AutotrackPlanner::known(std::span<const MatchKill> kills,
                             std::span<const ge::replay::Highlight> moments) {
  scan_ = kills;
  moments_ = moments;
  for (auto& k : kills_) k.clear();
  for (auto& d : deaths_) d.clear();
  // Each slot's enemy kills and deaths, in time order, off the scan.
  for (const MatchKill& k : kills) {
    if (k.victim >= 0 && k.victim < kMatchSlots)
      deaths_[static_cast<size_t>(k.victim)].push_back(k.t);
    if (k.killer < 0 || k.killer >= kMatchSlots || k.killer == k.victim) continue;
    kills_[static_cast<size_t>(k.killer)].push_back(k.t);
  }
}

void AutotrackPlanner::sample(double at, const std::array<TrackPlayer, kMatchSlots>& now) {
  out_.samples++;
  const auto teammates = [&](int a, int b) {
    return !now[static_cast<size_t>(a)].team.empty() &&
           now[static_cast<size_t>(a)].team == now[static_cast<size_t>(b)].team;
  };
  const auto count_in = [](const std::vector<double>& v, double from, double to) {
    int n = 0;
    for (double x : v) n += x > from && x <= to ? 1 : 0;
    return n;
  };
  for (int i = 0; i < kMatchSlots; i++) {
    // Kills that count: enemies only (the scan's killer; a teammate's death is no streak).
    double died = -1e9;
    for (double x : deaths_[static_cast<size_t>(i)])
      if (x <= at) died = x;
    int streak = 0, recent = 0;
    for (const MatchKill& k : scan_) {
      if (k.killer != i || k.victim < 0 || teammates(i, k.victim)) continue;
      if (k.t > died && k.t <= at) streak++;
      if (k.t > at - set_.window_s && k.t <= at + set_.lookahead_s) recent++;
    }
    hot_[static_cast<size_t>(i)] =
        now[static_cast<size_t>(i)].kit + set_.streak_weight * streak + set_.recent_weight * recent;
  }
  const ge::replay::TrackPull moment = ge::replay::track_pull(moments_, at, set_.lookahead_s);
  if (moment.subject >= 0 && moment.subject < kMatchSlots)
    hot_[static_cast<size_t>(moment.subject)] += set_.moment_weight * moment.pull;
  // The hottest alive, `skip` aside, within the locked team.
  const auto hottest = [&](int skip) {
    int best = -1;
    for (int i = 0; i < kMatchSlots; i++) {
      const TrackPlayer& p = now[static_cast<size_t>(i)];
      if (i == skip || !p.alive) continue;
      if (set_.lockteam && !team_.empty() && p.team != team_) continue;
      if (best < 0 || hot_[static_cast<size_t>(i)] > hot_[static_cast<size_t>(best)]) best = i;
    }
    return best;
  };
  const auto cut = [&](int slot, const char* why) {
    out_.cuts.push_back({at, slot, why, hot_[static_cast<size_t>(slot)]});
    tracked_ = slot;
    on_since_ = at;
    last_cut_ = at;
    dead_since_ = -1;
    if (team_.empty()) team_ = now[static_cast<size_t>(slot)].team;
  };
  if (tracked_ < 0) {
    const int b = hottest(-1);
    if (b >= 0) cut(b, "start");
    return;
  }
  if (at - last_cut_ < set_.gap_s) return;
  const TrackPlayer& me = now[static_cast<size_t>(tracked_)];
  if (!me.alive) {
    if (dead_since_ < 0) dead_since_ = at;
    if (at - dead_since_ >= set_.deathwait_s || !me.playing) {
      const int b = hottest(tracked_);
      if (b >= 0) cut(b, "death");
    }
    return;
  }
  dead_since_ = -1;
  const int c = hottest(tracked_);
  if (c < 0) return;
  const double my_hot = hot_[static_cast<size_t>(tracked_)];
  const double need = my_hot + std::max(set_.margin, set_.margin_share * my_hot);
  if (hot_[static_cast<size_t>(c)] <= need) return;
  const char* took = now[static_cast<size_t>(c)].took;
  const bool burst = count_in(kills_[static_cast<size_t>(c)], at - set_.every_s, at) > 0 &&
                     count_in(kills_[static_cast<size_t>(c)], at - set_.window_s, at) >= 2;
  const bool pulled = c == moment.subject;
  if (took != nullptr || burst || pulled)
    cut(c, took != nullptr ? took : burst ? "kills" : "moment");
  else if (at - on_since_ >= set_.dwell_s)
    cut(c, "hotter");
}

AutotrackPlan AutotrackPlanner::finish(double length_s) {
  out_.length_s = length_s;
  return std::move(out_);
}

int autotrack_at(const AutotrackPlan& plan, double t) {
  int slot = -1;
  for (const AutotrackCut& c : plan.cuts) {
    if (c.t > t) break;
    slot = c.slot;
  }
  return slot;
}

}  // namespace ge::shooter
