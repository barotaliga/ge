// WAYS FOUND WITH NO BOT MAP BESIDE A BOT MAP'S ROUTES, for the bot map lab
// (se_q3_botmap_lab.cpp, `--ways=N`): N trips between a map's items and player starts, each asked
// of the built bot map, of the shipped one, and of the way search (kits/shooterbots/way.hpp), which
// feels the level out with a player's body and has nothing made ready. The table says how many
// trips each has a way for, and the time each takes: a bot map is built once for a map, the search
// pays for its first look and a little for each trip.
//
// ge:summary Quake III Arena labs: trips by a bot map's routes beside ways found with no bot map
// ge:keywords lab q3 bot-map no-bot-map way-finding routes stand_area report_found_ways
// ge:skill bots shooterbots labs
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include "bsp/map.hpp"
#include "lab/lab.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"

namespace shooters_edge::labs {

// The area a bot stands in at an item: the first open area at or a little above the item, then
// the floor under it, as the item falls to it (and a map may part a room's air from the thin
// floor area below it).
int32_t stand_area(const shooters_edge::server::Q3Aas& aas, ge::shooter::Vec3f at);

void report_found_ways(ge::lab::Lab& lab, const ge::bsp::Map& map,
                       const shooters_edge::server::Q3Aas& built,
                       const shooters_edge::server::Q3Aas* shipped, int trips);

}  // namespace shooters_edge::labs
