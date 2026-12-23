// A lamp's flares as one glow (lamp_flares.hpp).
//
// ge:summary The flares of one lamp joined, the way it faces and where its glow is drawn
// ge:keywords flare lamp lamp_flares lamp_flare_at lamp_faces cluster
// ge:skill brush
// ge:test tests/brush_lamp_flares_test.cpp
#include "brush/lamp_flares.hpp"

#include <algorithm>

#include "core/math.hpp"

namespace ge::brush {

namespace {

constexpr float kOneWay = 0.7f;    // the mean of its flares' ways is this long at least: one side
constexpr float kClearance = 4;    // map units out of the shade
constexpr float kNotClose = 0.5f;  // of the way to the eye at most, from right beside it

float distance_of(const float a[3], const float b[3]) {
  return float(core::hypot3(double(a[0] - b[0]), double(a[1] - b[1]), double(a[2] - b[2])));
}

}  // namespace

std::vector<LampFlare> lamp_flares(std::span<const Flare> flares) {
  std::vector<LampFlare> lamps;
  std::vector<bool> taken(flares.size(), false);
  std::vector<size_t> members;
  for (size_t i = 0; i < flares.size(); ++i) {
    if (taken[i]) continue;
    members.clear();
    for (size_t k = i; k < flares.size(); ++k) {
      if (taken[k] || distance_of(flares[k].origin, flares[i].origin) > kLampReach) continue;
      taken[k] = true;
      members.push_back(k);
    }
    LampFlare& lamp = lamps.emplace_back();
    lamp.flare = flares[i];
    if (members.size() < 2) continue;
    const auto share = 1.0f / float(members.size());
    for (size_t c = 0; c < 3; ++c) {
      float at = 0, colour = 0, way = 0;
      for (const size_t k : members) {
        at += flares[k].origin[c];
        colour += flares[k].colour[c];
        way += flares[k].normal[c];
      }
      lamp.flare.origin[c] = at * share;
      lamp.flare.colour[c] = colour * share;
      lamp.flare.normal[c] = way * share;
    }
    for (const size_t k : members)
      lamp.radius = std::max(lamp.radius, distance_of(flares[k].origin, lamp.flare.origin));
    const float* n = lamp.flare.normal;
    if (core::hypot3(double(n[0]), double(n[1]), double(n[2])) < double(kOneWay))
      std::fill_n(lamp.flare.normal, 3, 0.0f);
  }
  return lamps;
}

bool lamp_faces(const LampFlare& lamp, const float eye[3]) {
  float facing = 0;
  for (size_t c = 0; c < 3; ++c) facing += (eye[c] - lamp.flare.origin[c]) * lamp.flare.normal[c];
  return facing >= 0;
}

void lamp_flare_at(const LampFlare& lamp, const float eye[3], float out[3]) {
  std::copy_n(lamp.flare.origin, 3, out);
  if (!(lamp.radius > 0)) return;
  const float far = distance_of(eye, lamp.flare.origin);
  if (!(far > 0)) return;
  const float step = std::min((lamp.radius + kClearance) / far, kNotClose);
  for (size_t c = 0; c < 3; ++c) out[c] += (eye[c] - out[c]) * step;
}

}  // namespace ge::brush
