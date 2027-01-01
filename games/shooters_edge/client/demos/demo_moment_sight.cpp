// A kill looked at through its player's eyes (demo_moment_sight.hpp).
//
// ge:summary Walks the killer's view back from a kill to the instant the victim is in it
// ge:keywords moment-sight kill_seen seen_moments view-cone tracks line-of-sight
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_own_pictures_test.cpp
#include "shooters_edge/client/demos/demo_moment_sight.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace shooters_edge::client {

namespace sh = ge::shooter;
using Track = std::vector<ge::shooterbots::TrackPoint>;

namespace {

constexpr float kEyeUp = 22;         // a standing body's eye over its origin, units
constexpr float kAside = 32;         // degrees from the middle of the view, to each side
constexpr float kAboveBelow = 22;    // and up or down
constexpr double kSameKillS = 0.01;  // a beat is the kill's own time
constexpr double kStaleS = 0.25;     // a track's last point older than this tells nothing
constexpr float kNearest = 48;       // nearer than this the body fills the view

// The track's point at `t` or the last before it; null when it has none lately.
const ge::shooterbots::TrackPoint* point_at(const Track& track, double t) {
  const auto after = std::ranges::upper_bound(track, t, {}, &ge::shooterbots::TrackPoint::t);
  if (after == track.begin()) return nullptr;
  const ge::shooterbots::TrackPoint& p = *(after - 1);
  return t - p.t > kStaleS ? nullptr : &p;
}

float turn(float degrees) { return std::remainder(degrees, 360.0F); }

}  // namespace

std::optional<SeenKill> kill_seen(const DemoScan& scan, const DemoKill& kill,
                                  const ClearBetween& clear) {
  const auto known = [&](int slot) {
    return slot >= 0 && static_cast<size_t>(slot) < scan.tracks.size();
  };
  if (!known(kill.killer) || !known(kill.victim) || kill.killer == kill.victim) return {};
  // The recording's own player is seen from where his view was; the rest from their bodies.
  const bool own = kill.killer == scan.tracked && !scan.eyes.empty();
  const Track& eyes = own ? scan.eyes : scan.tracks[static_cast<size_t>(kill.killer)];
  const Track& body = scan.tracks[static_cast<size_t>(kill.victim)];
  constexpr double kDegrees = 180 / std::numbers::pi;
  constexpr double kStep = 0.02;
  constexpr int kSteps = static_cast<int>((kSeenAfterS + kSeenBeforeS) / kStep);
  for (int i = 0; i <= kSteps; i++) {
    const double t = kill.t + kSeenAfterS - i * kStep;
    const ge::shooterbots::TrackPoint* eye = point_at(eyes, t);
    if (eye == nullptr || eye->dead) continue;
    // Once dead he may be gone, or stand at his next start: where he fell is what is looked at.
    const ge::shooterbots::TrackPoint* him = t < kill.t ? point_at(body, t) : nullptr;
    const sh::Vec3f at = him != nullptr ? him->origin : kill.victim_at;
    sh::Vec3f from = eye->origin;
    if (!own) from.z += kEyeUp;
    const float x = at.x - from.x, y = at.y - from.y, z = at.z - from.z;
    const float across = std::hypot(x, y), distance = std::hypot(across, z);
    if (distance < kNearest || distance > kSeenFar) continue;
    const float yaw = static_cast<float>(std::atan2(y, x) * kDegrees);
    const float pitch = static_cast<float>(-std::atan2(z, across) * kDegrees);
    if (std::abs(turn(yaw - eye->yaw)) > kAside) continue;
    if (std::abs(turn(pitch - eye->pitch)) > kAboveBelow) continue;
    if (!clear(from, at)) continue;
    return SeenKill{.at_s = t, .distance = distance};
  }
  return {};
}

ge::replay::Highlights seen_moments(const DemoScan& scan, const ge::replay::Highlights& found,
                                    const ClearBetween& clear) {
  ge::replay::Highlights out = found;
  out.list.clear();
  for (const ge::replay::Highlight& h : found.list) {
    std::optional<SeenKill> best;
    for (const DemoKill& k : scan.kills) {
      if (k.killer != h.subject) continue;
      const bool its =
          std::ranges::any_of(h.beats, [&](double b) { return std::abs(b - k.t) < kSameKillS; });
      if (!its) continue;
      const std::optional<SeenKill> seen = kill_seen(scan, k, clear);
      if (seen && (!best || seen->distance < best->distance)) best = seen;
    }
    if (!best) continue;
    ge::replay::Highlight one = h;
    one.beats = {best->at_s};
    one.score *= 1 - 0.7 * static_cast<double>(best->distance / kSeenFar);
    out.list.push_back(std::move(one));
  }
  return out;
}

}  // namespace shooters_edge::client
