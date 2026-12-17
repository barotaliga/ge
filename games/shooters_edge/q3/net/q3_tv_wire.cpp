// The TV node's match on the engine's wire (q3_tv_wire.hpp).
//
// ge:summary Quake III Arena's TV node: the face's match written as a broadcast, block by block
// ge:keywords q3 tv wire broadcast keyframe block header variant
// ge:skill net replay
#include "shooters_edge/q3/net/q3_tv_wire.hpp"

#include <utility>

#include "server/record.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"

namespace shooters_edge::net {

namespace {

namespace rp = ge::replay;
namespace gs = ge::server;

void close_block(Q3TvWire& w) {
  if (!w.block_open) return;
  rp::stream_end_block(w.writer, w.block_keyframe);
  w.writer.index.clear();  // a broadcast has no trailer: no block is looked up by its place
  w.block_open = w.block_keyframe = false;
  w.blocks++;
}

void begin(Q3TvWire& w, const Q3TvState& state, int64_t now_ms) {
  rp::StreamHeader h;
  h.game = "sesv";  // a server's broadcast, as the server core writes one
  h.meta = {{"map", q3_info_value(state.strings[kQ3CsServerInfo], "mapname")},
            {"server", w.server},
            {"variant", "q3"}};
  h.tracks = {{gs::kRecordKeyframeTrack, rp::TrackKind::keyframe, rp::TrackCodec::zstd, "state"},
              {gs::kRecordFramesTrack, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
  rp::stream_begin(w.writer, h, w.file);
  w.begun = true;
  w.origin_ms = now_ms;
}

}  // namespace

void q3_tv_wire_keyframe(Q3TvWire& w, const Q3TvState& state, int64_t now_ms) {
  if (!w.begun) begin(w, state, now_ms);
  close_block(w);
  Q3TvState whole = state;
  whole.lines.clear();  // told already, in the frame that brought them
  std::vector<uint8_t> bytes;
  q3_tv_write_keyframe(whole, bytes);
  w.block_open = w.block_keyframe = true;
  w.block_ms = w.keyed_ms = now_ms;
  rp::stream_add(w.writer, gs::kRecordKeyframeTrack, now_ms - w.origin_ms, bytes);
  w.keyframes++;
}

bool q3_tv_wire_due(const Q3TvWire& w, int64_t now_ms) {
  return w.begun && now_ms - w.keyed_ms >= kQ3WireKeyframeMs;
}

void q3_tv_wire_frame(Q3TvWire& w, std::span<const uint8_t> frame, int64_t now_ms) {
  if (!w.begun) return;
  q3_tv_wire_tick(w, now_ms);
  if (!w.block_open) {
    w.block_open = true;
    w.block_ms = now_ms;
  }
  rp::stream_add(w.writer, gs::kRecordFramesTrack, now_ms - w.origin_ms, frame);
  w.frames++;
}

void q3_tv_wire_tick(Q3TvWire& w, int64_t now_ms) {
  if (w.block_open && now_ms - w.block_ms >= kQ3WireBlockMs) close_block(w);
}

std::vector<uint8_t> q3_tv_wire_fresh(Q3TvWire& w) { return std::exchange(w.file, {}); }

}  // namespace shooters_edge::net
