// QUAKE III ARENA'S TV NODE'S MATCH ON THE ENGINE'S WIRE (docs/tv.md; q3_tv_relay.hpp): what the
// node's face shows the game's own clients, written again as a server's broadcast (the replay file
// version 2 on the server core's two tracks, q3_tv.hpp's keyframes and frames) for our own game
// windows
// (`se -tv <node>`, client/tv/tv_live.hpp) and any TV node below this one.
//
// It is written as the face is shown it, so it is already behind by the node's delay: the
// engine's node that hands it on holds nothing back. A frame goes as the source wrote it; a
// keyframe is the match whole as the face has it, at the start, after the source started over
// (dialled again, a recording round again) and every `kQ3WireKeyframeMs`, so a window joining
// late starts at most that far back. A block is a second of the node's clock.
// The writer is the third generation's (gen3/tv_wire.hpp); these are Quake III Arena's names.
//
// ge:summary Quake III Arena's TV node rewrites what its face shows as a broadcast on our TV wire
// ge:keywords q3 tv wire relay broadcast replay-file keyframe block se-tv own-viewers engine-wire
// ge:keywords q3_tv_wire_keyframe q3_tv_wire_frame q3_tv_wire_tick q3_tv_wire_fresh alias
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/tv_wire.hpp"
#include "shooters_edge/games/q3/client/q3_metadata.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"

namespace shooters_edge::net {

inline constexpr int64_t kQ3WireKeyframeMs = ge::gen3::kWireKeyframeMs;
inline constexpr int64_t kQ3WireBlockMs = ge::gen3::kWireBlockMs;
using Q3TvWire = ge::gen3::TvWire;

// The match whole, a block of its own begun; the header names the game.
inline void q3_tv_wire_keyframe(Q3TvWire& w, const Q3TvState& state, int64_t now_ms) {
  std::vector<uint8_t> bytes;
  q3_tv_write_keyframe(state, bytes);  // its lines told already, in the frames that brought them
  ge::gen3::tv_wire_keyframe(w, client::kQ3RecordedGame,
                             ge::gen3::packet_info_value(state.strings[kQ3CsServerInfo], "mapname"),
                             bytes, now_ms);
}
inline bool q3_tv_wire_due(const Q3TvWire& w, int64_t now_ms) {
  return ge::gen3::tv_wire_due(w, now_ms);
}
inline void q3_tv_wire_frame(Q3TvWire& w, std::span<const uint8_t> frame, int64_t now_ms) {
  ge::gen3::tv_wire_frame(w, frame, now_ms);
}
inline void q3_tv_wire_tick(Q3TvWire& w, int64_t now_ms) { ge::gen3::tv_wire_tick(w, now_ms); }
inline std::vector<uint8_t> q3_tv_wire_fresh(Q3TvWire& w) { return ge::gen3::tv_wire_fresh(w); }

}  // namespace shooters_edge::net
