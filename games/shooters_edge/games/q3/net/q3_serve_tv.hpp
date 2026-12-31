// A SERVED QUAKE III ARENA MATCH BROADCAST AND WATCHED BY THE SERVER CORE
// (engine/server/record.hpp, playback.hpp): the hooks a dedicated server of the game fills so every
// match is recorded whole
// (`sv_autorecord`, `--record`) and a TV node can carry it.
//
// The match is taken and written as every game's on this technology is (gen3/serve_tv.hpp), over
// this game's records. A player's view is the same bytes off a kept state and off the live server,
// so a recording played back is held to the match it was made from.
//
// ge:summary The served Quake III Arena match's broadcast and watch hooks for the server core
// ge:keywords q3 tv-frame tv-keyframe broadcast server-record watch-hooks multi-view capture
// ge:keywords q3_serve_tv_frame q3_serve_tv_keyframe q3_tv_capture player-view
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gen3/serve_tv.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"
#include "shooters_edge/server/watch_place.hpp"

namespace shooters_edge::net {

using Q3ServeTv = ge::gen3::ServeTv<Q3TvGame>;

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
