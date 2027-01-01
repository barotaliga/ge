// A MADE MATCH FOR THE SYNC (sync.hpp), with its truth known: four players run seeded paths for
// ten minutes, frag each other and pick an item up every thirty seconds; a `Recording` is one
// player's view of it, started late on its own clock (which may run fast), and `view` is what a
// game's reader would give the sync for it. The tests and the `replay-sync` lab hold the sync's
// answers to each recording's true start.
//
// ge:summary Sync trial: a made match with known truth and its players' recordings as timelines
// ge:keywords replay-merge sync trial made-match truth recording view_timeline seeded
// ge:skill replay
// ge:test tests/replay_sync_test.cpp
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "core/prng.hpp"
#include "replay/sync.hpp"

namespace ge::replay::trial {

inline constexpr int kPlayers = 4;
inline constexpr int64_t kMatchMs = 600000;

// The match as it happened, in the server's time.
struct Truth {
  std::vector<std::vector<SyncPoint>> paths;  // a point every 50 ms a player
  std::vector<SyncEvent> events;              // frags (a key each) and an item (one key)
};

inline Truth match(bool player0_stands = false, uint32_t seed = 38) {
  Truth t;
  core::Rng rng{seed};
  for (int p = 0; p < kPlayers; p++) {
    std::vector<SyncPoint> path;
    float x = static_cast<float>(p) * 300, y = 0, vx = 0, vy = 0;
    for (int64_t ms = 0; ms <= kMatchMs; ms += 50) {
      if (ms % 700 == 0) {  // a new heading now and then, as a player turns
        vx = static_cast<float>(core::next(rng) * 640 - 320);
        vy = static_cast<float>(core::next(rng) * 640 - 320);
      }
      if (p == 0 && player0_stands) vx = vy = 0;
      x += vx * 0.05F;
      y += vy * 0.05F;
      path.push_back({ms, x, y, 24});
    }
    t.paths.push_back(std::move(path));
  }
  for (int i = 0; i < 40; i++)
    t.events.push_back({static_cast<int64_t>(core::next(rng) * static_cast<double>(kMatchMs)),
                        1000 + static_cast<uint64_t>(i)});
  for (int64_t ms = 15000; ms < kMatchMs; ms += 30000) t.events.push_back({ms, 7});  // an item
  return t;
}

// Another match on the same map: other paths, and frags of which half are the first's (the same
// two players at the same score) at other moments.
inline Truth other_match() {
  Truth t = match(false, 1138);
  for (SyncEvent& e : t.events)
    if (e.key >= 1000) e.key += 20;
  return t;
}

// What the game itself calls out in every match at the same moments: the countdown and each
// minute left.
inline void add_calls(Truth& t) {
  for (int i = 0; i < 10; i++)
    t.events.push_back({int64_t{1000} * i, 500 + static_cast<uint64_t>(i)});
  for (int i = 1; i < 10; i++)
    t.events.push_back({int64_t{60000} * i, 600 + static_cast<uint64_t>(i)});
}

struct Recording {
  int player = 0;
  int64_t start_ms = 0;   // the server's time when the player pressed record
  double fast_ppm = 0;    // how fast the recording's clock runs
  double uneven = 0;      // a part of the time it runs faster by, a minute and a half at a time,
                          // and slower by for the next: a machine that cannot keep up now and then
  int64_t jitter_ms = 0;  // how late an event may show in this view
  bool clock = false;     // whether its packets carry the server's time
  bool paths = true;
  int events_kept = 1000;  // the first so many of the events it saw
};

// The view's own time of a server moment.
inline int64_t local(const Recording& r, int64_t server_ms) {
  constexpr int64_t kHalf = 90000;
  const int64_t since = server_ms - r.start_ms;
  const int64_t into = since % (2 * kHalf);
  const double swing = static_cast<double>(into < kHalf ? into : 2 * kHalf - into) * r.uneven;
  const double l = static_cast<double>(since) * (1 + r.fast_ppm / 1e6) + swing;
  return std::llround(l);
}

inline ViewTimeline view(const Truth& t, const Recording& r) {
  ViewTimeline v;
  v.player = r.player;
  v.start_ms = 0;
  v.end_ms = local(r, kMatchMs);
  core::Rng rng{static_cast<uint32_t>(100 + r.player)};
  int kept = 0;
  for (const SyncEvent& e : t.events) {
    if (e.local_ms < r.start_ms || kept++ >= r.events_kept) continue;
    const auto late = static_cast<int64_t>(core::next(rng) * static_cast<double>(r.jitter_ms + 1));
    v.events.push_back({local(r, e.local_ms) + late, e.key});
  }
  if (r.clock)
    for (int64_t ms = r.start_ms; ms <= kMatchMs; ms += 1000) v.clock.push_back({local(r, ms), ms});
  if (r.paths)
    for (int p = 0; p < kPlayers; p++) {
      SyncPath path;
      path.player = p;
      for (const SyncPoint& q : t.paths[static_cast<size_t>(p)]) {
        if (q.local_ms < r.start_ms) continue;
        // Another player is in sight twenty seconds in every forty.
        if (p != r.player && (q.local_ms / 20000 + p) % 2 == 0) continue;
        path.points.push_back({local(r, q.local_ms), q.x, q.y, q.z});
      }
      v.paths.push_back(std::move(path));
    }
  return v;
}

inline int64_t off(int64_t a, int64_t b) { return a > b ? a - b : b - a; }

}  // namespace ge::replay::trial
