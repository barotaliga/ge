// Tests: the player's input beside a joined QuakeWorld recording (q1/net/qw_match_record.hpp's
// `remote_keep_sent`, `remote_write_inputs`). Each command sent is kept with the pointer's counts
// since the one before; at `stop` the recording is packed beside it as `.ged`, its commands track
// listing the recorder's commands, each with the counts while it was made, matched by what it
// asked for; a command the log never saw gets none; the `.qwd` itself is left alone.
//
// ge:summary Tests: a joined recording's input file: each command with the pointer's counts
// ge:keywords test demo-inputs mouse raw-counts qwd ged joined-recording remote_write_inputs
// ge:skill replay net testing
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/commands.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_write.hpp"
#include "shooters_edge/q1/net/qw_match_record.hpp"
#include "shooters_edge/q1/net/qw_remote.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace rp = ge::replay;
namespace se = shooters_edge::net;
namespace fs = std::filesystem;

TEST(a_joined_recordings_input_file_holds_each_commands_pointer_counts) {
  const std::vector<uint8_t> bytes =
      cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 300));
  const fs::path dir = fs::temp_directory_path() / "ge_qw_inputs_file_test";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  const fs::path qwd = dir / "duel.qwd";
  std::ofstream(qwd, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));

  // The window's log: every command the recording keeps, sent with counts of its number, but the
  // first ten, sent before the log began.
  se::Remote r;
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  int n = 0;
  const auto send = [&] {
    for (const cl::DemoCmd& c : d.state.commands) {
      ge::shooter::MoveCmd m;
      m.angles = c.angles;
      m.forward = int16_t(c.forward);
      m.side = int16_t(c.side);
      m.up = int16_t(c.up);
      m.buttons = uint8_t(c.buttons);
      r.mouse_x = n;
      r.mouse_y = -2 * n;
      if (n++ >= 10) se::remote_keep_sent(r, m);
    }
  };
  send();
  while (cl::next_frame(d, error) == cl::DemoRead::frame) send();
  CHECK(r.mouse_x == 0 && r.mouse_y == 0);  // each kept command starts the counts over

  fs::path ged;
  CHECK_MSG(se::remote_write_inputs(r, qwd, ged, error), error);
  CHECK(ged == dir / "duel.ged");
  std::ifstream in(ged, std::ios::binary);
  const std::vector<uint8_t> packed((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
  rp::CommandLayout layout;
  std::vector<rp::TimedCommand> got;
  CHECK_MSG(rp::stream_commands(packed, layout, got, error), error);
  CHECK(layout.by == "client");
  CHECK_MSG(int(got.size()) == n, std::to_string(got.size()) + " of " + std::to_string(n));
  int counted = 0;
  for (size_t i = 0; i < got.size(); i++) {
    const int want = i < 10 ? 0 : int(i);
    counted += got[i].command.mouse[0] == want && got[i].command.mouse[1] == -2 * want ? 1 : 0;
  }
  CHECK_MSG(counted == n, std::to_string(counted) + " with their counts");
  // The classic file is left as it was.
  CHECK(fs::file_size(qwd) == bytes.size());
  ge::test::clear_dir(dir);
}
