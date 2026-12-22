// PUFFS OF SMOKE AND FLAME in a Return to Castle Wolfenstein level: one flat picture turned to
// the eye, that grows, drifts and goes, as missiles, fires and blasts leave them.
//
//   RtcwPuffLook look;
//   if (rtcw_puff_look(puff, eye, now_ms, &look)) { ... look.corners, look.colour, look.picture }
//
// - **Smoke and flame** (RtcwPuffKind::kBlack, kFlame) play a run of pictures once over their
//   life, at full strength, and grow evenly from their first size to their last.
// - **Dye** is one picture that fades out evenly and grows from 8 units to 8 past its size.
// - One the eye stands in is not shown: it would only cover the view.
//
// ge:summary Smoke and flame puffs: the picture of a moment, its corners to the eye, its fade
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_puff smoke flame dye billboard sprite particle
// ge:keywords animated-sprite puff client
// ge:skill render
// ge:test tests/rtcw_trails_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/rtcw/client/rtcw_glow.hpp"

namespace shooters_edge::client {

enum class RtcwPuffKind : uint8_t { kBlack, kFlame, kDye };

struct RtcwPuff {
  RtcwPuffKind kind = RtcwPuffKind::kBlack;
  uint8_t colour[4] = {255, 255, 255, 255};  // the last its strength when it is new
  float at[3] = {}, drift[3] = {};           // units, units a second
  int32_t from_ms = 0, for_ms = 1;
  float size = 0, grown = 0;  // half its side, new and at its end
  float turn = 0;             // about the line of sight, degrees
};

struct RtcwPuffLook {
  size_t picture = 0;  // a row of `rtcw_puff_pictures`
  float corners[4][3] = {};
  uint8_t colour[4] = {};
};

// The materials' names, every kind's in turn.
std::vector<std::string> rtcw_puff_pictures();

inline bool rtcw_puff_over(const RtcwPuff& puff, int32_t now_ms) {
  return now_ms > puff.from_ms + puff.for_ms;
}

// How it looks now; false: not at all. The corners go round from the lower left.
bool rtcw_puff_look(const RtcwPuff& puff, const RtcwGlowEye& eye, int32_t now_ms,
                    RtcwPuffLook* out);

}  // namespace shooters_edge::client
