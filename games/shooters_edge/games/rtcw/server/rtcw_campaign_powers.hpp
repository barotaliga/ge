// THE MONSTERS' OWN MOVES FROM AFAR: what a character does with a monster's attack that crosses
// ground (rtcw_campaign_blows.hpp starts them and has those at arm's length).
//
// - **The zombie's flame**: up to 4 s, for as long as its enemy stays within 375 units: a jet of
//   fire from its hands, which the screens draw and what it burns is told by.
// - **Spirits** (the zombie, Helga): 6 s of them, Helga 8, and a second to end; out of its enemy's
//   sight they stop at once. The zombies take turns, a second between them. The spirits fly on the
//   screens, each off to where the character last saw its enemy's eyes. Helga's script goes
//   nowhere while she calls them; her script picks one of two clips, and by the other she only
//   waves and fights on.
// - **The loper's leap**: once it faces its enemy it flies at it, 10 points of lightning every
//   50 ms to an enemy within 200 units while it is in the air, slides a little as it lands and
//   fights on.
// - **The loper's shock**: 900 ms after it dug in, 20 points and less with distance to everyone
//   within 200 units, every 100 ms, until its clip is over or its enemy is out of reach; it stays
//   down a moment more.
//
// What each harms goes into `RtcwCampaign::strikes`. The marks the screens draw them by are
// written on the character's own entity and body: `kRtcwFlagPower` (spirits, the leap's lightning),
// `kRtcwFlagPowerThree` (flame, shock), the times they began and the eyes they are aimed at.
//
// ge:summary Return to Castle Wolfenstein's monsters' attacks from afar: flame, spirits, the
// ge:summary loper's leap and ground shock
// ge:keywords rtcw cast monster zombie-flame spirit helga loper leap lightning shock own-move
// ge:keywords monster-effect
// ge:skill shooter
// ge:test tests/rtcw_campaign_powers_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kRtcwFlagPower = 0x8, kRtcwFlagPowerThree = 0x10000;

// Before each think: last frame's marks taken off; a zombie that holds the flame burns (its
// entity's frame says so), and it or a Helga a few seconds past her spirits or her swing goes
// charging.
void rtcw_campaign_powers_begin(const RtcwThinker& t);

// Whether `move` is one of these.
bool rtcw_campaign_is_power(gc::RtcwCastAttack move);
// The character's own move, one of these, begun: false when it cannot be now.
bool rtcw_campaign_power_start(const RtcwThinker& t, gc::RtcwCastAttack move);
// One think of it.
void rtcw_campaign_power(const RtcwThinker& t);

}  // namespace shooters_edge::server
