// QUAKE III ARENA'S MATCH AS EVERYONE SEES IT: the broadcast a server of the game writes for the
// server core's recordings (engine/server/record.hpp) and what a watcher keeps of it. The game
// has no recording of more than one player's view, so this is ours: the whole match (every
// player's state, every entity the server shows anyone, the level's strings, the lines the
// server told its clients), from which any player's view can be taken.
//
// A KEYFRAME is the match whole: the server's time, every string that is set, every player in
// and every entity shown, each as a delta from nothing. A FRAME is what changed since the frame
// before: the strings that moved, the lines told since (each with the client it was for, or
// everyone), each changed player's state against his last, and the entities that changed, came or
// went. A frame with nothing to tell (a server's pass between two steps of the rules) is one byte.
// Both are one bit stream in the game's own coding (q3_bits.hpp, q3_delta.hpp), so a field costs
// here what it costs on the game's wire.
//
// WHO AN ENTITY IS FOR: the server shows some entities to one client only, or to all but one (a
// player's own predicted event, sent to the others as an entity). The stream keeps that beside
// the entity, so a view taken for a player holds what that player was sent and no more.
//
// ge:summary Quake III Arena's multi-view broadcast: keyframes and frames of every player's
// ge:summary state, every entity, strings and lines; the watcher's kept match; a player's view
// ge:keywords q3 tv multi-view broadcast keyframe frame q3tvstate q3_tv_write_frame
// ge:keywords q3_tv_read q3_tv_view watcher server-record every-player audience
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/q3/defs/q3_state.hpp"
#include "shooters_edge/q3/server/q3_delta.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"

namespace shooters_edge::net {

// Who the server shows an entity to.
enum class Q3TvFor : uint8_t { everyone, only, all_but };

struct Q3TvEntity {
  bool present = false;
  Q3TvFor audience = Q3TvFor::everyone;
  uint8_t client = 0;  // the one client `only` and `all_but` speak of
  Q3EntityState state = {};
};

struct Q3TvPlayer {
  bool present = false;
  Q3PlayerState state = {};
};

// A line the server told: to `client`, or to everyone for -1.
struct Q3TvLine {
  int32_t client = -1;
  std::string text;
};

// The match as a watcher holds it.
struct Q3TvState {
  int32_t server_time = 0;  // ms
  std::vector<std::string> strings = std::vector<std::string>(ge::gen3::kConfigStrings);
  std::array<Q3TvPlayer, ge::classic::kQ3MaxClients> players = {};
  std::vector<Q3TvEntity> entities = std::vector<Q3TvEntity>(kQ3MaxEntities);
  std::vector<Q3TvLine> lines;  // told in the newest frame only
  int64_t frames = 0;           // frames read or written since the keyframe
};

// `now` whole, appended to `out`.
void q3_tv_write_keyframe(const Q3TvState& now, std::vector<uint8_t>& out);
// What moved from `last` to `now` (and `now.lines`), appended to `out`.
void q3_tv_write_frame(const Q3TvState& last, const Q3TvState& now, std::vector<uint8_t>& out);
// The frame that tells nothing new: one byte.
void q3_tv_write_same(std::vector<uint8_t>& out);
// A keyframe or a frame read into `state`: a keyframe replaces it, a frame moves it on. False
// with `error` for bytes that are neither, cut short or damaged; `state` is then not to be used.
bool q3_tv_read(Q3TvState& state, std::span<const uint8_t> bytes, std::string& error);

// What `player` is shown of `state`, as bytes two sides can be held to each other by: the time,
// the player's own state whole, and every entity shown to that player, in number order. Empty
// for a player not in.
void q3_tv_view(const Q3TvState& state, int player, std::vector<uint8_t>& out);
// The highest player's number in, plus one.
int q3_tv_players(const Q3TvState& state);

}  // namespace shooters_edge::net
