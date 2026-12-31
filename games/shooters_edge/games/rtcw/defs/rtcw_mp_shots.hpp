// What Return to Castle Wolfenstein's multiplayer guns do when they fire: each one's damage and
// stray, how steady it is held, and what a head struck adds. Pure: server/rtcw_match_arms.hpp
// traces the rounds and server/rtcw_match_harm.hpp takes the health. Units as in rtcw_shots.hpp.
//
// ge:summary Return to Castle Wolfenstein's multiplayer guns: damage, stray, headshots, knife
// ge:keywords rtcw multiplayer shots bullet damage spread stray headshot backstab knife scope
// ge:keywords rtcw_mp_gun rtcw_mp_shake rtcw_mp_head_take
// ge:skill shooter classic
// ge:test tests/rtcw_mp_shots_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"

namespace ge::classic {

// Multiplayer's own numbers for what killed a player, where single player's differ.
inline constexpr int32_t kRtcwMpDeathKnife = 12, kRtcwMpDeathKnifeBehind = 14,
                         kRtcwMpDeathVenom = 32, kRtcwMpDeathAirstrike = 46, kRtcwMpDeathWater = 50,
                         kRtcwMpDeathSlime = 51, kRtcwMpDeathLava = 52, kRtcwMpDeathCrush = 53,
                         kRtcwMpDeathFalling = 55, kRtcwMpDeathSuicide = 56,
                         kRtcwMpDeathTriggerHurt = 58;
// Nobody's doing (water, a fall, the map), though the game may name the dead man himself.
constexpr bool rtcw_mp_mishap(int32_t cause) {
  return (cause >= kRtcwMpDeathWater && cause <= kRtcwMpDeathFalling) ||
         cause == kRtcwMpDeathTriggerHurt;
}

// Health: at or under the first a body comes apart, under the second it waits at once.
inline constexpr int32_t kRtcwMpGibLine = -175, kRtcwMpLimboLine = -150;
// More than this in one blow comes apart whatever struck it.
inline constexpr int32_t kRtcwMpMostWhole = 190;

// The gun's row, by its multiplayer number; null for anything that fires no rounds. Its `scoped`
// rounds stray no further than the scope sways, and fly twice as far.
const RtcwGun* rtcw_mp_gun(int32_t weapon);
// What the weapon throws or launches; null when it does neither.
const RtcwCharge* rtcw_mp_charge(int32_t weapon);
// A blast its own maker is lifted by only a quarter as far.
bool rtcw_mp_leaps(int32_t cause);
// How much of the gun's stray a round takes at an aim spread of `aim_spread` (0..255).
float rtcw_mp_shake(const RtcwGun& gun, int32_t aim_spread, bool in_air);
// Whether a round by `cause` finds heads, and what one that would take `take` takes there.
bool rtcw_mp_finds_heads(int32_t cause);
int32_t rtcw_mp_head_take(int32_t take);
// What the blade takes: `luck` is 0..4, and a victim whose back is turned loses a life.
int32_t rtcw_mp_knife_damage(bool from_behind, int32_t luck);
// The middle of the head's box, from the body's, of one who looks along `view`.
ge::shooter::Vec3f rtcw_mp_head_at(ge::shooter::Vec3f view, float eye_height);

// What a move `since` ms (to `kRtcwRecoilMs`) after a shot through the scope adds to the view, as
// `rtcw_sp_recoil_step` has it: `aside` is the shot's own, -0.5..0.5.
ge::shooter::Vec3f rtcw_mp_recoil_step(float aside, int32_t since, float up_dice, float side_dice);

}  // namespace ge::classic
