// THE GROUND ROUND EACH OBJECTIVE IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein: a box the
// map names ("the Sea Wall door"), sent to every client so a player in it reads where they are.
//
// One that belongs to a side is there to be blown up by the other: a mark over it shows on every
// client's compass until it is, dynamite armed or defused in it is news to all, and dynamite that
// bursts in it uses what the map ties to it, scores what the map says it is worth and takes the
// ground away. The numbers of the ground's texts are multiplayer's own.
//
// ge:summary Return to Castle Wolfenstein's objective grounds: named boxes, marks, blown by
// ge:summary dynamite
// ge:keywords rtcw match trigger_objective_info objective-ground explosive-indicator dynamite track
// ge:skill shooter
// ge:test tests/rtcw_match_tools_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

// The block's box as a ground; false for any other class.
bool rtcw_ground_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// Once every block has its number: the marks over the grounds a side holds.
void rtcw_grounds_marked(RtcwGameRules& r);
// The map's script takes `entity` out of the level; nothing when it is no ground.
void rtcw_ground_removed(RtcwGameRules& r, int32_t entity);
// The grounds a side holds that the box from `lo` to `hi` meets, by index.
std::vector<size_t> rtcw_grounds_in(const RtcwGameRules& r, sh::Vec3f lo, sh::Vec3f hi);
// Dynamite `team` armed burst in that box; `planter` scores, if still on that side.
void rtcw_grounds_blown(RtcwGameRules& r, sh::Vec3f lo, sh::Vec3f hi, int32_t team,
                        int32_t planter);

}  // namespace shooters_edge::server
