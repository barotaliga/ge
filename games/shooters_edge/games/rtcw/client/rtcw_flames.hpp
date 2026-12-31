// THE FLAMETHROWER'S FIRE DRAWN in a Return to Castle Wolfenstein level. How it flies is
// defs/rtcw_fire.hpp's.
//
//   RtcwFlames flames;                             // `flames.fire.laws` by the release
//   step_rtcw_flames(flames, nozzles, eye, now_ms, classic, sweep);
//   ... flames.shown (pictures turned to the eye), flames.ribbons (rtcw_ribbon_strip),
//   flames.lights
//
// - **Which flame shows as what** is the engine's thrown fire (particles/thrown_fire.hpp) with this
//   game's numbers (`rtcw_fire_look`): the blue cone at the nozzle, the jet, the older flames'
//   pictures, those that join and those left out. Here they become its ribbons and its pictures.
// - **The pilot flame** is a short blue cone that rises, with a faint blue light.
// - **The stream lights the room** from the middle of its fire, farther the more of it burns; the
//   campaign's does not in the classic picture.
//
// ge:summary Flamethrower fire drawn: the jet, the pictures of older fire, and their light
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_flames flamethrower fire stream jet flame
// ge:keywords pilot-flame nozzle flame-trap ribbon billboard client effect
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "particles/thrown_fire.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"

namespace shooters_edge::client {

using ge::classic::RtcwFlameMet;
using ge::classic::RtcwFlameSweep;
using ge::classic::RtcwNozzle;

struct RtcwFlames {
  struct Shown {
    std::array<std::array<float, 3>, 4> corners{};  // round from the lower left
    size_t picture = 0;                             // a row of `rtcw_flame_pictures`
  };
  ge::classic::RtcwFire fire;  // its laws are the release's
  // The frame's.
  std::vector<Shown> shown;
  std::vector<RtcwRibbon> ribbons;
  std::vector<RtcwTrailLight> lights;
  ge::particles::FireDrawn drawn;
  std::vector<ge::particles::FirePart> parts;  // of the jet drawn last
};

// The materials of `Shown::picture`, and of the blue cone, one of which shows at a time.
std::vector<std::string> rtcw_flame_pictures();
inline constexpr size_t kRtcwConePictures = 8;
size_t rtcw_cone_picture(int32_t now_ms);

void step_rtcw_flames(RtcwFlames& flames, std::span<const RtcwNozzle> nozzles,
                      const RtcwGlowEye& eye, int32_t now_ms, bool classic,
                      const RtcwFlameSweep& sweep);

}  // namespace shooters_edge::client
