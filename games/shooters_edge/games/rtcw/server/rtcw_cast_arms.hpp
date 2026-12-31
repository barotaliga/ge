// THE WEAPON A SINGLE PLAYER CHARACTER FIGHTS WITH: how far each of its weapons reaches it, which
// it may use now, which it chooses, and how its rounds are kept up. Pure: over its player state
// and what is known of its enemy.
//
// - **Its reach** (`rtcw_cast_arms_range`): 3000 units, but 8000 for the rifles and the rocket,
//   800 for a grenade, 670 for the tesla (2000 for a super soldier with no rocket), 575 for the
//   flamethrower; a monster's attacks by its character's row.
// - **Loaded** (`rtcw_cast_arms_loaded`): a shot's rounds in the clip or in the reserve.
// - **Usable** (`rtcw_cast_arms_usable`): a special attack waits after its last use and may want
//   its enemy near, far or in sight; a grenade waits 5 s, wants an enemy past 200 and a throw
//   that is safe. Every other weapon is always usable.
// - **The choice** (`rtcw_cast_arms_choose`): kept while a weapon is changing hands. A weapon its
//   script chose stays while loaded and usable; else, of the weapons it holds that are both, one
//   that reaches the enemy comes first, then the one it wants most (the flamethrower most, the
//   gauntlet least), then the later number. Grenades are never chosen so, and a monster attack
//   that is a move of its own only when `special` lets it be.
// - **Rounds**: a character starts with what it is given (`rtcw_cast_arms_give`), 999 for every
//   weapon but its grenades; each frame (`rtcw_cast_arms_stock`) a reserve over 800 goes back to
//   999, so it never runs dry, and a monster attack's is always full.
//
// ge:summary Return to Castle Wolfenstein's character weapons: reach, readiness, choice and rounds
// ge:keywords rtcw cast weapon-choice weapon-range usable loaded ammo refill monster-attack special
// ge:keywords rtcw_cast_arms_choose
// ge:skill shooter
// ge:test tests/rtcw_cast_arms_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kRtcwEndlessAmmo = 999;

// What a character keeps of its weapons between frames.
struct RtcwArms {
  int32_t weapon = 0;      // the one it chose (0: none); its hands change to it
  bool by_script = false;  // its script chose it
  int32_t last_fired_at = 0;
  std::array<int32_t, ge::classic::kRtcwWeaponCount> fired_at{};  // ms, 0 never
};

// What it knows as it chooses.
struct RtcwArmsNow {
  int32_t now = 0;
  ge::classic::RtcwCastCharacter character = ge::classic::RtcwCastCharacter::kNone;
  float enemy_away = -1;        // to its enemy's origin; negative: no enemy
  float enemy_half = 0;         // the enemy's box from its origin to its side
  int32_t enemy_missed_at = 0;  // when a look last missed the enemy
  bool pursuing = false;        // it moves over its bot map
  bool enemy_clear = true;      // a trace of its body reaches the enemy
  bool throw_safe = false;      // a grenade thrown now would not come back at its friends
};

bool rtcw_cast_holds(const ge::classic::RtcwPlayerState& ps, int32_t weapon);
// Whether `weapon` is a thrown grenade (not dynamite), or one of a monster's attacks.
bool rtcw_cast_grenade(int32_t weapon);
bool rtcw_cast_monster_attack(int32_t weapon);
// The move of its own a character's weapon is (kNone: it is fired as any other).
ge::classic::RtcwCastAttack rtcw_cast_attack_of(ge::classic::RtcwCastCharacter character,
                                                int32_t weapon);

float rtcw_cast_arms_range(const RtcwArms& arms, const ge::classic::RtcwPlayerState& ps,
                           const RtcwArmsNow& now, int32_t weapon);
bool rtcw_cast_arms_loaded(const ge::classic::RtcwPlayerState& ps, int32_t weapon);
bool rtcw_cast_arms_usable(const RtcwArms& arms, const RtcwArmsNow& now, int32_t weapon);
// Chooses `arms.weapon` (a character holding nothing at all empties its hands in `ps` too).
void rtcw_cast_arms_choose(RtcwArms& arms, ge::classic::RtcwPlayerState& ps, const RtcwArmsNow& now,
                           bool special);

// Moves rounds from `weapon`'s reserve to its clip; an endless reserve is not spent.
void rtcw_cast_arms_fill(ge::classic::RtcwPlayerState& ps, int32_t weapon);
// The rounds a character starts with, clips full.
void rtcw_cast_arms_give(ge::classic::RtcwPlayerState& ps, const RtcwCastSetup& setup);
// A frame's refill.
void rtcw_cast_arms_stock(ge::classic::RtcwPlayerState& ps);

}  // namespace shooters_edge::server
