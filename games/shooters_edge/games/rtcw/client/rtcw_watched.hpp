// RETURN TO CASTLE WOLFENSTEIN'S SIDE OF RECORDING THE PLAYER WATCHED
// (client/module/watched_row.hpp), for a level of the campaign and for a match: where a snapshot
// has him, what a command of its players asked for as keys, and its own move over the map.
//
// THE KEYS EVERY GAME HAS are the shared half's. This game's own (sprint, lean, reload, kick, the
// second way of firing...) go as the console words they are bound to, in `WatchedCommand::also`. A
// spare key of the file holds one of them for the length of a command and lets go by itself, so one
// alone is given again with every command. Several held together are pressed and let go one by one.
//
// ge:summary Wolfenstein's side of recording the player watched: his moments, commands and move
// ge:keywords rtcw watched-row krtcwwatchedrow controls_record watched-player sprint lean own-keys
// ge:skill input shooter
// ge:test tests/rtcw_watched_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include "shooters_edge/client/module/watched_row.hpp"

namespace shooters_edge::client {

extern const WatchedRow kRtcwWatchedRow;

}  // namespace shooters_edge::client
