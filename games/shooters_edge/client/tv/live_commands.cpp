// The commands of a growing broadcast (live_commands.hpp).
//
// ge:summary A live broadcast's commands track read block by block
// ge:keywords live-commands tv-stream commands-track
// ge:skill net replay
// ge:test tests/shooters_edge_tv_live_test.cpp
#include "shooters_edge/client/tv/live_commands.hpp"

#include <algorithm>
#include <string>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

void LiveCommands::more(std::span<const uint8_t> stream, const LiveEye* eye,
                        const BroadcastClock& clock) {
  std::string error;
  if (over_) return;
  if (!opened_) {
    if (!gr::read_stream_header(stream, reader_, error)) return;
    opened_ = true;
    for (const gr::TrackInfo& t : reader_.header.tracks)
      if (t.kind == gr::TrackKind::commands && gr::commands_layout(reader_.header.meta, layout_))
        track_ = t.id;
  }
  if (track_ == 0) return;
  reader_.bytes = stream;
  gr::Block block;
  std::vector<gr::PlayerCommand> got;
  for (;;) {
    gr::BlockPeek peek;
    const int whole = gr::peek_block(stream, reader_.at, peek, error);
    if (whole == 0) return;  // the next block is still coming
    if (whole < 0 || !gr::next_block(reader_, block, error)) break;
    gr::CommandState state;
    for (const gr::Chunk& c : block.chunks) {
      if (c.track != track_) continue;
      got.clear();
      if (!gr::read_commands(state, c.bytes, got, error)) break;
      const int64_t at =
          c.time_ms + (eye != nullptr ? eye->ahead_ms(c.time_ms) : clock.ahead_ms(c.time_ms));
      for (const gr::PlayerCommand& p : got) fresh.push_back({at, p});
    }
  }
  over_ = true;  // damaged, or at its end: the demo says so itself
}

}  // namespace shooters_edge::client
