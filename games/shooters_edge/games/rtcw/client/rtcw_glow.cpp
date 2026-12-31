// What the eye makes of lamps and items (rtcw_glow.hpp).
//
// ge:summary A lamp's cone and reach, a glow's corners near the eye, an item found and lost
// ge:keywords rtcw rtcw_glow corona flare glow billboard corners looked-at item
// ge:skill render
// ge:test tests/rtcw_glow_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace shooters_edge::client {

namespace {

constexpr float kCone = 0.6f;  // the least cosine off the way the eye looks
// A glow is laid this far ahead of the eye, in front of all that is drawn.
constexpr float kLaidAhead = 5;

float ahead_of(const float (&at)[3], const RtcwGlowEye& eye, float (&way)[3]) {
  float ahead = 0;
  for (size_t i = 0; i < 3; ++i) {
    way[i] = at[i] - eye.at[i];
    ahead += way[i] * eye.axes[0][i];
  }
  return ahead;
}

}  // namespace

bool rtcw_glow_in_view(const RtcwSceneGlow& glow, const RtcwGlowEye& eye, float reach) {
  float way[3];
  const float ahead = ahead_of(glow.origin, eye, way);
  const auto off = static_cast<float>(
      std::sqrt(static_cast<double>(way[0] * way[0] + way[1] * way[1] + way[2] * way[2])));
  return off > 0 && off <= reach && ahead > kCone * off;
}

bool rtcw_looks_at(const RtcwGlowEye& eye, const float (&at)[3]) {
  constexpr float kNear = 255, kWide = 0.94f, kNarrows = 0.057f;
  float ahead = 0, square = 0;
  for (size_t i = 0; i < 3; ++i) {
    const float way = at[i] - eye.at[i];
    ahead += way * eye.axes[0][i];
    square += way * way;
  }
  const float off = std::sqrt(square);
  return off <= kNear && ahead >= off * (kWide + kNarrows * off / kNear);
}

float step_rtcw_find(RtcwFindFade& fade, bool seen, int32_t now_ms) {
  constexpr float kBrightens = 250, kDims = 1000;  // ms
  constexpr float kRest = 1, kMost = 4;
  if (fade.turned_ms > now_ms) fade = {};  // the level began again
  if (seen != fade.seen) fade = {.seen = seen, .turned_ms = now_ms};
  if (fade.turned_ms < 0) return kRest;
  const auto since = static_cast<float>(now_ms - fade.turned_ms);
  const float part = fade.seen ? since / kBrightens : 1 - since / kDims;
  return std::clamp(part * kMost, kRest, kMost);
}

void rtcw_glow_corners(const float (&at)[3], float share, const RtcwGlowEye& eye,
                       float (&out)[4][3]) {
  float way[3];
  const float nearer = kLaidAhead / ahead_of(at, eye, way);
  const float half = eye.across * kLaidAhead * share;  // `across` is half the picture's width
  constexpr float kSides[4][2] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}};  // left, up
  for (size_t c = 0; c < 4; ++c)
    for (size_t i = 0; i < 3; ++i)
      out[c][i] = eye.at[i] + way[i] * nearer +
                  half * (kSides[c][0] * eye.axes[1][i] + kSides[c][1] * eye.axes[2][i]);
}

}  // namespace shooters_edge::client
