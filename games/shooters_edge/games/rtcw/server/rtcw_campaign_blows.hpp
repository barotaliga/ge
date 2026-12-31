// THE MONSTERS' OWN MOVES, CLOSE IN: what a character does with a monster's attack in reach of its
// enemy instead of shooting (rtcw_campaign_fight.hpp picks the attack). It plays its attack's clip
// and strikes at that clip's moments; what it struck goes into `RtcwCampaign::strikes`, for the
// game to do the harm.
//
// - **Swings** (the zombie, the warrior zombie, the boss Helga): its animation script picks one of
//   the figure's swings, each with its own moments and harm. A blow lands on its enemy alone: along
//   its view from its hand, or for Helga by the distance and a clear line. Where its enemy will be
//   in a second is out of reach, it steps closer: the zombie once the swing's blows are done, the
//   warrior during its first three swings, Helga all along. A swing broken off (pain, another clip)
//   or done, it fights on. Helga's script goes nowhere while she swings.
// - **The black guard's kick**: 300 ms into the clip, one blow that also throws its enemy back.
// - **The warrior's guard** is rtcw_campaign_guard.hpp's.
// - **Flame, spirits, the loper's leap and shock** are rtcw_campaign_powers.hpp's; Heinrich's
//   attacks rtcw_campaign_heinrich.hpp's.
// - **Its cry** (`rtcw_campaign_cries`): at most every five seconds, its script asked first
//   (`attacksound`, which may deny it); one with a pistol calls its orders, any other its attack.
//   A shot has it cry at its next think.
//
// ge:summary Return to Castle Wolfenstein's monsters' close attacks: swings, the kick, their cries
// ge:keywords rtcw cast monster melee swing kick zombie warrior-zombie helga black-guard strike
// ge:keywords attacksound attack-cry own-move
// ge:skill shooter
// ge:test tests/rtcw_campaign_blows_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// Starts the move `move` with the weapon it chose: false when it is not one it can start now.
bool rtcw_campaign_own_move_start(const RtcwThinker& t, gc::RtcwCastAttack move);
// One think of it.
void rtcw_campaign_own_move(const RtcwThinker& t);
// Whether its script has to wait for it to go anywhere.
bool rtcw_campaign_own_move_holds(const RtcwCampaign& c, int32_t slot);

// The blow along its view from its hand, in whole units, as far as `reach`: what it met of its
// enemy, false for nothing.
bool rtcw_campaign_blow_meets(const RtcwThinker& t, float reach, RtcwStrike& s);

// The clip of its weapon's attack, picked by its animation script and started.
void rtcw_campaign_attack_clip(const RtcwThinker& t);
void rtcw_campaign_cries(const RtcwThinker& t);

}  // namespace shooters_edge::server
