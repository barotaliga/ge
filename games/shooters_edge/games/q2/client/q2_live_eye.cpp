// The live eye (q2_live_eye.hpp).
//
// ge:summary A Quake II server's live broadcast: the multiview part fed to the view's writer
// ge:keywords q2 live-eye q2_live_eye growing-stream tv-live broadcast mvd2
// ge:skill replay net shooter
// ge:test tests/shooters_edge_q2_record_server_test.cpp
#include "shooters_edge/games/q2/client/q2_live_eye.hpp"

#include <string>
#include <vector>

#include "replay/stream.hpp"
#include "server/record.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/part_clock.hpp"
#include "shooters_edge/games/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/games/q2/net/q2_tv_picture.hpp"

namespace shooters_edge::client {

namespace {

namespace gr = ge::replay;

struct Q2LiveEye final : LiveEye {
  gr::StreamReader reader;  // its header read
  DemoConvert view;
  bool keyed = false;  // a keyframe opened the match
  int64_t read = 0;
  int wanted = -1;
  std::vector<int64_t> came;  // when each part of the match did (part_clock.hpp)

  bool part(const gr::Chunk& c, std::string& error) {
    std::span<const uint8_t> match;
    size_t size = 0;
    if (!net::q2_tv_picture(c.bytes, match, size)) {
      error = "a frame of the broadcast ends inside the match's stream";
      return false;
    }
    if (c.track == ge::server::kRecordFramesTrack) {
      if (keyed && !match.empty()) came.push_back(c.time_ms);
      if (keyed) convert_feed(view, match);
      return true;
    }
    if (keyed) return true;  // the match goes on from its frames
    if (match.empty()) {
      error =
          "this server runs its mod's own game library, whose matches are not broadcast as a "
          "picture: watch it by joining as a spectator";
      return false;
    }
    keyed = true;
    came.push_back(c.time_ms);
    convert_feed(view, match);
    return true;
  }

  bool more(std::span<const uint8_t> stream, std::vector<uint8_t>& out,
            std::string& error) override {
    error.clear();
    reader.bytes = stream;
    gr::Block block;
    for (;;) {
      gr::BlockPeek peek;
      const int whole = gr::peek_block(stream, reader.at, peek, error);
      if (whole < 0 && !error.empty()) return false;
      if (whole <= 0) break;  // the next block is still coming, or the broadcast's end came
      if (!gr::next_block(reader, block, error)) return false;
      read++;
      // A block's keyframe is the match at its start: before its frames.
      for (const uint32_t track :
           {ge::server::kRecordKeyframeTrack, ge::server::kRecordFramesTrack})
        for (const gr::Chunk& c : block.chunks)
          if (c.track == track && !part(c, error)) return false;
    }
    return convert_take(view, out, error);
  }

  int64_t blocks() const override { return read; }
  int64_t ahead_ms(int64_t stream_ms) const override {
    return part_clock_ahead(came, kBroadcastPartMs, stream_ms);
  }
  void follow(int slot) override {
    if (slot == wanted || !mvd2_view_has(view, slot)) return;
    wanted = slot;
    convert_set_pov(view, slot);
  }
  int following() const override { return mvd2_view_player(view); }
};

}  // namespace

std::unique_ptr<LiveEye> q2_live_eye(std::span<const uint8_t> stream) {
  auto eye = std::make_unique<Q2LiveEye>();
  std::string error;
  if (!gr::read_stream_header(stream, eye->reader, error)) return nullptr;
  bool ours = false, state = false;
  for (const auto& [key, value] : eye->reader.header.meta)
    ours = ours || (key == "variant" && value == "q2");
  for (const gr::TrackInfo& t : eye->reader.header.tracks)
    state = state || (t.id == ge::server::kRecordKeyframeTrack && t.name == "state");
  if (!ours || !state) return nullptr;
  ConvertOptions options;
  options.no_end = options.player_stats = true;
  if (!convert_begin(eye->view, DemoFormat::q2_multiview, DemoFormat::q2, options, error))
    return nullptr;
  return eye;
}

}  // namespace shooters_edge::client
