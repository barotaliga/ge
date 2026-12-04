// One view's recording as a timeline (client/demo_timeline.hpp): a single-player demo's clock is
// the server's, the same match as a client recording has none; the recorder's path follows the
// script; a printed line's key ignores the colour bit; a multiview recording is refused.
//
// ge:summary Tests a single view's recording read into clock marks, events and players' paths
// ge:keywords demo-timeline demo_timelines print_key clock paths sync
// ge:skill shooter replay
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_convert.hpp"
#include "shooters_edge/client/demo_timeline.hpp"
#include "shooters_edge/client/demo_write.hpp"
#include "shooters_edge_demo_single_fixture.hpp"

namespace {

namespace cl = shooters_edge::client;

TEST(a_single_player_demo_gives_the_servers_clock_and_the_recorders_path) {
  const cl::DemoScript s = cl::loop_script("halls", {128, 192, 24}, 64, 90);
  std::vector<cl::DemoTimeline> lines;
  std::string error;
  CHECK_MSG(cl::demo_timelines(cl::write_single_demo(s), lines, error), error);
  CHECK(lines.size() == 1);
  const cl::DemoTimeline& l = lines[0];
  CHECK(l.format == cl::DemoFormat::single && l.map == "halls" && l.player == 0);
  CHECK(l.start_ms == 0 && l.end_ms > 0);
  // A mark a frame, the server's time a fixed step from the view's own.
  CHECK_MSG(l.clock.size() >= 80, std::to_string(l.clock.size()));
  const int64_t apart = l.clock[0].server_ms - l.clock[0].local_ms;
  bool steady = true, rising = true;
  for (size_t i = 0; i < l.clock.size(); i++) {
    steady = steady && l.clock[i].server_ms - l.clock[i].local_ms == apart;
    rising = rising && (i == 0 || l.clock[i].local_ms >= l.clock[i - 1].local_ms);
  }
  CHECK(steady && rising);
  // The recorder walks the script's loop: one path, his, a point a frame he is in, 64 units from
  // the centre.
  CHECK(l.paths.size() == 1 && l.paths[0].player == 0);
  CHECK(l.paths[0].points.size() >= 80 && l.paths[0].points.size() <= l.clock.size());
  for (const cl::TimelinePoint& p : l.paths[0].points) {
    const double dx = p.x - 128.0, dy = p.y - 192.0;
    CHECK_MSG(dx * dx + dy * dy > 62.0 * 62.0 && dx * dx + dy * dy < 66.0 * 66.0,
              std::to_string(p.x) + " " + std::to_string(p.y));
  }
}

TEST(the_same_match_as_a_client_recording_has_the_path_and_no_server_clock) {
  const cl::DemoScript s = cl::loop_script("halls", {128, 192, 24}, 64, 90);
  std::vector<uint8_t> rec;
  cl::ConvertNotes notes;
  std::string error;
  CHECK_MSG(
      cl::convert_demo(cl::write_single_demo(s), cl::DemoFormat::client, {}, rec, notes, error),
      error);
  std::vector<cl::DemoTimeline> lines;
  CHECK_MSG(cl::demo_timelines(rec, lines, error), error);
  CHECK(lines.size() == 1 && lines[0].format == cl::DemoFormat::client);
  CHECK(lines[0].clock.empty() && lines[0].map == "halls");
  CHECK(lines[0].paths.size() == 1 && lines[0].paths[0].points.size() >= 80);
}

TEST(a_printed_lines_key_is_the_same_in_every_view) {
  const std::string plain = "Thresh rides b2's rocket\n";
  std::string gold = plain;
  for (char& c : gold)
    if (c != '\n') c = static_cast<char>(static_cast<unsigned char>(c) | 0x80u);
  CHECK(cl::print_key(plain) == cl::print_key(gold));
  CHECK(cl::print_key(plain) == cl::print_key("Thresh rides b2's rocket"));
  CHECK(cl::print_key(plain) != cl::print_key("b2 rides Thresh's rocket\n"));
  CHECK(cl::frags_key(3, 7) == cl::frags_key(3, 7) && cl::frags_key(3, 7) != cl::frags_key(7, 3));
  CHECK(cl::frags_key(3, 7) != cl::frags_key(3, 8));
}

TEST(a_recording_of_every_view_and_bytes_that_are_none_are_refused_in_words) {
  std::vector<cl::DemoTimeline> lines;
  std::string error;
  CHECK(!cl::demo_timelines(cl::write_multiview_match(cl::highlight_match()), lines, error));
  CHECK_MSG(error.find("one player's own recording") != std::string::npos, error);
  CHECK(!cl::demo_timelines({1, 2, 3}, lines, error));
}

}  // namespace
