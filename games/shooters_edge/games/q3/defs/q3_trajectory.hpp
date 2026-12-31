// QUAKE III ARENA'S TRAJECTORIES, WORKED OUT: where a thing on a `Q3Trajectory` (q3_state.hpp) is
// at a time, and how fast it moves there. The server, the client's drawing and its prediction all
// ask the same two questions of the same record, so a missile, a mover or a dropped item is at
// the same place for each of them without being resent every frame.
//
// The arithmetic is the kit's (gen3/path.hpp); this file numbers Quake III Arena's kinds for it.
// Times are milliseconds.
//
// - `q3_at`: stationary and interpolated rest at `base`; linear is `base + delta × seconds`; a
//   linear stop runs from `time` for `duration` and rests at its end (and at `base` before its
//   start); a sine swings `delta` each way round `base`, one turn a `duration`; gravity is linear
//   and falls by 800 units a second squared.
// - `q3_rate_at`: the velocity there: zero, `delta`, zero once a linear stop has run out, the
//   sine's cosine at half reach, `delta` less 800 a second.
//
// ge:summary Quake III Arena's trajectories worked out: a place and a rate at a time
// ge:keywords q3 q3-trajectory trajectory evaluate linear linear-stop sine gravity missile-path
// ge:keywords mover-path q3_at q3_rate_at
// ge:skill classic shooter
// ge:test tests/classic_q3_arms_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>

#include "gen3/path.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace ge::classic {

// A state's three floats as a vector, and back.
inline ge::shooter::Vec3f q3_vec(const float a[3]) { return {a[0], a[1], a[2]}; }
inline void q3_put(float a[3], ge::shooter::Vec3f v) {
  a[0] = v.x;
  a[1] = v.y;
  a[2] = v.z;
}

// Quake III Arena's record numbers for the kit's path kinds (gen3/path.hpp).
inline constexpr gen3::PathKinds kQ3PathKinds{
    {gen3::PathKind::still, gen3::PathKind::interpolated, gen3::PathKind::linear,
     gen3::PathKind::linear_stop, gen3::PathKind::sine, gen3::PathKind::gravity},
    6};

// A record as the kit's path.
inline gen3::Path q3_path(const Q3Trajectory& tr) {
  return {kQ3PathKinds.of(tr.kind), tr.time, tr.duration, q3_vec(tr.base), q3_vec(tr.delta)};
}

// Where `tr` is at `at_ms`.
inline ge::shooter::Vec3f q3_at(const Q3Trajectory& tr, int32_t at_ms) {
  return gen3::path_at(q3_path(tr), at_ms);
}

// How fast `tr` moves at `at_ms`, units a second.
inline ge::shooter::Vec3f q3_rate_at(const Q3Trajectory& tr, int32_t at_ms) {
  return gen3::path_rate_at(q3_path(tr), at_ms);
}

}  // namespace ge::classic
