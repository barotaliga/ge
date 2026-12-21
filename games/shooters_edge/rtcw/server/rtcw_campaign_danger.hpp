// A SINGLE PLAYER CHARACTER IN DANGER, over the game's state: what frightens it, and its run from
// it (rtcw_cast_danger.hpp says what is feared and by whom).
//
// - **Each frame** (`rtcw_campaign_dangers`), once everyone has looked: the weapon in each living
//   client's hands frightens those it frightens, and a burning character that would not fight
//   through it runs from whoever it sees, the player above all. The game reports each missile
//   under way as it runs it (`rtcw_campaign_missile`).
// - **Its script hears it first**: `avoiddanger` naming what frightens it (`player`, `ai_soldier`,
//   `grenade`); a denial has it stand its ground, asked again the next frame.
// - **Turning to it** (`rtcw_campaign_turns_from_danger`), as its think begins: at rest, fighting,
//   chasing its enemy, hunting or in cover it always does, staying put with nowhere to hide; going
//   somewhere, looking into something or in ambush, only with somewhere to hide. It runs upright,
//   its script's hold on its place and its goto let go.
// - **Running from it** (`rtcw_campaign_avoid_danger`): to its hiding place, or the way off that
//   takes it furthest from the danger, looked for again when the danger can reach it there or the
//   way is blocked. On its way it shoots at an enemy when either can hit the other, and does not
//   forget one it saw in the last 10 seconds. Far enough from a missile it stops; in its place it
//   makes way for others and, with nobody to shoot at, watches where its last enemy was. On fire it
//   does none of that and never stops running. The danger over, or gone, it fights or rests.
// - **Its script waits** (rtcw_campaign_frame.hpp, rtcw_campaign_orders.hpp): a goto it had not
//   started, or was sent on, holds until the danger is over; a `wait` lets it go meanwhile.
//
// - **An enemy's grenade** may be kicked back instead (rtcw_campaign_grenade.hpp).
//
// Not yet: diving away from one.
//
// ge:summary Return to Castle Wolfenstein's characters in danger: frightened, and running from it
// ge:keywords rtcw cast avoid-danger avoiddanger danger missile grenade flamethrower on-fire
// ge:keywords campaign-frame rtcw_campaign_missile
// ge:skill shooter
// ge:test tests/rtcw_campaign_danger_test.cpp
#pragma once

#include "shooters_edge/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// What everyone carries and who burns, for the frame that begins.
void rtcw_campaign_dangers(RtcwGame& game, RtcwCampaign& c, const RtcwCastEar& ear);

// A missile under way, for whoever is near where it will burst.
void rtcw_campaign_missile_seen(RtcwGame& game, RtcwCampaign& c, const RtcwMissile& m,
                                const RtcwCastEar& ear);

// Turned from what it does to run from a danger: true when it is.
bool rtcw_campaign_turns_from_danger(const RtcwThinker& t);
// Its frame running from it.
void rtcw_campaign_avoid_danger(const RtcwThinker& t);

}  // namespace shooters_edge::server
