// A client recording's own commands read for the commands track (demo_commands.hpp).
//
// ge:summary A client recording's commands read off its frames and written as command blocks
// ge:keywords demo commands-track client-recording usercmd blocks
// ge:skill replay shooter
#include "shooters_edge/client/demos/demo_commands.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

bool demo_commands(std::span<const uint8_t> recording, gr::CommandLayout& layout,
                   std::vector<CommandFrame>& frames) {
  frames.clear();
  Demo d;
  std::string error;
  if (!open_demo(std::vector<uint8_t>(recording.begin(), recording.end()), d, error)) return false;
  if (d.state.format != DemoFormat::client) return false;
  layout = {};
  layout.by = "client";
  layout.buttons = kClientCommandButtons;
  // A level's first frame may carry the commands sent before it: read them too.
  const auto take = [&] {
    const DemoState& s = d.state;
    if (s.commands.empty()) return;
    CommandFrame f;
    f.time_ms = std::llround(s.commands.front().time * 1000.0);
    for (const DemoCmd& c : s.commands) {
      gr::PlayerCommand p;
      p.player = static_cast<uint32_t>(std::max(0, s.player));
      p.msec = static_cast<uint32_t>(std::max(0, c.msec));
      p.buttons = static_cast<uint32_t>(c.buttons);
      p.view[0] = c.angles.x;
      p.view[1] = c.angles.y;
      p.view[2] = c.angles.z;
      p.move[0] = static_cast<float>(c.forward);
      p.move[1] = static_cast<float>(c.side);
      p.move[2] = static_cast<float>(c.up);
      p.select = c.impulse;
      f.commands.push_back(p);
    }
    frames.push_back(std::move(f));
  };
  take();
  for (;;) {
    const DemoRead r = next_frame(d, error);
    if (r != DemoRead::frame) break;
    take();
  }
  if (frames.empty()) return false;
  return true;
}

bool recorded_commands(std::span<const uint8_t> recording, gr::CommandLayout& layout,
                       std::vector<gr::TimedCommand>& commands) {
  std::vector<CommandFrame> frames;
  if (!demo_commands(recording, layout, frames)) return false;
  for (const CommandFrame& f : frames)
    for (const gr::PlayerCommand& c : f.commands) commands.push_back({f.time_ms, c});
  return !commands.empty();
}

gr::InputSources recording_input(std::string no_keys) {
  gr::InputSources from;
  from.own_reader = recorded_commands;
  from.no_keys = std::move(no_keys);
  return from;
}

void write_command_blocks(gr::StreamWriter& w, uint32_t track,
                          const std::vector<CommandFrame>& frames) {
  constexpr int64_t kBlockMs = 1000;
  gr::CommandState state;
  std::vector<uint8_t> chunk;
  int64_t block_start = -1, last = 0;
  for (const CommandFrame& f : frames) {
    const int64_t t = std::max(last, f.time_ms);
    if (block_start >= 0 && t - block_start >= kBlockMs) {
      gr::stream_end_block(w, false);
      gr::commands_reset(state);
      block_start = -1;
    }
    if (block_start < 0) block_start = t;
    chunk.clear();
    gr::commands_chunk(state, f.commands, chunk);
    gr::stream_add(w, track, t, chunk);
    last = t;
  }
  gr::stream_end_block(w, false);
}

}  // namespace shooters_edge::client
