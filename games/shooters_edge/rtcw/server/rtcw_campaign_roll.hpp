// A SINGLE PLAYER CHARACTER ROLLS OUT OF ITS ENEMY'S AIM: the few whose figure has a clip for it
// (kRtcwCastRolls, given as it joins), over the level's game.
//
// - **Whether** (`rtcw_campaign_dodges`): standing still in its armed enemy's aim, once in 4
//   seconds it looks to one side, a coin's toss which: a step there and on towards its enemy. When
//   that gets it far enough and its weapon would hit from there, it rolls to that side.
// - **While it lasts** (`rtcw_campaign_roll`): it moves for the first second, crouched, then turns
//   to its enemy; its fire is held until just before the clip's end. Then it fights on.
//
// ge:summary Return to Castle Wolfenstein's characters that roll out of their enemy's aim
// ge:keywords rtcw cast roll dodge evade elite-guard
// ge:skill shooter
// ge:test tests/rtcw_campaign_roll_test.cpp
#pragma once

#include "shooters_edge/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// For one that stands in its enemy's aim (rtcw_cast_in_aim): true when it rolls, its think over.
bool rtcw_campaign_dodges(const RtcwThinker& t);

// Its frame rolling.
void rtcw_campaign_roll(const RtcwThinker& t);

}  // namespace shooters_edge::server
