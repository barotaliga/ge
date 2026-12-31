// What Return to Castle Wolfenstein's single player guns do when they fire: each one's damage and
// how far its rounds stray, how steady the player holds it, where on a body a round counts double,
// and what an armoured body keeps out. Pure: the server (server/rtcw_game_arms.hpp) traces the
// rounds and server/rtcw_game_harm.hpp takes the health.
//
// UNITS. A stray is how far a round may end up aside, each way, at the end of its flight
// (`kRtcwShotReach` ahead of the eye). A shake is 0 (steady) to 1 (worst).
//
// ge:summary Return to Castle Wolfenstein's guns when they fire: damage, stray, the aim's shake,
// ge:summary headshots, armour, a scope's sway
// ge:keywords rtcw shots bullet damage spread stray aim shake headshot armor sway scope
// ge:keywords rtcw_sp_gun rtcw_sp_shake rtcw_sp_head
// ge:skill shooter classic
// ge:test tests/rtcw_shots_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace ge::classic {

inline constexpr float kRtcwShotReach = 8192;     // a round's flight; through a scope, twice it
inline constexpr float kRtcwKnifeReach = 48;      // a blade's
inline constexpr int32_t kRtcwBladeLuck = 5;      // a stab takes up to one less than this more
inline constexpr double kRtcwArmourShare = 0.66;  // of a blow, what armour takes
inline constexpr float kRtcwCastStray = 2048;     // the worst shot among the characters, sideways
inline constexpr float kRtcwCastStrayUp = 2560;   // and up or down
inline constexpr float kRtcwHeadHalf = 6;         // the head's box, each way from its middle
inline constexpr float kRtcwHeadReach = 64;       // how far past the body's box a round finds it
inline constexpr float kRtcwHeadRange = 1024;     // no headshot from further away
inline constexpr int32_t kRtcwHeadKills = 200;    // what a headshot that kills outright takes
inline constexpr int32_t kRtcwGibLine = -40;      // health at which a body is blown apart

struct RtcwGun {
  int32_t weapon = kRtcwWeaponNone;
  int32_t damage = 0;
  float stray = 0;
  bool scoped = false;  // the player's rounds go where the scope sways to, straying no further
};

// The gun's row; null for anything that fires no rounds.
const RtcwGun* rtcw_sp_gun(int32_t weapon);
// What one round takes: a character's own venom gun does half.
int32_t rtcw_sp_round_damage(const RtcwGun& gun, bool by_cast);

// How much of the gun's stray the player's rounds take, at an aim spread of `aim_spread` (0..255):
// no gun is held perfectly still. A character's follows from its accuracy (0..1).
float rtcw_sp_shake(int32_t weapon, int32_t aim_spread);
float rtcw_sp_cast_shake(float accuracy);

// The view through a scope as it sways at `now_ms`: more the less steady the aim.
ge::shooter::Vec3f rtcw_sp_sway(ge::shooter::Vec3f view, int32_t aim_spread, int32_t now_ms);

// A shot through a scope throws the view up, for `kRtcwRecoilMs`: how hard each scoped gun does it,
// and how far aside at most (nothing for any other).
struct RtcwRecoil {
  float up = 0, aside = 0;
};
inline constexpr int32_t kRtcwRecoilMs = 300;
RtcwRecoil rtcw_sp_recoil(int32_t weapon);
// What a move `since` ms after the shot adds to the view, in degrees (x is the pitch, up below 0):
// `aside` as this shot drew it, `up_dice` in 0..1 and `side_dice` in -1..1 as this move does.
ge::shooter::Vec3f rtcw_sp_recoil_step(RtcwRecoil shot, int32_t since, float up_dice,
                                       float side_dice);

// A round's place on the wire: whole units, each rounded back towards where it came from.
ge::shooter::Vec3f rtcw_shot_mark(ge::shooter::Vec3f at, ge::shooter::Vec3f from);

// Who shot whom with what (causes are `RtcwDeath`), as the rules below read it.
struct RtcwHit {
  RtcwCastCharacter target = RtcwCastCharacter::kNone;  // none: the player
  bool by_cast = false;
  int32_t cause = kRtcwDeathUnknown;
  int32_t skill = 0;
  bool through = false;       // the round went through another body first
  bool head_guarded = false;  // the target's head is armoured whole
  bool bare_head = false;     // an earlier headshot took the target's hat or helmet
};
// Whether a round may count as a headshot at all (the range and the place apart).
bool rtcw_sp_head_counts(const RtcwHit& hit);
// What a round that would take `take` takes when it struck the head, or the body.
int32_t rtcw_sp_head_take(const RtcwHit& hit, int32_t take);
int32_t rtcw_sp_body_take(const RtcwHit& hit, int32_t take);

// Of `damage`, what armour of `armour` points keeps out (and loses).
int32_t rtcw_armour_keeps(int32_t damage, int32_t armour);
// A blade does nothing to the armoured giants.
bool rtcw_sp_blade_proof(RtcwCastCharacter target);

}  // namespace ge::classic
