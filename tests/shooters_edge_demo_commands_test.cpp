// Tests: a client recording's own commands on the commands track of its packed file
// (client/demos/demo_commands.hpp, demo_v2.hpp). A scripted client recording packed reads back
// through `stream_commands` with the recorder's commands, the same count and values as the
// recording's own, by `client`; it still unpacks to the very bytes packed; a multiview recording
// gets no track.
//
// ge:summary Tests: a client recording's commands packed onto the commands track and read back
// ge:keywords test commands-track client-recording pack demo-inputs replay-inputs qwd
// ge:skill replay shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/commands.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_commands.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace rp = ge::replay;

namespace {

std::vector<uint8_t> walk() {
  return cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600));
}

// Every command the recording keeps, as the demo reader gives them.
std::vector<cl::DemoCmd> own_commands(const std::vector<uint8_t>& bytes) {
  std::vector<cl::DemoCmd> out;
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  out.insert(out.end(), d.state.commands.begin(), d.state.commands.end());
  while (cl::next_frame(d, error) == cl::DemoRead::frame)
    out.insert(out.end(), d.state.commands.begin(), d.state.commands.end());
  return out;
}

}  // namespace

TEST(a_packed_client_recording_lists_its_players_commands) {
  const std::vector<uint8_t> bytes = walk();
  const std::vector<cl::DemoCmd> own = own_commands(bytes);
  CHECK(own.size() >= 600);

  std::vector<uint8_t> packed;
  std::string error;
  CHECK_MSG(cl::pack_demo(bytes, packed, error), error);
  rp::CommandLayout layout;
  std::vector<rp::TimedCommand> got;
  CHECK_MSG(rp::stream_commands(packed, layout, got, error), error);
  CHECK(layout.by == "client");
  CHECK(layout.buttons == cl::kClientCommandButtons);
  CHECK_MSG(got.size() == own.size(),
            std::to_string(got.size()) + " of " + std::to_string(own.size()));
  bool same = got.size() == own.size();
  int64_t last = 0;
  for (size_t i = 0; same && i < got.size(); i++) {
    const rp::PlayerCommand& p = got[i].command;
    const cl::DemoCmd& c = own[i];
    same = p.msec == uint32_t(c.msec) && p.buttons == uint32_t(c.buttons) &&
           p.view[0] == c.angles.x && p.view[1] == c.angles.y && p.view[2] == c.angles.z &&
           p.move[0] == float(c.forward) && p.move[1] == float(c.side) &&
           p.move[2] == float(c.up) && p.select == c.impulse;
    CHECK(got[i].time_ms >= last);
    last = got[i].time_ms;
  }
  CHECK(same);

  // The recording comes back as it went in.
  std::vector<uint8_t> back;
  CHECK_MSG(cl::unpack_demo(packed, back, error), error);
  CHECK(back == bytes);
}

TEST(a_recording_without_commands_gets_no_track) {
  rp::CommandLayout layout;
  std::vector<cl::CommandFrame> frames;
  const std::vector<uint8_t> nothing = {1, 2, 3, 4};
  CHECK(!cl::demo_commands(nothing, layout, frames));
  CHECK(frames.empty());
}

// Each command carries the packet sequence it rode, counted on from the recording's sequences
// record, and each frame the sequence its packet acknowledged: what pairs a frame with the
// commands it shows (the se-keys lab).
TEST(commands_and_frames_carry_the_sequences_that_pair_them) {
  const std::vector<cl::DemoCmd> own = own_commands(walk());
  CHECK(own.size() >= 600);
  bool rising = own.front().sequence >= 0;
  for (size_t i = 1; i < own.size(); i++)
    rising = rising && own[i].sequence == own[i - 1].sequence + 1;
  CHECK(rising);
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(walk(), d, error), error);
  int64_t last = -1;
  int frames = 0;
  bool acks_rise = true;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    if (d.state.commands.empty()) continue;
    acks_rise = acks_rise && d.state.acked > last;
    last = d.state.acked;
    frames++;
  }
  CHECK(frames >= 600);
  CHECK(acks_rise);
}
