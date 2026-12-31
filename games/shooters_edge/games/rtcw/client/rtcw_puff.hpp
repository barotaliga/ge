// PUFFS OF SMOKE AND FLAME in a Return to Castle Wolfenstein level: one flat picture turned to
// the eye, that grows, drifts and goes, as missiles, fires and blasts leave them.
//
//   RtcwPuffLook look;
//   if (rtcw_puff_look(puff, eye, now_ms, &look)) { ... look.corners, look.colour, look.picture }
//
// - **Smoke and flame** (RtcwPuffKind::kBlack, kFlame) play a run of pictures once over their
//   life, at full strength, and grow evenly from their first size to their last.
// - **Fire of blasts** (kFire, kBlue, kDim: a dimmer smoke) plays the same way. One that is wider
//   than high changes from tall to wide as it grows.
// - **Dye** is one picture that fades out evenly and grows from 8 units to 8 past its size.
// - **What a round throws up** (kHaze, kChip, kEarth, kSpray) is one picture that fades after a
//   while, falls as it is pulled, and is shown within 1024 units alone.
// - **Blood** (kGore) hangs where a body came apart; the walking dead give off dust (kGrave).
// - **What a level blows out** (kColumn, one of five pictures of kSoot, kDirty, kOil) holds its
//   strength for as long as its emitter says.
// - One the eye stands in is not shown: it would only cover the view.
//
// ge:summary Smoke and flame puffs: the picture of a moment, its corners to the eye, its fade
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_puff smoke flame dye billboard sprite particle
// ge:keywords animated-sprite puff explosion-sprite dirt-splash water-splash chip haze client
// ge:skill render
// ge:test tests/rtcw_trails_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"

namespace shooters_edge::client {

// In the order they are drawn: a later kind covers an earlier one.
enum class RtcwPuffKind : uint8_t {
  kFire,
  kBlack,
  kFlame,
  kBlue,
  kDim,
  kDye,
  kHaze,
  kChip,
  kEarth,
  kSpray,
  kGore,
  kGrave,
  kBreath,
  kColumn,
  kSoot,
  kDirty,
  kOil,
  kBubble,
};
inline constexpr size_t kRtcwPuffKinds = 18;

// What `cg_wolfparticles 0` leaves out: all but a breath, bubbles and what dyes the water
// behind a thing.
constexpr bool rtcw_is_particle(RtcwPuffKind kind) {
  return kind != RtcwPuffKind::kDye && kind != RtcwPuffKind::kBreath &&
         kind != RtcwPuffKind::kBubble;
}

struct RtcwPuff {
  RtcwPuffKind kind = RtcwPuffKind::kBlack;
  uint8_t colour[4] = {255, 255, 255, 255};  // the last its strength when it is new
  float at[3] = {}, drift[3] = {};           // units, units a second
  int32_t from_ms = 0, for_ms = 1;
  float size = 0, grown = 0;     // half its height, new and at its end
  float across = 0, spread = 0;  // half its width, the same; 0: as high as it is
  float turn = 0, spin = 0;      // about the line of sight: degrees, degrees a second
  float pull = 0;                // it falls this many units in its first second
  float gains[3] = {};           // it gains this way in its first second
  int32_t holds_ms = -1;         // its strength, this long before it fades; -1: as its kind does
  int32_t rises_ms = 0;          // dye alone: how long it comes up to its strength before it fades
  int32_t choice = 0;            // which of the pictures of a kind that keeps to one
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

// How it looks now; false: not at all. The corners go round from the lower left. What a round
// throws up is shown within `reach`.
bool rtcw_puff_look(const RtcwPuff& puff, const RtcwGlowEye& eye, int32_t now_ms, RtcwPuffLook* out,
                    float reach = 1024);

}  // namespace shooters_edge::client
