// THE GROUND A LEVEL'S WALLS BAR to the characters' routes: a door locked to them, a wall or a
// crate not broken yet. A bot map is drawn as if every such thing were gone.
//
// - **What bars** (`rtcw_campaign_bar_ground`, each frame before the characters think): each lock's
//   door while it is shut, and each breakable that is there and whole, unless its map says it
//   bars nothing (its flag 16). The areas its box touches are shut to every route over the level's
//   bot maps (gen3's aas_open_area).
// - **Freed** as it breaks, opens or is unlocked, but for areas another one still bars.
//
// Only routes are barred: the player's own body, and the bot that plays him, find their way by the
// level itself.
//
// ge:summary Return to Castle Wolfenstein's locked doors and unbroken walls barring the characters'
// ge:summary routes until they open or break
// ge:keywords rtcw cast route barred locked-door breakable func_explosive bot-map shut-area
// ge:skill shooter
// ge:test tests/rtcw_game_breaks_test.cpp
#pragma once

namespace shooters_edge::server {

struct RtcwGameRules;

void rtcw_campaign_bar_ground(RtcwGameRules& r);

}  // namespace shooters_edge::server
