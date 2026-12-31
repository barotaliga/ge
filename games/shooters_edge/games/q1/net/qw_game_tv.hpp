// THE QUAKEWORLD GAME BROADCAST AND WATCHED BY THE SERVER CORE (engine/server/record.hpp,
// playback.hpp; docs/servers.md § Recording): the dedicated server's match as the core records it,
// in the multiview stream a QuakeWorld relay already takes.
//
// THE BROADCAST: a multiview recorder in the live-stream form (qw_record.hpp) joins the
// server's streams when the first keyframe is asked for, and is written every server frame from
// then on. A frame's bytes are the records written since the last frame; a keyframe's are the
// catch-up a relay writes for a late viewer (qw_mv_state.hpp's `mv_catch_up`), off a kept
// match fed the same records. The first keyframe writes one frame at once, so it already holds the
// level and every player. A server with no port (offline) runs no endpoint and writes nothing.
//
// THE WATCH: a kept match (`MvState`) started from a keyframe's records and fed each frame's. A
// player's view is qw_mv_state.hpp's `mv_player_view`, and the live server's the same
// bytes (qw_record.hpp's `mvd_player_view`), so a recording played back is held to the match.
//
// ge:summary The QuakeWorld game's broadcast and watch hooks for the server core's recordings
// ge:keywords tv-frame tv-keyframe broadcast record server-record playback watch-hooks multiview
// ge:keywords catch-up player-view qw-game recording
// ge:skill net replay shooter
// ge:test tests/shooters_edge_qw_record_server_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_mv_state.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/server/commands_ran.hpp"
#include "shooters_edge/server/watch_place.hpp"

namespace shooters_edge::net {

struct QwServer;

struct QwTv {
  MultiviewRecorder rec;  // in the server's streams once `on`
  MvState kept;           // the match as a viewer who joined now would have it
  bool on = false;
};

// The records written since the last call, kept and appended to `out`.
void qw_tv_frame(QwTv& tv, QwServer& s, std::vector<uint8_t>& out);
// The players' commands the rules ran in the server's last frame, for a recording's commands track
// (the loop's buttons: shooters_edge::server::kLoopButtons), each with the weapon in hand by its
// number (`kQwCommandWeapons`); a frame whose refire end rose for a player holding attack shot,
// on his last command holding it.
void qw_tv_commands(QwServer& s, std::vector<ge::replay::PlayerCommand>& out);
// The weapons' names by number, as the classic number keys pick them.
inline constexpr const char* kQwCommandWeapons =
    "axe shotgun super_shotgun nailgun super_nailgun grenade_launcher rocket_launcher lightning";
// A weapon's number (1..8) from the program's weapon bit; 0 none.
uint32_t qw_weapon_number(float weapon_bit);
// The catch-up as the match stands; the first call starts the recorder.
void qw_tv_keyframe(QwTv& tv, QwServer& s, std::vector<uint8_t>& out);
// The recorder taken out of the server's streams (before the server goes).
void qw_tv_stop(QwTv& tv, QwServer& s);
// The watch hooks filled in: a kept match per watcher, a player's view off it; and what is kept
// of a finished recording (`recorded`: sv_hotspots).
void qw_watch_hooks(ge::server::ServerGame& g);
// A player's place in a watcher's kept match (server/watch_place.hpp): his origin and view as
// the stream carries them, alive while not dead and his health stat over 0; no velocity kept.
shooters_edge::server::WatchPlaceFn qw_watch_place();

}  // namespace shooters_edge::net
