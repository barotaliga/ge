// WHERE THE PLAYERS OF A MATCH ARE, in the map's own words, and what each side is told of itself
// in Return to Castle Wolfenstein's multiplayer:
//
// - The map names places (`target_location`, with a colour from 1 to 7 if it likes). A player is at
//   the nearest one whose place could be seen from where it stands. A fifth of a second into the
//   level everyone is told the names by number.
// - Each second everyone on a side is told of the first eight of it by score: the place, the
//   health (0 for those who wait), the powers and the class; and of the health of the player it
//   looks at (`tinfo`).
//
// ge:summary Return to Castle Wolfenstein's named places in a match, and each side's own list
// ge:keywords rtcw match target_location location team-overlay tinfo teammate-health place-name
// ge:skill shooter
// ge:test tests/rtcw_match_where_test.cpp
#pragma once

#include <string>

#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"

namespace shooters_edge::server {

struct RtcwSpEntity;

// A thing of the map's as the level starts: kept when it names a place.
void rtcw_match_where_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// The number of the place `slot` is at, 0 for none.
int32_t rtcw_match_place_of(const RtcwGameRules& r, int slot);
// Its name as a line of chat holds it; empty for none.
std::string rtcw_match_place_words(const RtcwGameRules& r, int slot);
void rtcw_match_where_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
