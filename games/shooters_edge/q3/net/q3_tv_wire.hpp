// THE TV NODE'S MATCH ON THE ENGINE'S WIRE (docs/tv.md; q3_tv_relay.hpp): what the node's face
// shows the game's own clients, written again as a server's broadcast (the replay file version 2
// on the server core's two tracks, q3_tv.hpp's keyframes and frames) for our own game windows
// (`se -tv <node>`, client/tv_live.hpp) and any TV node below this one.
//
// It is written as the face is shown it, so it is already behind by the node's delay: the
// engine's node that hands it on holds nothing back. A frame goes as the source wrote it; a
// keyframe is the match whole as the face has it, at the start, after the source started over
// (dialled again, a recording round again) and every `kQ3WireKeyframeMs`, so a window joining
// late starts at most that far back. A block is a second of the node's clock.
//
//   q3_tv_wire_keyframe(w, state, now_ms)          the match whole, a block of its own begins
//   q3_tv_wire_due(w, now_ms)                      a keyframe is due before the next frame
//   q3_tv_wire_frame(w, frame, now_ms)             a frame shown, as the source wrote it
//   q3_tv_wire_tick(w, now_ms)                     a block whose second is up, closed
//   q3_tv_wire_fresh(w)                            the bytes not handed on yet, for the node
//
// ge:summary Quake III Arena's TV node rewrites what its face shows as a broadcast on our TV wire
// ge:keywords q3 tv wire relay broadcast replay-file keyframe block se-tv own-viewers engine-wire
// ge:keywords q3_tv_wire_keyframe q3_tv_wire_frame q3_tv_wire_tick q3_tv_wire_fresh
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/stream.hpp"
#include "shooters_edge/q3/net/q3_tv.hpp"

namespace shooters_edge::net {

// A keyframe at least this often (ms of the node's clock): how far back a late window starts.
inline constexpr int64_t kQ3WireKeyframeMs = 5000;
inline constexpr int64_t kQ3WireBlockMs = 1000;

// Written into its own `file`: it stays where it was made once begun.
struct Q3TvWire {
  std::string server;  // the header's `server`: the node's name
  ge::replay::StreamWriter writer;
  std::vector<uint8_t> file;  // written and not handed on yet (`q3_tv_wire_fresh` takes it)
  bool begun = false;         // the header is out
  bool block_open = false, block_keyframe = false;
  int64_t origin_ms = 0;  // the node's clock at the header: the stream's time 0
  int64_t block_ms = 0;   // the open block's start, the node's clock
  int64_t keyed_ms = 0;   // the newest keyframe's, the node's clock
  int64_t blocks = 0, keyframes = 0, frames = 0;
};

void q3_tv_wire_keyframe(Q3TvWire& w, const Q3TvState& state, int64_t now_ms);
// A keyframe is due (the match before the next frame is to be written whole first).
bool q3_tv_wire_due(const Q3TvWire& w, int64_t now_ms);
// A frame the face was shown, its bytes as the source wrote them. Nothing before the first
// keyframe.
void q3_tv_wire_frame(Q3TvWire& w, std::span<const uint8_t> frame, int64_t now_ms);
void q3_tv_wire_tick(Q3TvWire& w, int64_t now_ms);
// The bytes written since the last call (the header first), the file let go of them.
std::vector<uint8_t> q3_tv_wire_fresh(Q3TvWire& w);

}  // namespace shooters_edge::net
