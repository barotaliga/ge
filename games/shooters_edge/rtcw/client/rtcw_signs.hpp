// THE SIGN OVER A PLAYER'S HEAD: a small picture turned to the eye that says something of him. One
// at a time, the first of these that holds:
//
// - his machine has not been heard from for a while: for all to see;
// - he was just helped up and cannot be hurt: for all to see, a few seconds;
// - he lies waiting for help, and the one who looks is a medic of his side, alive;
// - he called something out: for his side, the sign the call names, as long as the call says;
// - he is typing or in a menu: for his side.
//
//   const RtcwSign sign = rtcw_sign_over(player, looking, now);    // picture null: none
//
// Whoever carries a side's documents has the mark of them there besides, for all others to see
// (`rtcw_documents_over`): larger, and lower over one who crouches.
//
// The campaign shows the first alone. The viewer's own sign is seen only in a mirror.
//
// ge:summary Which small picture hangs over a player's head: calling, typing, protected, in need
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_signs head-icon voice-icon talk-balloon
// ge:keywords stolen-documents flag-carrier treasure
// ge:keywords connection-lost medic revive shield multiplayer client
// ge:skill render shooter
// ge:test tests/rtcw_signs_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "shooters_edge/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

// The one who looks.
struct RtcwSignEye {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kMulti;
  int32_t side = 0, play_as = 0, health = 0;
};

// What a player called out last.
struct RtcwSignCall {
  int32_t until_ms = 0;
  const char* picture = nullptr;
};

struct RtcwSign {
  int32_t entity = 0;
  const char* picture = nullptr;  // null: none
  float lift = 0;                 // over his middle
  float half = 0;                 // its half height; 0: a sign's own
};

// The pictures it may name, but for those of calls.
inline constexpr std::array<const char*, 4> kRtcwSignPictures = {
    "disconnected", "sprites/shield", "sprites/medic_revive", "sprites/balloon3"};

RtcwSign rtcw_sign_over(const ge::classic::RtcwEntityState& player, int32_t side,
                        const RtcwSignCall& call, const RtcwSignEye& looking, int32_t now_ms);

// The mark's material, spelt as the game's packs spell it.
inline constexpr const char* kRtcwDocuments = R"(models\multiplayer\treasure\treasure)";
RtcwSign rtcw_documents_over(int32_t entity, bool crouches);

// Its corners about `at`, his middle, from the upper left round by the lower left.
void rtcw_sign_corners(const RtcwSign& sign, const float (&at)[3], const RtcwGlowEye& eye,
                       ge::classic::RtcwRelease release, float (&out)[4][3]);

}  // namespace shooters_edge::client
