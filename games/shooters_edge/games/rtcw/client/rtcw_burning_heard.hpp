// HOW A BURNING BODY SOUNDS in Return to Castle Wolfenstein, as hums the playback goes on with
// (rtcw_effect_told.hpp): it crackles, faintly in the campaign, and its flames blow the louder the
// flatter they lie as it runs, or burn low while it stands: one hum, whichever of the two is
// louder. The viewer's own burn about their ears.
//
//   rtcw_burning_heard(body, release, &hums);      // each frame, while it is alight
//   rtcw_piece_heard(piece, release, &hums);       // a piece of one that burns: fainter, and less
//                                                  // as it burns down
//
// ge:summary What a body on fire sounds like, standing or running, as hums told to the playback
// ge:keywords rtcw return-to-castle-wolfenstein fire crackle burning-body on-fire loop hum
// ge:keywords rtcw_burning_heard rtcw_piece_heard burning-gibs client
// ge:skill audio render
// ge:test tests/rtcw_burning_heard_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

struct RtcwBurning {
  int32_t entity = 0;
  std::array<float, 3> at{};
  float upright = 1;  // how straight up its flames go, 0 .. 1: low as it runs
  bool viewer = false;
};

void rtcw_burning_heard(const RtcwBurning& body, ge::classic::RtcwRelease release,
                        std::vector<RtcwEffectHum>* out);

struct RtcwBurningPiece {
  int32_t number = 0;  // no other piece's
  std::array<float, 3> at{};
  float strength = 1;  // of its flames
  bool flies = false;
};

void rtcw_piece_heard(const RtcwBurningPiece& piece, ge::classic::RtcwRelease release,
                      std::vector<RtcwEffectHum>* out);

}  // namespace shooters_edge::client
