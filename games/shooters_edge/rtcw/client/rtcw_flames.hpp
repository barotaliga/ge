// THE FLAMETHROWER'S FIRE DRAWN in a Return to Castle Wolfenstein level. How it flies is
// defs/rtcw_fire.hpp's.
//
//   RtcwFlames flames;                             // `flames.fire.laws` by the release
//   step_rtcw_flames(flames, nozzles, eye, now_ms, dice, sweep);
//   ... flames.shown (pictures turned to the eye), flames.ribbons (rtcw_ribbon_strip),
//   flames.lights
//
// - **Young** fire is a ribbon (the jet, and a blue cone at the nozzle); older fire is pictures of
//   its own, by age. Licks that would lie on one another join, and those that hide behind the last
//   one drawn are left out (the campaign's).
// - **The pilot flame** is a short blue cone that rises, with a faint blue light.
//
// ge:summary Flamethrower fire drawn: the jet, the pictures of older fire, the pilot flame's light
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_flames flamethrower fire stream jet lick
// ge:keywords pilot-flame nozzle flame-trap ribbon billboard client effect
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/rtcw/defs/rtcw_fire.hpp"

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
};

// The materials of `Shown::picture`, and of the blue cone, one of which shows at a time.
std::vector<std::string> rtcw_flame_pictures();
inline constexpr size_t kRtcwConePictures = 8;
size_t rtcw_cone_picture(int32_t now_ms);

void step_rtcw_flames(RtcwFlames& flames, std::span<const RtcwNozzle> nozzles,
                      const RtcwGlowEye& eye, int32_t now_ms, ge::core::Rng& dice,
                      const RtcwFlameSweep& sweep);

}  // namespace shooters_edge::client
