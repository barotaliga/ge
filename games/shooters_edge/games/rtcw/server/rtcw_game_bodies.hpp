// THE PLAYERS' BODIES IN A LEVEL: the spots the map keeps for them, one put into the world at a
// spot, and its entity written from its state wherever it stands. Single player and a multiplayer
// match (rtcw_match.hpp) both place their players through these.
//
// ge:summary Return to Castle Wolfenstein's player bodies placed: spots read and picked, shown
// ge:keywords rtcw spawn-spot spawn-point spot-taken appear player-entity rtcw_appear
// ge:keywords rtcw_pick_spot rtcw_show_player rtcw_stand_player recorded-controls
// ge:skill shooter
// ge:test tests/rtcw_serve_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

struct PlayerPlace;  // server/game_module.hpp

// A map key's three numbers; and a block's facing, its three angles or else its yaw alone.
sh::Vec3f rtcw_spawn_vector(std::string_view text);
sh::Vec3f rtcw_spawn_facing(const RtcwSpawnPairs& pairs);

// The spots players appear at, by class, into `r.spots`. One that targets a thing faces it.
void rtcw_read_spots(RtcwGameRules& r, const std::vector<RtcwSpawnPairs>& blocks);
// Whether a player's box at `at` would land on another player.
bool rtcw_spot_taken(const RtcwGameRules& r, sh::Vec3f at);
// The spot of `class_name` a player appears at: one marked initial when `initial` and free, else
// one free picked by the dice, else the first; null when the map has none.
const RtcwSpot* rtcw_pick_spot(RtcwGameRules& r, std::string_view class_name, bool initial);

// The player appears at `spot` (none: at the world's middle), alive, or watching when `watch`.
void rtcw_appear(RtcwGameRules& r, int slot, const RtcwSpot* spot, bool watch);
// The player's view turned to `angles` whatever the client's own angles are.
void rtcw_turn_view(RtcwGameRules& r, int slot, const float (&angles)[3]);
// The player's entity written from its state and linked where it stands.
void rtcw_show_player(RtcwGameRules& r, int slot, bool snap);
// Whether the player in `slot` is in the level, alive and free to move: not one who watches, waits
// to come back or is held still by a scene.
bool rtcw_stands(const RtcwGameRules& r, int slot);
// Where the player in `slot` is and how he fares: him who stands, and one who lies dead in it.
// False for everyone else, and `out` is left alone.
bool rtcw_place_of(const RtcwGameRules& r, int slot, PlayerPlace& out);
// Him stood at `at` as he stood there: no flash, and nobody hurt. False when he does not stand.
bool rtcw_stand_player(RtcwGameRules& r, int slot, const PlayerPlace& at);

}  // namespace shooters_edge::server
