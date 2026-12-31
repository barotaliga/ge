// A LAMP OR A TORCH THAT GLOWS, AS THE SERVER TELLS OF IT, and what the eye makes of what it looks
// at: which lamps it looks towards, the flat picture a glow is laid as before it, and the items it
// rests on, which brighten. How large a glow is, what hides it and how it fades is the engine's
// (gpu_rtcw_glows.hpp).
//
// ge:summary A told lamp and who stands before it, a glow's quad by the eye, items looked at
// ge:keywords rtcw rtcw_glow corona flare torch lamp glow billboard rtcw_glow_corners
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

struct RtcwGlowEye {
  float at[3] = {};
  ge::gen3::FigureAxes axes{};  // forward, left, up
  float across = 1;             // half the view's width, one unit ahead
  float seconds = 0;            // the materials' clock
};

// Whether the eye is on a thing at `at`: near it, and the nearer the less straight.
bool rtcw_looks_at(const RtcwGlowEye& eye, const float (&at)[3]);

struct RtcwFindFade {
  bool seen = false;
  int32_t turned_ms = -1;  // when it was last found or lost; -1: never looked for
};

inline constexpr float kRtcwGlowReach = 1536;  // no glow is looked for further off

// Whether the eye looks its way from near enough: such a lamp counts towards those the classic
// picture has room for, seen or not.
bool rtcw_glow_in_view(const RtcwSceneGlow& glow, const RtcwGlowEye& eye,
                       float reach = kRtcwGlowReach);

// The even light an item keeps, in the kit's least lights: 1 at rest, up to 4 a quarter of a second
// after the eye finds it, and back over a second once it looks away.
float step_rtcw_find(RtcwFindFade& fade, bool seen, int32_t now_ms);

// A glow's corners in the map: top left, bottom left, bottom right, top right as the eye sees them.
// `at` is ahead of the eye; `share` is its side over the picture's width.
void rtcw_glow_corners(const float (&at)[3], float share, const RtcwGlowEye& eye,
                       float (&out)[4][3]);

}  // namespace shooters_edge::client
