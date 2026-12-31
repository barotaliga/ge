// WHAT A GUN THROWS OUT AS IT FIRES: a round's case leaves the right side of whoever fired, up and
// away, bounces and lies for a second or so; a panzerfaust's tube, a rocket gone, is dropped to the
// side and lies smoking for ten. Out of the viewer's own gun a smaller case leaves the gun itself.
//
//   spend_rtcw_cases(hits, trails, shots, wet, now_ms, dice);  // each frame, after the hits' step
//
// They are pieces of the hits (rtcw_hits.hpp), which moves and draws them.
//
// ge:summary Spent cases and the panzerfaust's smoking tube, thrown by whoever fires
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_spent brass shell-casing eject spent-case
// ge:keywords cg_brass panzerfaust tube client
// ge:skill render
// ge:test tests/rtcw_spent_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"

namespace shooters_edge::client {

// Somebody who fired on this frame.
struct RtcwShooter {
  RtcwSpent throws = RtcwSpent::kCase;
  bool mounted = false;  // at a gun on its stand
  float at[3] = {}, angles[3] = {};
  std::optional<std::array<float, 3>> breech = {};  // the viewer's own gun: where cases leave it
};

// What `shooters` throw out, and the smoke of the tubes that lie about.
void spend_rtcw_cases(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwShooter> shooters,
                      const std::function<bool(const float (&at)[3])>& wet, int32_t now_ms,
                      ge::core::Rng& dice);

}  // namespace shooters_edge::client
