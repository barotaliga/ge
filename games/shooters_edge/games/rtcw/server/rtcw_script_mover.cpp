// Return to Castle Wolfenstein's scripted moves (rtcw_script_mover.hpp).
//
// ge:summary Return to Castle Wolfenstein's scripted moves: a gotomarker's paths and arrival
// ge:keywords rtcw gotomarker mover-path rounding arrival
// ge:skill shooter classic
// ge:test tests/rtcw_script_mover_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

#include <cmath>

#include "gen3/path.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_entity.hpp"

namespace shooters_edge::server {

namespace {

namespace cl = ge::classic;

// The game's path numbers in the kit's terms (the back-and-forth stop has no rule here).
const ge::gen3::PathKinds& kinds() {
  static const ge::gen3::PathKinds k = [] {
    using ge::gen3::PathKind;
    ge::gen3::PathKinds out;
    const PathKind order[] = {PathKind::still,       PathKind::interpolated, PathKind::linear,
                              PathKind::linear_stop, PathKind::none,         PathKind::sine,
                              PathKind::gravity,     PathKind::low_gravity,  PathKind::floating,
                              PathKind::paused,      PathKind::accelerate,   PathKind::decelerate};
    for (PathKind p : order) out.by_number[static_cast<size_t>(out.count++)] = p;
    return out;
  }();
  return k;
}

// The angles' path to `to` over `ms`: each angle the short way round at a steady rate.
cl::RtcwTrajectory turn_to(const float from[3], const float to[3], int32_t ms, int32_t now) {
  cl::RtcwTrajectory t;
  t.kind = cl::kRtcwTrLinearStop;
  t.time = now;
  t.duration = ms;
  const double per_ms = ms ? 1000.0 / static_cast<double>(static_cast<float>(ms)) : 0.0;
  for (int i = 0; i < 3; ++i) {
    t.base[i] = from[i];
    float diff = to[i] - from[i];
    while (diff > 180.0f) diff -= 360.0f;
    while (diff < -180.0f) diff += 360.0f;
    t.delta[i] = static_cast<float>(static_cast<double>(diff) * per_ms);
  }
  return t;
}

}  // namespace

ge::gen3::Path rtcw_kit_path(const cl::RtcwTrajectory& path) {
  ge::gen3::Path p;
  p.kind = kinds().of(path.kind);
  p.time = path.time;
  p.duration = path.duration;
  p.base = {path.base[0], path.base[1], path.base[2]};
  p.delta = {path.delta[0], path.delta[1], path.delta[2]};
  return p;
}

void rtcw_path_at(const cl::RtcwTrajectory& path, int32_t ms, float out[3]) {
  const ge::shooter::Vec3f at = ge::gen3::path_at(rtcw_kit_path(path), ms);
  out[0] = at.x;
  out[1] = at.y;
  out[2] = at.z;
}

ge::shooter::Vec3f rtcw_path_rate_at(const cl::RtcwTrajectory& path, int32_t ms) {
  return ge::gen3::path_rate_at(rtcw_kit_path(path), ms);
}

RtcwGoto rtcw_goto_start(const RtcwGotoFrom& from, int32_t now) {
  RtcwGoto g;
  cl::RtcwTrajectory& pos = g.pos;
  float way[3];
  float squared = 0;
  for (int i = 0; i < 3; ++i) {
    way[i] = from.target_origin[i] - from.origin[i];
    squared += way[i] * way[i];
  }
  const float distance = std::sqrt(squared);
  const bool ramps = (from.flags & (kRtcwCommandAccel | kRtcwCommandDeccel)) != 0;
  pos.kind = cl::kRtcwTrLinearStop;
  pos.time = now;
  for (int i = 0; i < 3; ++i) pos.base[i] = from.origin[i];
  if (from.mover) {
    const float speed = from.speed != 0 ? from.speed : 100.0f;
    pos.duration = static_cast<int32_t>(distance * 1000.0f / speed);
    if (pos.duration <= 0) pos.duration = 1;
    const float per_ms = static_cast<float>(1000.0 / static_cast<double>(pos.duration));
    for (int i = 0; i < 3; ++i) pos.delta[i] = way[i] * per_ms;
    if (ramps) {
      // the time of half the speed; the rate the path ramps by is its delta over that time
      pos.duration = static_cast<int32_t>(1000.0 * static_cast<double>(distance) /
                                          (static_cast<double>(from.speed) / 2.0));
    }
  } else {
    const float unit = distance != 0 ? 1.0f / distance : 0.0f;
    for (int i = 0; i < 3; ++i) pos.delta[i] = way[i] * unit * from.speed;
    pos.duration = static_cast<int32_t>(1000.0f * (distance / from.speed));
  }
  if (from.mover && ramps) {
    pos.kind = (from.flags & kRtcwCommandAccel) ? cl::kRtcwTrAccelerate : cl::kRtcwTrDecelerate;
  }
  if (from.flags & kRtcwCommandTurn) {
    g.turns = true;
    g.apos = turn_to(from.angles, from.target_angles, pos.duration, now);
  }
  if (from.flags & kRtcwCommandWait) return g;
  g.beside = true;
  // rounded up to the server's frame, the rate slowed to match
  const int32_t d = pos.duration;
  if (d % 50 != 0) {
    const int32_t up = (d / 50) * 50 + 50;
    const float frac = static_cast<float>(up - d) / static_cast<float>(d);
    if (frac < 1) {
      const double slow = 1.0 / (1.0 + static_cast<double>(frac));
      for (float& v : pos.delta) v = static_cast<float>(static_cast<double>(v) * slow);
      pos.duration = up;
    }
  }
  return g;
}

bool rtcw_goto_arrive(cl::RtcwTrajectory& pos, cl::RtcwTrajectory& apos, int32_t now,
                      float origin[3], float angles[3]) {
  if (pos.time + pos.duration > now) {
    rtcw_path_at(pos, now, origin);
    rtcw_path_at(apos, now, angles);
    return false;
  }
  rtcw_path_at(apos, apos.time + apos.duration, angles);
  rtcw_path_at(pos, now, origin);
  for (cl::RtcwTrajectory* t : {&apos, &pos}) {
    const float* end = t == &apos ? angles : origin;
    *t = {};
    t->kind = cl::kRtcwTrStationary;
    t->time = now;
    for (int i = 0; i < 3; ++i) t->base[i] = end[i];
  }
  return true;
}

}  // namespace shooters_edge::server
