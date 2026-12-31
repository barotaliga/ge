// QUAKE III ARENA'S MATCH AS EVERYONE SEES IT: the broadcast a server of the game writes for the
// server core's recordings (engine/server/record.hpp) and what a watcher keeps of it. The game
// has no recording of more than one player's view, so this is ours. The stream (keyframes,
// frames, who an entity is for, a player's view) is the third generation's (gen3/tv.hpp); these
// are Quake III Arena's names for it over its records and its 64 players.
//
// ge:summary Quake III Arena's multi-view broadcast: the shared stream over its records
// ge:keywords q3 tv multi-view broadcast keyframe frame q3tvstate q3_tv_write_frame
// ge:keywords q3_tv_read q3_tv_view watcher server-record every-player audience alias
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen3/tv.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"

namespace shooters_edge::net {

// Quake III Arena's broadcast: its records, its most players.
struct Q3TvGame {
  using Records = Q3Records;
  static constexpr int kMaxClients = ge::classic::kQ3MaxClients;
};

using Q3TvFor = ge::gen3::TvFor;
using Q3TvEntity = ge::gen3::TvEntity<Q3TvGame>;
using Q3TvPlayer = ge::gen3::TvPlayer<Q3TvGame>;
using Q3TvLine = ge::gen3::TvLine;
using Q3TvState = ge::gen3::TvState<Q3TvGame>;

// The shared stream for Quake III Arena (instantiated in q3_tv.cpp).
inline void q3_tv_write_keyframe(const Q3TvState& now, std::vector<uint8_t>& out) {
  ge::gen3::tv_write_keyframe(now, out);
}
inline void q3_tv_write_frame(const Q3TvState& last, const Q3TvState& now,
                              std::vector<uint8_t>& out) {
  ge::gen3::tv_write_frame(last, now, out);
}
inline void q3_tv_write_same(std::vector<uint8_t>& out) { ge::gen3::tv_write_same(out); }
inline bool q3_tv_read(Q3TvState& state, std::span<const uint8_t> bytes, std::string& error) {
  return ge::gen3::tv_read(state, bytes, error);
}
inline void q3_tv_view(const Q3TvState& state, int player, std::vector<uint8_t>& out) {
  ge::gen3::tv_view(state, player, out);
}
inline int q3_tv_players(const Q3TvState& state) { return ge::gen3::tv_players(state); }

}  // namespace shooters_edge::net
