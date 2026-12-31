// SNOW AND BUBBLES that a Return to Castle Wolfenstein level asks for: columns of flakes that fall
// from a height to the ground, or of bubbles that rise to the surface, round and round.
//
//   scene.columns                                        // rtcw_column of each of the level's
//   texts step_rtcw_snow(snow, scene.columns, now_ms, dice); for (const RtcwSnow::Flake& f :
//   snow.flakes) if (rtcw_flake_look(f, eye, &look)) ...
//
// - A flake falls 50 units a second, one of a stirred column 65 and astray as it falls: a new way
//   each time round, so the snow wanders off from where it began.
// - Bubbles rise as fast and hardly stray. Neither is shown past 1024 units.
//
// ge:summary Columns of snow and bubbles of a Wolfenstein level, stepped and shown to the eye
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_snow snow snowflake bubble weather misc_snow
// ge:keywords misc_bubbles particle-area client
// ge:skill render
// ge:test tests/rtcw_snow_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_puff.hpp"

namespace shooters_edge::client {

struct RtcwColumn {
  bool bubbles = false, stirred = false;
  float half = 0;            // as wide each way
  float at[3] = {}, to = 0;  // where they come from, and the height they go to
  int32_t count = 0;         // 0: no column
  bool operator==(const RtcwColumn&) const = default;
};

// A column off the level's text for it: its kind, its two ends, how many, stirred or not.
RtcwColumn rtcw_column(const std::string& text);

struct RtcwSnow {
  struct Flake {
    float at[3] = {}, rate[3] = {};
    float half = 1;
    size_t column = 0;
    bool bubble = false;
  };
  std::vector<RtcwColumn> columns;
  std::vector<Flake> flakes;
  int32_t now_ms = -1;
};

void step_rtcw_snow(RtcwSnow& snow, std::span<const RtcwColumn> columns, int32_t now_ms,
                    ge::core::Rng& dice);

// False: not seen from there. Its picture is left to the caller.
bool rtcw_flake_look(const RtcwSnow::Flake& flake, const RtcwGlowEye& eye, RtcwPuffLook* out,
                     float reach = 1024);

}  // namespace shooters_edge::client
