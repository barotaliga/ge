// THE CAMPAIGN'S CHARACTERS HURT AND KILLED, over the game's state. The game works out each hit
// and writes what it did (health, the dead move, the corpse's box and contents, empty hands, the
// dead flag); then it tells the campaign, which does the rest:
//
// - **Before a hit** (`rtcw_campaign_may_harm`): a character does another no harm when its script
//   ordered `noaidamage on` for the one hit, or when both are lopers. Everyone else may.
// - **Hurt and alive** (`rtcw_campaign_hurt`): the character goes alert if it was calmer, marks
//   the hurt (its nerve reads it), sees who did it at once, holds them an enemy when either is
//   neutral, and its script hears `painenemy <their name>` and `pain <health now> <before>`. The
//   player hurt is only marked.
// - **No health left** (`rtcw_campaign_died`, for a character that fell and for each later hit on
//   its body): it sees who did it, falls as rtcw_cast_harm.hpp says, and drops its weapon into
//   `drops`. Dead for good, the entities it targets go into `uses` and its script hears `death
//   <their name>`; one that will get up hears `fakedeath` instead. The player's script hears
//   `death`.
// - **Each frame** (`rtcw_campaign_down`): a zombie whose time has come gets up once nothing
//   stands in its place: health, body, box and flags are written back, and it is held in the dead
//   move while it rises. A body that has lain a second with its animation over is held at its last
//   frame, and a zombie in pieces shows its cloud.
//
// ge:summary Return to Castle Wolfenstein's campaign characters hurt, killed and getting up again
// ge:keywords rtcw campaign rtcw_campaign_hurt rtcw_campaign_died rtcw_campaign_may_harm pain
// ge:keywords painenemy death fakedeath noaidamage second-life dropped-weapon
// ge:skill shooter
// ge:test tests/rtcw_campaign_harm_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// Whether the character in `attacker` may harm the one in `target` (the player may harm and be
// harmed by all).
bool rtcw_campaign_may_harm(const RtcwCampaign& c, int32_t target, int32_t attacker);

// The two calls of rtcw_campaign_frame.hpp, with the think's ear.
void rtcw_campaign_feels(RtcwGame& game, RtcwCampaign& c, const RtcwHurt& hurt,
                         const RtcwCastEar& ear);
RtcwFall rtcw_campaign_falls(RtcwGame& game, RtcwCampaign& c, const RtcwHurt& hurt,
                             const RtcwCastEar& ear);

// A frame of the character in `slot` between its lives, or sinking away: false when it is up, with
// nothing done.
bool rtcw_campaign_down(RtcwGame& game, RtcwCampaign& c, int32_t slot);

}  // namespace shooters_edge::server
