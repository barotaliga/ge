// A THIRD GENERATION TV NODE'S MATCH ON THE ENGINE'S WIRE (docs/tv.md; Quake III Arena's
// q3_tv_relay.hpp): what the node's face shows the game's own clients, written again as a
// server's broadcast (the replay file version 2 on the server core's two tracks, tv.hpp's
// keyframes and frames) for our own game windows
// (`se -tv <node>`, client/tv_live.hpp) and any TV node below this one.
//
// It is written as the face is shown it, so it is already behind by the node's delay: the
// engine's node that hands it on holds nothing back. A frame goes as the source wrote it; a
// keyframe is the match whole as the face has it, at the start, after the source started over
// (dialled again, a recording round again) and every `kWireKeyframeMs`, so a window joining
// late starts at most that far back. A block is a second of the node's clock.
//
//   tv_wire_keyframe(w, game, map, keyframe, now_ms)  the match whole, a block of its own begins
//   tv_wire_due(w, now_ms)                         a keyframe is due before the next frame
//   tv_wire_frame(w, frame, now_ms)             a frame shown, as the source wrote it
//   tv_wire_tick(w, now_ms)                     a block whose second is up, closed
//   tv_wire_fresh(w)                               the bytes not handed on yet, for the node
//
// ge:summary A TV node rewrites what its face shows as a broadcast on the engine's TV wire
// ge:keywords tv wire relay broadcast replay-file keyframe block se-tv own-viewers engine-wire
// ge:keywords tv_wire_keyframe tv_wire_frame tv_wire_tick tv_wire_fresh
// ge:skill gen3 net replay
// ge:test tests/gen3_tv_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/stream.hpp"

namespace ge::gen3 {

inline constexpr int64_t kWireKeyframeMs = 5000;
inline constexpr int64_t kWireBlockMs = 1000;

struct TvWire {
  std::string server;  // the header's `server`: the node's name
  ge::replay::StreamWriter writer;
  std::vector<uint8_t> file;  // written and not handed on yet (`tv_wire_fresh` takes it)
  bool headed = false;        // the header is out
  bool begun = false;         // and the first keyframe
  bool block_open = false, block_keyframe = false;
  int64_t origin_ms = 0;  // the node's clock at the first keyframe: the stream's time 0
  int64_t block_ms = 0;   // the open block's start, the node's clock
  int64_t keyed_ms = 0;   // the newest keyframe's, the node's clock
  int64_t blocks = 0, keyframes = 0, frames = 0;
};

// The header alone, ahead of the match: a node says nothing to a viewer before it has one, so a
// relay still waiting for its server writes it first, with no map. Written once.
void tv_wire_header(TvWire& w, std::string_view game, std::string_view map);
// The match whole (a keyframe with no lines: they were told in the frames that brought them), a
// block of its own begun; the first one writes the header unless it is out, the game named by
// `game` and its level by `map`.
void tv_wire_keyframe(TvWire& w, std::string_view game, std::string_view map,
                      std::span<const uint8_t> keyframe, int64_t now_ms);
// A keyframe is due (the match before the next frame is to be written whole first).
bool tv_wire_due(const TvWire& w, int64_t now_ms);
// A frame the face was shown, its bytes as the source wrote them. Nothing before the first
// keyframe.
void tv_wire_frame(TvWire& w, std::span<const uint8_t> frame, int64_t now_ms);
void tv_wire_tick(TvWire& w, int64_t now_ms);
// The bytes written since the last call (the header first), the file let go of them.
std::vector<uint8_t> tv_wire_fresh(TvWire& w);

}  // namespace ge::gen3
