// A JOINED WINDOW DRAWN BETWEEN SNAPSHOTS, for every game of the third generation: the last two
// snapshots kept as read, the clock the picture is drawn on, everything placed between the two at
// its share, and the view's motion eased.
//
// THE DRAWN CLOCK, in the server's ms: it runs at the wall clock's pace every frame and is eased
// toward one snapshot behind the newest (its own pace kept when a snapshot comes early or late),
// so what is drawn between two snapshots moves as smoothly as the frames are drawn and never
// stands still while the next is on its way.
//
// ge:summary A joined third-generation game drawn between its last two snapshots: the drawn clock,
// ge:summary places and the eye between, the view's motion eased
// ge:keywords gen3-remote interpolation drawn-clock lerp cl_timenudge snapshot between eye
// ge:keywords gen3_drawn_share gen3_drawn_between gen3_ease_kick view-kick teleport
// ge:skill net gen3
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

struct Gen3Drawn {
  // The eye as the last two snapshots had it: what a player not run ahead is drawn between.
  ge::shooter::Vec3f eye_old{}, eye_new{};
  // The game's own view (its scene of figures, items and missiles) of the last two snapshots,
  // and the one drawn between them.
  std::shared_ptr<const client::DemoModuleView> view_old, view_new;
  std::shared_ptr<client::DemoModuleView> view_drawn;
  // The drawn clock; -1 before the first. `drawn_wall_s` is the window's clock when it was last
  // moved.
  double drawn_ms = -1, drawn_wall_s = -1;
  // The view's motion (DemoState::kick) as last drawn, eased toward the run ahead's or, on a frame
  // not run ahead, the newest snapshot's (`kick_told`); `kick_wall_s` the window's clock then (-1:
  // none yet, drawn where it should be).
  ge::shooter::Vec3f kick_drawn{}, kick_told{};
  double kick_wall_s = -1;
  bool before_entry = false;  // the newest snapshot was made before the player entered the level
  int32_t time_nudge_ms = 0;  // cl_timenudge: the drawn time moved against the server's
};

// The most a thing moves between two snapshots and is still drawn between them, units: further is
// a teleport or a respawn, drawn where the newest snapshot has it.
inline constexpr float kGen3MostBetween = 256.0f;

namespace gen3_remote_detail {

// How long the drawn clock takes to close most of a gap to where it should be, in seconds: long
// enough that one snapshot come early or late is not seen as a lurch, short enough that a changed
// ping or rate is caught up within a fraction of a second.
inline constexpr double kDrawnEaseS = 0.2;

// How long the view's tilt and stride take to close most of a jump, in seconds: a few frames, too
// short to blunt the stride's own swing.
inline constexpr double kKickEaseS = 0.03;

}  // namespace gen3_remote_detail

// Where the frame drawn now falls between two snapshots of the server's times `old_ms` and
// `new_ms` (0: the older, 1: the newest), off the drawn clock moved to `now_s`; the newest came
// at `arrived_s`.
inline double gen3_drawn_share(Gen3Drawn& q, double old_ms, double new_ms, double arrived_s,
                               double now_s) {
  const double span = new_ms - old_ms;
  if (!(span > 0)) return 1;
  // Where it should be: one snapshot behind the newest and running on since it came;
  // cl_timenudge moves it (below zero draws later than told, nearer the newest).
  const double target = new_ms - span + (now_s - arrived_s) * 1e3 - q.time_nudge_ms;
  if (q.drawn_ms < 0 || std::fabs(target - q.drawn_ms) > 2 * span + 100) {
    q.drawn_ms = target;  // the first frame, or too far off to ease: there at once
  } else {
    const double dt = std::clamp(now_s - q.drawn_wall_s, 0.0, 0.25);
    const double run = q.drawn_ms + dt * 1e3;
    const double eased = run + (target - run) * std::min(1.0, dt / gen3_remote_detail::kDrawnEaseS);
    q.drawn_ms = std::max(q.drawn_ms, eased);  // never backwards
  }
  q.drawn_wall_s = now_s;
  return std::clamp((q.drawn_ms - old_ms) / span, 0.0, 1.0);
}

// `shown` placed between `was` and `is` at `t` (0 the older, 1 the newer): those in both with one
// model that moved, and no further than `kGen3MostBetween`. The count placed.
inline int gen3_drawn_between(std::vector<client::DemoEntity>& shown,
                              const std::vector<client::DemoEntity>& was,
                              const std::vector<client::DemoEntity>& is, float t) {
  int placed = 0;
  const size_t count = std::min({shown.size(), was.size(), is.size()});
  for (size_t i = 0; i < count; i++) {
    if (!was[i].present || !is[i].present || !shown[i].present || was[i].model != is[i].model)
      continue;
    const sh::Vec3f step = is[i].origin - was[i].origin;
    const float far = sh::length(step);
    if (far == 0 || far > kGen3MostBetween) continue;
    shown[i].origin = was[i].origin + step * t;
    placed++;
  }
  return placed;
}

// A snapshot came and was read into `st`: the last two kept, as read, for drawing between them.
inline void gen3_keep_snapshot(Remote& r, Gen3Drawn& q, const client::DemoState& st, double now_s,
                               bool before_entry = false) {
  r.ents_old.swap(r.ents_new);
  r.ents_new = st.entities;
  r.players_old.swap(r.players_new);
  r.players_new = st.players;
  q.eye_old = q.eye_new;
  q.eye_new = st.eye;
  q.view_old = q.view_new;
  q.view_new = st.module_view;
  r.frame_old_s = r.frame_new_s;
  r.frame_new_s = now_s;
  const bool entered = std::exchange(q.before_entry, before_entry) && !before_entry;
  if (st.levels == r.levels && !entered) return;
  r.ents_old.clear();  // a new level, or the player just entered it: nothing to draw between
  r.players_old.clear();
  r.frame_old_s = -1;
  q.view_old.reset();
  q.drawn_ms = -1;
  q.kick_wall_s = -1;
}

// The eye between the last two snapshots at `t`: a step further than a teleport's is drawn where
// the newest snapshot has it.
inline void gen3_eye_between(Remote& r, const Gen3Drawn& q, client::DemoState& st, float t) {
  const sh::Vec3f step = q.eye_new - q.eye_old;
  const float far = sh::length(step);
  if (!st.intermission && far > 0 && far <= kGen3MostBetween) {
    st.eye = q.eye_old + step * t;
    r.lerped++;
  } else {
    st.eye = q.eye_new;
  }
}

// The run's tilt, the stride and a blow's kick (`st.kick`) eased to where they should be, so
// nothing that jumps between two frames jumps on the screen: the stride's count put back to its
// start as the player stops (its last tilt dropped at once), a run ahead corrected by the server,
// a frame not run ahead that falls back on the snapshot's.
inline void gen3_ease_kick(Gen3Drawn& q, client::DemoState& st, bool predicted, double now_s) {
  const sh::Vec3f wanted = predicted ? st.kick : q.kick_told;
  const double since = now_s - q.kick_wall_s;
  if (q.kick_wall_s < 0 || st.intermission || since < 0 || since > 0.25) {
    q.kick_drawn = wanted;
  } else {
    const auto eased = static_cast<float>(since / (gen3_remote_detail::kKickEaseS + since));
    q.kick_drawn = q.kick_drawn + (wanted - q.kick_drawn) * eased;
  }
  q.kick_wall_s = now_s;
  st.kick = q.kick_drawn;
}

}  // namespace shooters_edge::net
