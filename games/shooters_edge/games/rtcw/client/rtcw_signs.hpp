// THE SIGN OVER A PLAYER'S HEAD: a small picture turned to the eye that says something of him. One
// at a time, chosen and hung by the rules every game's signs go by (shooter/signs.hpp). This file
// holds the game's part:
//
// - WHAT IS SO of a player (`rtcw_sign_marks`), as the shared bits: not heard from for a while;
// just
//   helped up and not to be hurt, a few seconds; waiting for help, for a living medic to see;
//   calling something out, as long as the call says; typing or in a menu.
// - WHO SEES WHICH (`kRtcwSignRules`): the first two are for all, the others for his side. The
//   campaign shows the first alone.
// - THE PICTURES and how high each hangs (`kRtcwSigns`). They do not come down as he crouches.
//
//   const RtcwSign sign = rtcw_sign_over(player, side, call, looking, now);   // picture null: none
//
// Whoever carries a side's documents has the mark of them there besides, for all others to see
// (`kRtcwDocumentsMark`): larger, and lower over one who crouches. A sign does not make room for
// it.
//
// The viewer's own sign is seen only in a mirror.
//
// ge:summary Which small picture hangs over a player's head: calling, typing, protected, in need
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_signs head-icon voice-icon talk-balloon
// ge:keywords stolen-documents flag-carrier treasure carrier-mark
// ge:keywords connection-lost medic revive shield multiplayer client
// ge:skill render shooter
// ge:test tests/rtcw_signs_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "shooter/signs.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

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

// A picture and how it hangs: over the height `top` of a box, both over the body's middle.
struct RtcwSign {
  int32_t entity = 0;
  const char* picture = nullptr;  // null: none
  float top = ge::classic::kRtcwBoxHigh;
  sh::SignShape shape;

  constexpr float lift() const { return sh::sign_lift(top, shape); }
};

// The pictures by number: a call names its own.
enum RtcwSignPicture : uint8_t {
  kRtcwSignUnheard,
  kRtcwSignShield,
  kRtcwSignRevive,
  kRtcwSignTyping,
  kRtcwSignCalls,
  kRtcwSignDocuments,
  kRtcwSignPictures
};

// A shape whose middle is `over` the height it hangs from.
constexpr sh::SignShape rtcw_sign_shape(float over, float radius) {
  return {.radius = radius, .gap = over - radius};
}
inline constexpr float kRtcwSignHalf = 6.66F, kRtcwLoneSignHalf = 10;  // a match's, the campaign's
inline constexpr float kRtcwSignLyingTop = 0;                          // the box of one who lies

// The documents' material is spelt as the game's packs spell it.
inline constexpr std::array<RtcwSign, kRtcwSignPictures> kRtcwSigns = {{
    {.picture = "disconnected", .shape = rtcw_sign_shape(0, kRtcwSignHalf)},
    {.picture = "sprites/shield", .shape = rtcw_sign_shape(8, kRtcwSignHalf)},
    {.picture = "sprites/medic_revive",
     .top = kRtcwSignLyingTop,
     .shape = rtcw_sign_shape(8, kRtcwSignHalf)},
    {.picture = "sprites/balloon3", .shape = rtcw_sign_shape(0, kRtcwSignHalf)},
    {.shape = rtcw_sign_shape(8, kRtcwSignHalf)},
    {.picture = R"(models\multiplayer\treasure\treasure)", .shape = rtcw_sign_shape(8, 18.6F)},
}};

inline constexpr std::array<sh::SignRule, 5> kRtcwSignRules = {{
    {sh::kSignQuiet, kRtcwSignUnheard},
    {sh::kSignGuarded, kRtcwSignShield},
    {sh::kSignWaiting, kRtcwSignRevive, sh::SignSeen::side},
    {sh::kSignCall, kRtcwSignCalls, sh::SignSeen::side},
    {sh::kSignTyping, kRtcwSignTyping, sh::SignSeen::side},
}};

// Over whoever carries either side's documents in a match.
inline constexpr CarrierMark kRtcwDocumentsMark = {
    .effect = 1 << ge::classic::kRtcwMpPowerRedflag | 1 << ge::classic::kRtcwMpPowerBlueflag,
    .picture = kRtcwSignDocuments,
    .shape = kRtcwSigns[kRtcwSignDocuments].shape};

uint32_t rtcw_sign_marks(const ge::classic::RtcwEntityState& player, const RtcwSignCall& call,
                         const RtcwSignEye& looking, int32_t now_ms);

RtcwSign rtcw_sign_over(const ge::classic::RtcwEntityState& player, int32_t side,
                        const RtcwSignCall& call, const RtcwSignEye& looking, int32_t now_ms);

RtcwSign rtcw_documents_over(int32_t entity, bool crouches);

// Its corners about `at`, the body's middle, from the upper left round by the lower left.
void rtcw_sign_corners(const RtcwSign& sign, const float (&at)[3], const RtcwGlowEye& eye,
                       float (&out)[4][3]);

}  // namespace shooters_edge::client
