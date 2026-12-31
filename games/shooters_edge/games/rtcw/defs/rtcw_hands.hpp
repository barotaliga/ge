// RETURN TO CASTLE WOLFENSTEIN'S WEAPON IN THE HANDS: what one step of a player's move does with
// the weapon held, apart from where the body goes. The move runs it once a step, after the body
// has moved (rtcw_move.hpp), and the aim's spread once after every step of a command.
//
// - **The hands' states** (`RtcwHands`): ready, raising, dropping, firing, reloading, and the two
//   halves of a reload that waits on a weapon change (single player: a scope dropped to reload
//   the rifle under it). A state lasts while `weapon_time` (and a shot's `weapon_delay`) runs.
// - **A step**: nothing while the player is newly spawned, a spectator, or at a mounted gun; a
//   dead player's hands are empty. Otherwise the weapons cool, the holdable item in the command
//   is used once a press, a held grenade's fuse burns (dynamite's counts up and goes off past 8
//   seconds; a grenade's counts down and kills its holder at 0), a shot's delay runs out, the
//   wait runs down, a change of weapon is begun or finished, a reload is begun or finished, and
//   then, with the button down and nothing in the way (zoomed, leaning, under water), the weapon
//   fires: its ammunition spent, its heat raised, its events and the first-person animation
//   chosen, the spread kicked, the next shot's wait set (doubled when one of two pistols is dry,
//   2 s when it overheats, shortened by haste).
// - **The aim's spread** (`aim_spread`, 0..255) grows with how fast the view turns (a scope's with
//   how fast the player moves too) by each weapon's own handling, and falls back by itself.
// - **Animations**: the hands' own animation (`weapon_anim`, its top bit flipped at each start) is
//   set here; the body's (raise, drop, fire, reload) is asked of the caller's `RtcwBodyAnim`,
//   which a player with no animation script leaves alone.
//
// Each release keeps its own weapons' numbers and its own rules for them, so each has its own
// step (rtcw_hands_sp.cpp, rtcw_hands_mp.cpp); `rtcw_hands_step` runs the one the rules' release
// names. Multiplayer's differs in more than numbers: a grenade held too long is thrown, not
// dropped; a player's own setting says whether the machine guns and pistols reload by
// themselves; a lean stops a reload; a zoomed rifle's trigger fires the binoculars' marker; a
// mounted gun fires from the step itself; the class weapons wait on their charges; the dead
// keep their weapon.
//
// ge:summary Return to Castle Wolfenstein's weapon in the hands, both releases: switching,
// ge:summary reloading, firing, heat, grenades, held items and the aim's spread, a step at a time
// ge:keywords rtcw hands weapon-step weapon-state reload fire heat overheat grenade-fuse dynamite
// ge:keywords akimbo aim-spread holdable weapon-anim rtcw_hands_step rtcw_aim_spread
// ge:skill shooter classic
// ge:test tests/rtcw_hands_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"

namespace ge::classic {

// The hands' states, single player's numbers (`RtcwPlayerState::weapon_state`).
enum RtcwSpHands : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwSpHandsReady = 0,
  kRtcwSpHandsRaising,
  kRtcwSpHandsRaisingToReload,
  kRtcwSpHandsDropping,
  kRtcwSpHandsDroppingToReload,
  kRtcwSpHandsReadying,
  kRtcwSpHandsRelaxing,
  kRtcwSpHandsVenomRest,
  kRtcwSpHandsFiring,
  kRtcwSpHandsFiringAlt,
  kRtcwSpHandsWaiting,
  kRtcwSpHandsReloading,
};

// The hands' states, multiplayer's numbers.
enum RtcwMpHands : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwMpHandsReady = 0,
  kRtcwMpHandsRaising,
  kRtcwMpHandsDropping,
  kRtcwMpHandsReadying,
  kRtcwMpHandsRelaxing,
  kRtcwMpHandsVenomRest,
  kRtcwMpHandsFiring,
  kRtcwMpHandsFiringAlt,
  kRtcwMpHandsReloading,
};

// The hands' own animations (`weapon_anim` below its toggle bit).
enum RtcwHandsAnim : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwHandsIdle1 = 0,
  kRtcwHandsIdle2,
  kRtcwHandsAttack1,
  kRtcwHandsAttack2,
  kRtcwHandsAttackLast,  // the shot that empties the clip
  kRtcwHandsDrop,
  kRtcwHandsRaise,
  kRtcwHandsReload1,
  kRtcwHandsReload2,
  kRtcwHandsReload3,
  kRtcwHandsAltFrom,  // leaving a weapon's other mode
  kRtcwHandsAltTo,
};

// The body's animation events the hands ask for, by the animation script's numbers.
inline constexpr int32_t kRtcwBodyFire = 2, kRtcwBodyDropWeapon = 6, kRtcwBodyRaiseWeapon = 7,
                         kRtcwBodyReload = 10;

