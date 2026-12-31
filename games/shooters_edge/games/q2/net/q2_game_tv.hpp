// QUAKE II'S GAME BROADCAST AND WATCHED BY THE SERVER CORE (engine/server/record.hpp,
// playback.hpp; docs/servers.md § Recording): Quake II's dedicated server, recorded with every
// player's view, so `sesv +set fs_basegame q2 --record=PATH` keeps its matches as the QuakeWorld
// game's are kept.
//
// THE BROADCAST carries two things. THE MATCH (`Q2Tv`, q2_tv_picture.hpp's part, first): our rules'
// world as Quake II's multiview stream, so the file and a server's TV port play in the game's
// window from every player's eyes. A keyframe holds the game state as it stands, a frame a block
// each 10 Hz rules frame and nothing between them; a level's change is a new game state. A hosted
// game library's world is its own, so its broadcast goes without the part.
//
// EVERY PLAYER'S STATE follows, whole: a view for each of the 32 slots off the rules' world rows
// (rules_world.hpp). A view is 0 for a slot nobody plays; else 1, then his origin in eighths of a
// unit and view angles in 65536ths of a turn (shorts), model, frame, skin, effects, carried weapon
// model, health and frags (truncated, as the wire shows them), held weapon model and frame, water
// level, and the 32 stats his status bar reads (shorts). All little-endian. A frame is whole, so a
// seek needs no keyframe before it but the stream's own; the replay file packs the repeats away
// (zstd).
//
// THE WATCH: the last frame's 32 views, kept as they came. A player's view off the live server is
// the same writer's (`q2_player_view`), so a recording played back is held to the match.
//
// ge:summary Quake II's game broadcast and watch hooks: every player's state whole each frame
// ge:keywords tv-frame tv-keyframe broadcast record server-record playback watch-hooks q2
// ge:keywords player-view q2_player_view q2-game recording q2_tv_frame_out q2_tv_keyframe_out
// ge:skill net replay shooter
// ge:test tests/shooters_edge_q2_record_server_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "server/server.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2_live.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "shooters_edge/server/watch_place.hpp"

namespace shooters_edge::net {

// THE MATCH'S STREAM as it goes out: what the next block is a change from.
struct Q2Tv {
  bool have = false;
  int32_t level = 0;   // the server count of the level it is in
  int64_t frame = -1;  // the 10 Hz rules frame last written
  shooters_edge::server::Mvd2Live live;
  shooters_edge::server::Mvd2Level start;
  shooters_edge::server::Mvd2Frame last;
};

// What the stream is made from: the rules' wire settings, the slots' moves and the rules' 10 Hz
// frame. `wire` null: no stream (a hosted game library).
struct Q2TvSource {
  const shooters_edge::server::Q2WireOptions* wire = nullptr;
  shooters_edge::server::Mvd2Capture capture;
  int64_t frame = 0;
};

// The slots a broadcast frame carries.
inline constexpr int kQ2ViewSlots = 32;

// A slot's view off the rules (above), appended to `out`.
void q2_player_view(const shooters_edge::server::RulesCommon& c, int slot,
                    std::vector<uint8_t>& out);
// Every slot's view, appended to `out`: a broadcast frame.
void q2_tv_state(const shooters_edge::server::RulesCommon& c, std::vector<uint8_t>& out);
// A broadcast frame, and a keyframe of the same moment: the match's part, then `q2_tv_state`.
// A keyframe is asked for after its frame (engine/server/record.cpp).
void q2_tv_frame_out(Q2Tv& tv, const shooters_edge::server::RulesCommon& c, const Q2TvSource& from,
                     std::vector<uint8_t>& out);
void q2_tv_keyframe_out(Q2Tv& tv, const shooters_edge::server::RulesCommon& c,
                        const Q2TvSource& from, std::vector<uint8_t>& out);
// The watch hooks filled in.
void q2_watch_hooks(ge::server::ServerGame& g);
// A player's place off a watcher's kept views (server/watch_place.hpp): his origin and view as
// the view's bytes carry them, alive while his health is over 0; no velocity kept.
shooters_edge::server::WatchPlaceFn q2_watch_place();

}  // namespace shooters_edge::net
