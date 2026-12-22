// THE FLAMETHROWER'S FIRE in a Return to Castle Wolfenstein level: a stream of licks of flame that
// leave a nozzle, slow down, swell and slide along what they meet.
//
//   RtcwFlames flames;                             // `flames.range` by the release
//   step_rtcw_flames(flames, nozzles, eye, now_ms, dice, sweep);
//   ... flames.shown (pictures turned to the eye), flames.ribbons (rtcw_ribbon_strip),
//   flames.lights
//
// - **A nozzle** is told every frame it burns or has its pilot flame, with the way it points. The
//   licks between two frames leave along the way it turned, so a sweep of the gun is one curve at
//   any frame rate.
// - **A lick** leaves at 950 units a second and loses that over a second, but while the holder
//   looks the same way the fire behind pushes it on. It swells from 1 unit to 140. On a wall it
//   turns along it and all but stops.
// - **Young** fire is a ribbon (the jet, and a blue cone at the nozzle); older fire is pictures of
//   its own, by age. Licks that would lie on one another join, and those that hide behind the last
//   one drawn are left out.
// - **The pilot flame** is a short blue cone that rises, with a faint blue light.
//
// ge:summary Flamethrower fire: licks that slow, swell and slide on walls; what of them shows
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_flames flamethrower fire stream jet lick
// ge:keywords pilot-flame nozzle flame-trap ribbon billboard client effect
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/client/rtcw_trails.hpp"

namespace shooters_edge::client {

struct RtcwNozzle {
  int32_t entity = 0;
  bool burns = false;  // the trigger is held; else its pilot flame
  std::array<float, 3> at{};
  std::array<float, 3> way{};     // where it points, one long
  std::array<float, 3> facing{};  // where its holder looks, one long
  float force = 1;                // of a gun's own
};

struct RtcwFlameMet {
  float part = 1;  // of the way; 1: nothing is met
  std::array<float, 3> normal{};
  bool stuck = false;  // it began inside something
  bool sky = false;    // what flies into it leaves no trace
};
using RtcwFlameSweep = std::function<RtcwFlameMet(const std::array<float, 3>& from,
                                                  const std::array<float, 3>& to, int32_t entity)>;

struct RtcwFlames {
  struct Lick {
    int32_t born_ms = 0, gone_ms = 0;
    std::array<float, 3> from{}, way{};  // where it was at `moved_ms`, and its way since
    int32_t moved_ms = 0;
    float speed = 0;
    int32_t slowed_ms = 0, pushed_ms = 0;
    float size = 1, most = 140;
    int32_t swelled_ms = 0;
    int32_t young_ms = 0;  // how long it is part of the jet
    float roll = 0;
    std::array<float, 3> facing{};
    std::array<float, 3> at{};  // now
    float age = 0;              // 0 .. 1 of its life, as far as it has moved
  };
  struct Stream {
    int32_t entity = 0;
    bool pilot = false, fed = false;  // `fed`: its nozzle still adds to it
    bool held = false;                // and burns in this frame
    RtcwNozzle last;
    std::vector<Lick> licks;  // the oldest first
  };
  struct Shown {
    std::array<std::array<float, 3>, 4> corners{};  // round from the lower left
    size_t picture = 0;                             // a row of `rtcw_flame_pictures`
  };
  float range = 1250;  // how far a gun's fire reaches
  int32_t now_ms = -1;
  std::vector<Stream> streams;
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
