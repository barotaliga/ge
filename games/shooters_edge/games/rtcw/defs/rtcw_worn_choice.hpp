// WHICH OF ANOTHER GAME'S WEAPONS TO FIGHT WITH, AND WHERE TO AIM IT: for the bots of a match and
// of the campaign where one is worn (`sv_wear`, rtcw_worn_arms.hpp). A weapon is judged by its own
// numbers alone, so a game worn needs no table of ranges.
//
//   const int32_t gun = rtcw_worn_best(*worn, release, ps, away);        // 0: none has a round
//   const RtcwWornArm& arm = *rtcw_worn_arm(worn, gun);
//   look_at(rtcw_worn_aim(arm, eye, middle, its_speed));
//   if (rtcw_worn_reaches(arm, away)) fire();
//
// - **What it is worth** (`rtcw_worn_worth`): the harm it does a second to a body `away` units off
//   that moves as people do. What strays past the body, what the body has left before a missile is
//   there, and what lies past its reach count for nothing; a shot counts for no more than a whole
//   body can take.
// - **A blast is no use close by**: within its reach of the shooter it is worth next to nothing.
// - **He keeps what is in his hands** unless another is clearly better: changing takes its time.
// - **He goes nearer** (`rtcw_worn_nearer`) with one that is worth much more from there.
// - **The aim** goes ahead of one who moves by the time the missile takes, up by what a thrown one
//   falls, and at the feet for a rocket.
//
// ge:summary The other game's weapon worth most at a range, and where to aim what it sends
// ge:keywords rtcw classic-remix sv_wear worn-choice bots range lead rocket-feet damage-a-second
// ge:skill bots shooter
// ge:test tests/rtcw_worn_choice_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"

namespace ge::classic {

float rtcw_worn_worth(const RtcwWornArm& arm, float away);
bool rtcw_worn_reaches(const RtcwWornArm& arm, float away);
bool rtcw_worn_nearer(const RtcwWornArm& arm, float away);
// The weapon held, in the release's own numbers, that is worth most `away` units off.
int32_t rtcw_worn_best(const RtcwWorn& worn, RtcwRelease release, const RtcwPlayerState& ps,
                       float away);
// Where to aim from `eye` at a body whose middle is at `at` and which goes at `speed`.
ge::shooter::Vec3f rtcw_worn_aim(const RtcwWornArm& arm, ge::shooter::Vec3f eye,
                                 ge::shooter::Vec3f at, ge::shooter::Vec3f speed);

}  // namespace ge::classic
