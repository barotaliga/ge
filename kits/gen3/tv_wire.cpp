// A TV node's match on the engine's wire (tv_wire.hpp).
//
// ge:summary A TV node: the face's match written as a broadcast, block by block, its header
// ge:keywords tv wire broadcast keyframe block header variant
// ge:skill gen3 net replay
// ge:test tests/gen3_tv_test.cpp
#include "gen3/tv_wire.hpp"

#include <utility>

#include "server/record.hpp"

namespace ge::gen3 {

namespace {

namespace rp = ge::replay;
namespace gs = ge::server;

void close_block(TvWire& w) {
  if (!w.block_open) return;
  rp::stream_end_block(w.writer, w.block_keyframe);
  w.writer.index.clear();  // a broadcast has no trailer: no block is looked up by its place
  w.block_open = w.block_keyframe = false;
  w.blocks++;
}

void begin(TvWire& w, std::string_view variant, std::string_view map, int64_t now_ms) {
  rp::StreamHeader h;
  h.game = "sesv";  // a server's broadcast, as the server core writes one
  h.meta = {{"map", std::string(map)}, {"server", w.server}, {"variant", std::string(variant)}};
  h.tracks = {{gs::kRecordKeyframeTrack, rp::TrackKind::keyframe, rp::TrackCodec::zstd, "state"},
              {gs::kRecordFramesTrack, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
  rp::stream_begin(w.writer, h, w.file);
  w.begun = true;
  w.origin_ms = now_ms;
}

}  // namespace

void tv_wire_keyframe(TvWire& w, std::string_view variant, std::string_view map,
                      std::span<const uint8_t> keyframe, int64_t now_ms) {
  if (!w.begun) begin(w, variant, map, now_ms);
  close_block(w);
  w.block_open = w.block_keyframe = true;
  w.block_ms = w.keyed_ms = now_ms;
  rp::stream_add(w.writer, gs::kRecordKeyframeTrack, now_ms - w.origin_ms, keyframe);
  w.keyframes++;
}

bool tv_wire_due(const TvWire& w, int64_t now_ms) {
  return w.begun && now_ms - w.keyed_ms >= kWireKeyframeMs;
}

void tv_wire_frame(TvWire& w, std::span<const uint8_t> frame, int64_t now_ms) {
  if (!w.begun) return;
  tv_wire_tick(w, now_ms);
  if (!w.block_open) {
    w.block_open = true;
    w.block_ms = now_ms;
  }
  rp::stream_add(w.writer, gs::kRecordFramesTrack, now_ms - w.origin_ms, frame);
  w.frames++;
}

void tv_wire_tick(TvWire& w, int64_t now_ms) {
  if (w.block_open && now_ms - w.block_ms >= kWireBlockMs) close_block(w);
}

std::vector<uint8_t> tv_wire_fresh(TvWire& w) { return std::exchange(w.file, {}); }

}  // namespace ge::gen3
