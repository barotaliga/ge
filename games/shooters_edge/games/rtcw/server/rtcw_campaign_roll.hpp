// A SINGLE PLAYER CHARACTER THAT THROWS ITSELF ABOUT IN A FIGHT: the few whose figure has clips for
// it (the elite guards), over the level's game. What a figure can do is marked as it joins
// (`rtcw_campaign_evasions`).
//
// - **Out of its enemy's aim** (`rtcw_campaign_dodges`): standing still in its armed enemy's aim,
//   once in 4 seconds it looks to one side, a coin's toss which: a step there and on towards its
//   enemy. When that gets it far enough and its weapon would hit from there, it rolls to that side.
// - **On its way** it reads where its next second and a half takes it, which must be clear, on the
//   level's own floor and about as far as it can run, and it rests 0.8 seconds between any two:
//   - chasing, a careful one rolls to where its weapon will hit its enemy
//   (`rtcw_campaign_rolls_in`);
//   - shot at on its way into cover, it dives where its enemy will not see it, and stays there
//     (`rtcw_campaign_dives`);
//   - either way it may tumble on when that is quicker than where it is (`rtcw_campaign_tumbles`).
//   A script of its own under way keeps it from the last two.
// - **A roll or a dive** (`rtcw_campaign_roll`): it moves for the first second, crouched, then
// turns
//   to its enemy; its fire is held until just before the clip's end.
// - **A tumble** (`rtcw_campaign_flip`): it moves on for as long as the clip lasts.
// - **Then** it goes back to what it did (`RtcwCastThink::after`), from a chase to its fight.
//
// ge:summary Return to Castle Wolfenstein's characters that roll, dive and tumble in a fight
// ge:keywords rtcw cast roll dodge evade dive tumble flip elite-guard
// ge:skill shooter
// ge:test tests/rtcw_campaign_roll_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_block.hpp"

namespace shooters_edge::server {

// How far ahead one on its way looks (ms), for `next` below.
inline constexpr int32_t kRtcwEvadesAheadMs = 1500;

// The marks (kRtcwCastRolls and its like) of what the figure of the body in `slot` has clips for.
uint32_t rtcw_campaign_evasions(const RtcwBodyAnims& anims, int32_t slot);

// For one that stands in its enemy's aim (rtcw_cast_in_aim): true when it rolls, its think over.
bool rtcw_campaign_dodges(const RtcwThinker& t);

// For one on its way, its next run getting it to `next`: true when its think is over.
bool rtcw_campaign_rolls_in(const RtcwThinker& t, const RtcwPredict& next);
bool rtcw_campaign_dives(const RtcwThinker& t, const RtcwPredict& next);

// The same for a tumble on its way to `to`: whether it could now, and whether it does.
enum class RtcwTumble : uint8_t { kNo, kCould, kGoes };
RtcwTumble rtcw_campaign_tumbles(const RtcwThinker& t, const RtcwPredict& next,
                                 ge::shooter::Vec3f to);

// Its frame rolling or diving, and its frame tumbling.
void rtcw_campaign_roll(const RtcwThinker& t);
void rtcw_campaign_flip(const RtcwThinker& t);

}  // namespace shooters_edge::server
