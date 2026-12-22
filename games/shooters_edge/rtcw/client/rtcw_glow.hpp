// THE SOFT GLOW ROUND A LAMP OR A TORCH: a picture that faces the eye wherever a glow the server
// placed is in plain sight. It is drawn over everything (what stands between hides all of it or
// nothing) and takes a fifth of a second to come and go. Its half width is a share of the
// screen's: a part by its size, the same near and far, and a part that shrinks with distance.
//
//   RtcwGlowFade& fade = fades[glow.entity];
//   const bool seen = rtcw_glow_in_view(glow, eye) && nothing_between(eye.at, glow.origin);
//   const float shown = step_rtcw_glow(fade, seen, now_ms);         // each frame
//   if (shown > 0) rtcw_glow_corners(glow, eye, corners);           // map units, by the eye
//
// ge:summary Lamps' and torches' glows: in view or not, fading in and out, the quad by the eye
// ge:keywords rtcw rtcw_glow corona flare torch lamp glow fade billboard step_rtcw_glow
// ge:keywords step_rtcw_find looked-at item brighten highlight
// ge:skill render
// ge:test tests/rtcw_glow_test.cpp
#pragma once

#include <cstdint>

#include "gen3/figure.hpp"

namespace shooters_edge::client {

struct RtcwSceneGlow {
  int32_t entity = 0;
  float origin[3] = {};
  uint8_t colour[3] = {};
  float size = 1;
};

// Where a body stands, upright: what hides a glow behind it.
struct RtcwSceneBox {
  float least[3] = {}, most[3] = {};
};
// Whether the straight way between two places goes through it.
bool rtcw_box_between(const RtcwSceneBox& box, const float (&from)[3], const float (&to)[3]);

struct RtcwGlowEye {
  float at[3] = {};
  ge::gen3::FigureAxes axes{};  // forward, left, up
  float across = 1;             // half the view's width, one unit ahead
};

// Whether the eye is on a thing at `at`: near it, and the nearer the less straight.
bool rtcw_looks_at(const RtcwGlowEye& eye, const float (&at)[3]);

struct RtcwGlowFade {
  bool seen = false;
  int32_t turned_ms = -1;  // when it was last found or lost; -1: never looked for
};

inline constexpr float kRtcwGlowReach = 1536;  // no glow is looked for further off

// Whether the eye looks its way from near enough; what stands between is the caller's to ask.
bool rtcw_glow_in_view(const RtcwSceneGlow& glow, const RtcwGlowEye& eye,
                       float reach = kRtcwGlowReach);

// How much of it shows now, 0 .. 1. One looked for the first time shows at once if it is seen.
float step_rtcw_glow(RtcwGlowFade& fade, bool seen, int32_t now_ms);

// Its corners in the map: top left, bottom left, bottom right, top right as the eye sees them.
// False when it is not ahead of the eye.
// The even light an item keeps, in the kit's least lights: 1 at rest, up to 4 a quarter of a second
// after the eye finds it, and back over a second once it looks away.
float step_rtcw_find(RtcwGlowFade& fade, bool seen, int32_t now_ms);

bool rtcw_glow_corners(const RtcwSceneGlow& glow, const RtcwGlowEye& eye, float (&out)[4][3]);

}  // namespace shooters_edge::client
