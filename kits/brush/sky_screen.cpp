// Whether a thing lies wholly behind the sky (sky_screen.hpp).
//
// ge:summary Lines from the eye to a box's middle and corners, each a sky's brush before the middle
// ge:keywords sky-screen hides hides_air met brush-trace corner
// ge:skill brush
// ge:test tests/brush_sky_screen_test.cpp
#include "brush/sky_screen.hpp"

#include <algorithm>
#include <cstdint>

namespace ge::brush {

namespace {
constexpr int32_t kSolid = 1;    // the contents a line stops at: glass and grates let it on
constexpr int32_t kSkyFlag = 4;  // a side's surface flag, the same in 38 and 46
}  // namespace

SkyScreen::SkyScreen(const Map& map)
    : tracer_(map),
      any_(!map.brushes.empty() && std::any_of(map.textures.begin(), map.textures.end(),
                                               [](const Texture& t) { return t.sky; })) {}

SkyScreen::Met SkyScreen::met(const float eye[3], const float at[3]) {
  constexpr float kPoint[3] = {0, 0, 0};
  const Trace t = tracer_.trace(eye, at, kPoint, kPoint, kSolid);
  if (t.start_solid || t.fraction >= 1) return Met::nothing;
  return (t.flags & kSkyFlag) != 0 ? Met::sky : Met::wall;
}

bool SkyScreen::hides(const float eye[3], const float lo[3], const float hi[3]) {
  const float middle[3] = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
  if (met(eye, middle) != Met::sky) return false;
  for (int corner = 0; corner < 8; ++corner) {
    const float at[3] = {(corner & 1) != 0 ? hi[0] : lo[0], (corner & 2) != 0 ? hi[1] : lo[1],
                         (corner & 4) != 0 ? hi[2] : lo[2]};
    if (met(eye, at) == Met::nothing) return false;
  }
  return true;
}

bool SkyScreen::hides_air(const float eye[3], const float lo[3], const float hi[3]) {
  constexpr int kAcross = 5, kUp = 3;
  int skies = 0;
  for (int i = 0; i < kAcross * kAcross * kUp; ++i) {
    const int step[3] = {i % kAcross, i / kAcross % kAcross, i / (kAcross * kAcross)};
    const float share[3] = {float(step[0]) / (kAcross - 1), float(step[1]) / (kAcross - 1),
                            float(step[2]) / (kUp - 1)};
    float at[3];
    for (int k = 0; k < 3; ++k) at[k] = lo[k] + share[k] * (hi[k] - lo[k]);
    const Met m = met(eye, at);
    if (m == Met::nothing) return false;
    skies += m == Met::sky;
  }
  return 2 * skies >= kAcross * kAcross * kUp;
}

}  // namespace ge::brush
