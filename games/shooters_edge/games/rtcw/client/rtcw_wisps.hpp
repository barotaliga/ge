// THE WISPS THAT RISE FROM A BODY in a Return to Castle Wolfenstein level: the smoke of a barrel
// that has just fired, of a cigarette, and breath in the cold.
//
//   step_rtcw_wisps(wisps, bodies, trails, now_ms, dice);   // once a frame, before the puffs are
//   drawn
//
// - **By the clock.** Smoke leaves its source every so many milliseconds, whatever the frame rate.
// - **Barrels.** The sten and the rotary gun smoke for a tenth of a second after each shot, and a
//   viewer's own that overheated for three seconds, thinner and thinner; a rocket's tube for one.
// - **What burnt in a match** smokes for as long as it is told to: a broken gun light grey and
// thin,
//   a barrel black and thick, both along the match's wind.
// - **Breath** leaves the mouth every three or four seconds, but never under water or from the dead
//   (whoever tells a body says so by `mouth`).
// - The caller gives each body's places as it is posed this frame; the wisps go among the trails'
//   puffs and end by themselves.
//
// ge:summary Smoke off hot barrels and cigarettes, and breath in the cold
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_wisps smoke barrel cigarette breath puff
// ge:keywords broken-gun burnt-barrel wind overheat panzerfaust sten venom
// ge:skill render
// ge:test tests/rtcw_wisps_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"

namespace shooters_edge::client {

// How a weapon's barrel smokes.
enum class RtcwBarrel : uint8_t { kCold, kSmokes, kSwirls, kTube };

struct RtcwWispBody {
  using Spot = std::optional<std::array<float, 3>>;
  int32_t entity = 0;
  RtcwBarrel barrel = RtcwBarrel::kCold;
  std::array<float, 3> muzzle{};
  int32_t shot_ms = -1, hot_ms = -1;  // its last shot, and when it last overheated; -1: never
  Spot cigarette = {};
  Spot steam = {};                 // a hot meal, or a wreck
  Spot broken = {}, charred = {};  // a match's broken gun; its burnt barrel, or the lid off one
  Spot mouth = {};                 // that breathes
  std::array<float, 3> breath{};   // the way it goes, units a second
};

struct RtcwWisps {
  int32_t now_ms = -1;
  std::unordered_map<int32_t, int32_t> breath_ms;  // by entity: when it next breathes out
};

void step_rtcw_wisps(RtcwWisps& wisps, std::span<const RtcwWispBody> bodies, RtcwTrails& trails,
                     int32_t now_ms, ge::core::Rng& dice);

}  // namespace shooters_edge::client