// Single player's events the hands make.
inline constexpr int32_t kRtcwSpEventNoItem = 33, kRtcwSpEventNoAmmo = 34,
                         kRtcwSpEventEmptyClip = 35, kRtcwSpEventFillClip = 36,
                         kRtcwSpEventOverheat = 37, kRtcwSpEventChangeWeapon = 38,
                         kRtcwSpEventFire = 39, kRtcwSpEventFireLeft = 40,
                         kRtcwSpEventFireLast = 41, kRtcwSpEventNoFireUnderwater = 43,
                         kRtcwSpEventGrenadeSuicide = 46, kRtcwSpEventUseItem0 = 47;

// Multiplayer's events the hands make.
inline constexpr int32_t kRtcwMpEventNoItem = 33, kRtcwMpEventNoAmmo = 34,
                         kRtcwMpEventEmptyClip = 35, kRtcwMpEventFillClip = 36,
                         kRtcwMpEventOverheat = 38, kRtcwMpEventChangeWeapon = 39,
                         kRtcwMpEventFire = 40, kRtcwMpEventFireLast = 42,
                         kRtcwMpEventNoFireUnderwater = 44, kRtcwMpEventFireMountedGun = 45,
                         kRtcwMpEventUseItem0 = 46, kRtcwMpEventSpinUp = 103;

// One step of the hands: `msec` long, with the water `water_level` deep about the player.
void rtcw_hands_step_sp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                        const RtcwMoveRules& rules, const RtcwBodyAnim& anim, int32_t msec,
                        int32_t water_level);
void rtcw_hands_step_mp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                        const RtcwMoveRules& rules, const RtcwBodyAnim& anim, int32_t msec,
                        int32_t water_level);
// The aim's spread after a command's steps.
void rtcw_aim_spread_sp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m);
void rtcw_aim_spread_mp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m);

inline void rtcw_hands_step(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                            const RtcwMoveRules& rules, const RtcwBodyAnim& anim, int32_t msec,
                            int32_t water_level) {
  // The Time Accel: what the hands wait for comes in half the time; a lit fuse burns as ever.
  if (ps.stats[kRtcwStatTech] == kRtcwTechAccel)
    for (int32_t* waits : {&ps.weapon_time, &ps.weapon_delay})
      if (*waits > 0) *waits = std::max(*waits - msec, 1);
  if (rules.release == RtcwRelease::kMulti)
    rtcw_hands_step_mp(ps, keep, m, rules, anim, msec, water_level);
  else
    rtcw_hands_step_sp(ps, keep, m, rules, anim, msec, water_level);
}
inline void rtcw_aim_spread(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                            const RtcwMoveRules& rules) {
  if (rules.release == RtcwRelease::kMulti)
    rtcw_aim_spread_mp(ps, keep, m);
  else
    rtcw_aim_spread_sp(ps, keep, m);
}

// What the weapon in the hands has left to fire: its clip (single player's pair of colts: the
// hand whose turn it is), or its reserve when the server has weapons fire from it.
// From one shot of the player's to the next while the trigger is held, ms (single player).
int32_t rtcw_gap_after_shot_sp(int32_t weapon);
// The aim spread (0..255) each shot finds while the trigger is held on something that stands
// still: whole when the shots spoil the aim faster than it settles, else none.
int32_t rtcw_held_aim_spread_sp(int32_t weapon);
inline constexpr int32_t kRtcwGrenadeLitMs = 4000;  // a grenade's fuse, from its pin's going
int32_t rtcw_left_to_fire_sp(const RtcwPlayerState& ps, bool no_weapon_clips);
int32_t rtcw_left_to_fire_mp(const RtcwPlayerState& ps, bool no_weapon_clips);
inline int32_t rtcw_left_to_fire(const RtcwPlayerState& ps, const RtcwMove& m,
                                 const RtcwMoveRules& rules) {
  if (rtcw_worn_arm(m.worn, ps.weapon) != nullptr)
    return rtcw_worn_rounds(ps, ps.weapon, rules.release);
  return rules.release == RtcwRelease::kMulti ? rtcw_left_to_fire_mp(ps, m.no_weapon_clips)
                                              : rtcw_left_to_fire_sp(ps, m.no_weapon_clips);
}

// An event added to the player's own (the four most recent kept).
inline void rtcw_add_event(RtcwPlayerState& ps, int32_t event, int32_t parm = 0) {
  ps.events[ps.event_sequence & (kRtcwMaxEvents - 1)] = event;
  ps.event_parms[ps.event_sequence & (kRtcwMaxEvents - 1)] = parm;
  ++ps.event_sequence;
}

}  // namespace ge::classic
