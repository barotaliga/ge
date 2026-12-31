// A CHARACTER IN COMPANY: the leader a friendly character follows, and the player's orders to it.
//
// - **An order** (`rtcw_campaign_order`; the game calls `rtcw_campaign_used` when the player uses a
//   character): a character on the allies' or on nobody's side takes one, at most once a second.
//   Its script hears `activate` first and may deny it. One that holds the player for an enemy does
//   nothing more, and one busy with its script says no. Told so while it follows, it stays: it
//   waits about where it stands, going back when it gets over 128 from there. Any other follows,
//   unless three already do.
// - **Following**: more than 256 from its leader, at rest, fighting where it stands or with
//   nowhere to attack from, it goes to within 240, then closer up, crouched, while nothing is
//   between them, to 64. It lets go of a dead leader.
// - **Fighting beside one**: it takes up a fight it wants from 3 seconds after it came to its
//   leader, or against an enemy that sees or can hit it; one that does neither it only faces,
//   crouched. It does not hide at rest, give way, hunt, or go back after an enemy long out of
//   sight; it is three times as slow to take cover; and it goes after its enemy only to places to
//   attack from within 256 of its leader.
// - **Asked to step aside** (rtcw_cast_block.hpp) it looks for a way on towards its leader, who
//   may ask it on the move too.
//
// ge:summary Return to Castle Wolfenstein's characters following a leader, and the player's orders
// ge:keywords rtcw campaign leader follower follow-me stay order activate company escort
// ge:skill shooter
// ge:test tests/rtcw_campaign_company_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// How far a follower lets its leader get.
inline constexpr float kRtcwLeaderFar = 256;

// The client in `by` tells the character to follow it, or to stay.
void rtcw_campaign_order(const RtcwThinker& t, int32_t by);

bool rtcw_campaign_led(const RtcwThinker& t);
// Whether it is too far from the leader it has.
bool rtcw_campaign_left_behind(const RtcwThinker& t);
// Too far from its leader it sets out after it: true when it does.
bool rtcw_campaign_catches_up(const RtcwThinker& t);
// Within reach of its leader, `distance` away: whether it goes on, closer up.
bool rtcw_campaign_closes_up(const RtcwThinker& t, float distance);
// It takes no notice of the enemy it found, which it faces.
void rtcw_campaign_lets_be(const RtcwThinker& t);

}  // namespace shooters_edge::server
