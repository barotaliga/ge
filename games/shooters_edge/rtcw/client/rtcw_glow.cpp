// Lamps' and torches' glows by the eye (rtcw_glow.hpp).
//
// ge:summary A glow's cone and reach, its fade in and out, and its corners near the eye
// ge:keywords rtcw rtcw_glow corona flare glow fade billboard corners
// ge:skill render
// ge:test tests/rtcw_glow_test.cpp
#include "shooters_edge/rtcw/client/rtcw_glow.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace shooters_edge::client {

namespace {

constexpr float kCone = 0.6f;        // the least cosine off the way the eye looks
constexpr float kShare = 1 / 16.0f;  // of the screen's width, for a glow of size 1
constexpr float kNearShare = 8;      // and this many units' worth of it, by its distance ahead
constexpr float kFadeMs = 200;
// It is laid this far ahead of the eye, in front of all that is drawn.
constexpr float kLaidAhead = 5;

float ahead_of(const RtcwSceneGlow& glow, const RtcwGlowEye& eye, float (&way)[3]) {
  float ahead = 0;
  for (size_t i = 0; i < 3; ++i) {
    way[i] = glow.origin[i] - eye.at[i];
    ahead += way[i] * eye.axes[0][i];
  }
  return ahead;
}

}  // namespace

bool rtcw_glow_in_view(const RtcwSceneGlow& glow, const RtcwGlowEye& eye, float reach) {
  float way[3];
  const float ahead = ahead_of(glow, eye, way);
  const auto off = static_cast<float>(
      std::sqrt(static_cast<double>(way[0] * way[0] + way[1] * way[1] + way[2] * way[2])));
  return off > 0 && off <= reach && ahead > kCone * off;
}

bool rtcw_box_between(const RtcwSceneBox& box, const float (&from)[3], const float (&to)[3]) {
  float in = 0, out = 1;  // the share of the way at which it is entered and left
  for (size_t i = 0; i < 3; ++i) {
    const float way = to[i] - from[i];
    if (way == 0) {
      if (from[i] < box.least[i] || from[i] > box.most[i]) return false;
      continue;
    }
    const float a = (box.least[i] - from[i]) / way, b = (box.most[i] - from[i]) / way;
    in = std::max(in, std::min(a, b));
    out = std::min(out, std::max(a, b));
  }
  return in <= out;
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

float step_rtcw_glow(RtcwGlowFade& fade, bool seen, int32_t now_ms) {
  if (fade.turned_ms < 0 || fade.turned_ms > now_ms) {
    fade.turned_ms = std::max(0, now_ms - static_cast<int32_t>(kFadeMs));
    fade.seen = seen;
  } else if (seen != fade.seen) {
    fade.turned_ms = now_ms;
    fade.seen = seen;
  }
  const float part = std::min(1.0f, static_cast<float>(now_ms - fade.turned_ms) / kFadeMs);
  return fade.seen ? part : 1 - part;
}

float step_rtcw_find(RtcwGlowFade& fade, bool seen, int32_t now_ms) {
  constexpr float kBrightens = 250, kDims = 1000;  // ms
  constexpr float kRest = 1, kMost = 4;
  if (fade.turned_ms > now_ms) fade = {};  // the level began again
  if (seen != fade.seen) fade = {.seen = seen, .turned_ms = now_ms};
  if (fade.turned_ms < 0) return kRest;
  const auto since = static_cast<float>(now_ms - fade.turned_ms);
  const float part = fade.seen ? since / kBrightens : 1 - since / kDims;
  return std::clamp(part * kMost, kRest, kMost);
}

bool rtcw_glow_corners(const RtcwSceneGlow& glow, const RtcwGlowEye& eye, float (&out)[4][3]) {
  float way[3];
  const float ahead = ahead_of(glow, eye, way);
  if (ahead <= 1) return false;
  const float nearer = kLaidAhead / ahead;
  // The screen's width at that depth, and the glow's half of it.
  const float half = 2 * eye.across * kLaidAhead * (kShare * glow.size + kNearShare / ahead);
  constexpr float kSides[4][2] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}};  // left, up
  for (size_t c = 0; c < 4; ++c)
    for (size_t i = 0; i < 3; ++i)
      out[c][i] = eye.at[i] + way[i] * nearer +
                  half * (kSides[c][0] * eye.axes[1][i] + kSides[c][1] * eye.axes[2][i]);
  return true;
}

}  // namespace shooters_edge::client
