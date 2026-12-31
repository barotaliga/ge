// THE HANDS WITH ANOTHER GAME'S WEAPON (rtcw_worn_arms.hpp): the trigger's half of a step
// (rtcw_hands.hpp), which either release runs in place of its own once the hands are free. Drawing
// a weapon and putting it away are the release's own steps, in the worn weapon's own time where it
// has one.
//
// - **Its rounds** are the clip's and what is carried behind it, together: the clip's go first and
//   nothing is reloaded.
// - **It fires** in the water too, but not from a lean, as nothing here does. With a zoom up the
//   step is the release's own.
//
// ge:summary The trigger with another game's weapon worn: its clock, its rounds, its events
// ge:keywords rtcw classic-remix worn-hands trigger refire no-reload rtcw_worn_trigger
// ge:skill classic shooter
// ge:test tests/rtcw_worn_arms_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"

namespace ge::classic {

// What `weapon`'s shots may still take: its clip and the rounds carried for it.
int32_t rtcw_worn_rounds(const RtcwPlayerState& ps, int32_t weapon, RtcwRelease release);
// `rounds` of them gone.
void rtcw_worn_spend(RtcwPlayerState& ps, int32_t weapon, RtcwRelease release, int32_t rounds);
// `rounds` more for it, while all there are of them stay within `most`: in the weapon where none
// are carried beside it, else carried.
void rtcw_worn_carry(RtcwPlayerState& ps, int32_t weapon, RtcwRelease release, int32_t rounds,
                     int32_t most);

// A press made before the weapon is ready: Quake II's fires once it is, as in its own game; the
// others' is lost unless the button is still down then. Once a step, before the clocks.
void rtcw_worn_press(const RtcwWorn& worn, const RtcwPlayerState& ps, RtcwMoveKeep& keep,
                     int32_t buttons);

// How long `weapon` takes to come up (`raising`) or go down: `own`, the release's time, where no
// worn one of its own stands in its place.
int32_t rtcw_worn_change_ms(const RtcwWorn* worn, int32_t weapon, bool raising, int32_t own);

// `arm` in free hands: fired when the button is down. A held fire run (`RtcwWornArm::run`) takes a
// step instead, to its end whatever the button does; its shot events carry the step's rounds.
void rtcw_worn_trigger(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                       const RtcwMoveRules& rules, const RtcwBodyAnim& anim,
                       const RtcwWornArm& arm);

}  // namespace ge::classic
