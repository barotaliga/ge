// A SERVED QUAKE III ARENA MATCH BROADCAST AND WATCHED BY THE SERVER CORE
// (engine/server/record.hpp, playback.hpp): the hooks a dedicated server of the game fills so every
// match is recorded whole
// (`sv_autorecord`, `--record`) and a TV node can carry it.
//
// THE BROADCAST: each server frame the match is taken off the rules as it stands (q3_tv.hpp's
// state: every player in, every entity the server shows anyone with who it is for, the level's
// strings, the lines told since the last frame) and written as what changed since the frame
// before. The core passes many times between two steps of the rules (to read the port): those
// frames are a byte each, so the file holds the match at the rate clients are sent it. A keyframe
// is the same state written whole. Nothing is taken or kept until the first
// keyframe is asked for, so a server nobody records pays nothing.
//
// THE WATCH: a kept state started from a keyframe and moved on by each frame. A player's view is
// the same bytes off a kept state and off the live server (`q3_tv_view`), so a recording played
// back is held to the match it was made from.
//
// ge:summary The served Quake III Arena match's broadcast and watch hooks for the server core
// ge:keywords q3 tv-frame tv-keyframe broadcast server-record watch-hooks multi-view capture
// ge:keywords q3_serve_tv_frame q3_serve_tv_keyframe q3_tv_capture player-view
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "server/server.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_tv.hpp"
#include "shooters_edge/server/watch_place.hpp"

namespace shooters_edge::net {

struct Q3ServeTv {
  Q3TvState kept;  // the match as the last frame or keyframe wrote it
  Q3TvState now;   // scratch: the match as it stands
  bool on = false;
};

// The match as `serve` holds it now, into `out` (its lines left alone).
void q3_tv_capture(const Q3Serve& serve, Q3TvState& out);
// What changed since the last call, appended to `out`; nothing before the first keyframe.
void q3_serve_tv_frame(Q3ServeTv& tv, Q3Serve& serve, std::vector<uint8_t>& out);
// The match whole as it stands; the first call starts the broadcast.
void q3_serve_tv_keyframe(Q3ServeTv& tv, Q3Serve& serve, std::vector<uint8_t>& out);
// What `player` is shown on the live server now (q3_tv.hpp's `q3_tv_view`).
void q3_serve_player_view(const Q3Serve& serve, int player, std::vector<uint8_t>& out);
// The watch hooks filled in: a kept state per watcher, a player's view off it.
void q3_watch_hooks(ge::server::ServerGame& g);
// A player's place off a watcher's kept match (server/watch_place.hpp): his own state's origin,
// velocity and view; alive while he moves normally with health over 0.
shooters_edge::server::WatchPlaceFn q3_watch_place();

}  // namespace shooters_edge::net
