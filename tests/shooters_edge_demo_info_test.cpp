// The demo watcher's table of every player and the player picked by name
// (games/shooters_edge/client/demos/demo_info.hpp), and a timedemo's record for timedemo.log
// (timedemo.hpp's bench_dump_record): the rows in slot order with their codes filled and padded,
// the header's words, unknown codes dropped, nothing for a one-player demo; names made plain and
// searched; the record's shape.
//
// ge:summary Tests: demo_info's rows and header, the timedemo log
// ge:keywords test demo_info demo_info_setup header padding
// ge:keywords timedemo-log
// ge:skill shooter replay testing
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/demos/demo_info.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;

namespace {

cl::Demo opened(const cl::MatchScript& m) {
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_multiview_match(m), d, error), error.c_str());
  for (int i = 0; i < 3; i++) cl::next_frame(d, error);
  return d;
}

}  // namespace

TEST(demo_info_lists_every_player_in_slot_order_with_the_codes_filled) {
  ge::console::Console con{false};
  const cl::Demo d = opened(cl::highlight_match());
  const std::vector<ge::replay::RosterLine> rows =
      cl::demo_info_lines(d, "%-6n|%4h|%f|%Q|", false, con, nullptr);
  CHECK_MSG(rows.size() == 4, std::to_string(rows.size()));
  const cl::DemoState& s = d.state;
  for (size_t i = 0; i < rows.size(); i++) {
    std::string name = s.names[i];
    name.resize(std::max<size_t>(name.size(), 6), ' ');
    const std::string health = std::to_string(d.player_stats[i][cl::kStatHealth]);
    std::string want = name;
    want += '|';
    want.append(4 - std::min<size_t>(4, health.size()), ' ');
    want += health;
    want += '|';
    want += std::to_string(s.frags[i]);
    want += "||";  // %Q dropped
    CHECK_MSG(rows[i].text == want && !rows[i].heading, rows[i].text + " / " + want);
  }
  const std::vector<ge::replay::RosterLine> head =
      cl::demo_info_lines(d, "%-6n %h %W %", true, con, nullptr);
  CHECK(head.size() == 5 && head[0].heading && head[0].text == "Nick   Health Best Weap. ");
  // The default reads the place (someplace with no names) and the weapon in hand.
  const std::vector<ge::replay::RosterLine> plain =
      cl::demo_info_lines(d, cl::kMvdInfoSetup, false, con, nullptr);
  CHECK_MSG(plain[0].text.find(s.names[0] + " \x10") == 0, plain[0].text);
  // Not a multiview demo: nothing.
  cl::Demo single = d;
  single.state.format = cl::DemoFormat::single;
  CHECK(cl::demo_info_lines(single, "%n", true, con, nullptr).empty());
}

TEST(a_timedemo_s_result_is_kept_as_a_small_xml_record) {
  cl::BenchStats st;
  st.frames = 1234;
  st.seconds = 12.5;
  st.avg_fps = 98.72;
  const std::string r =
      cl::bench_dump_record("demo1 <x>", "640x480 \"lavapipe\"", st, "2026-11-21T06:00:00");
  CHECK_MSG(r.rfind("<timedemo date=\"2026-11-21T06:00:00\">\n", 0) == 0, r);
  CHECK(r.find("hardware=\"640x480 &quot;lavapipe&quot;\"") != std::string::npos);
  CHECK(r.find("<demo name=\"demo1 &lt;x&gt;\"/>") != std::string::npos);
  CHECK(r.find("<result frames=\"1234\" time=\"PT12.500000S\" fps=\"98.720000\"/>") !=
        std::string::npos);
  CHECK(r.size() > 20 && r.substr(r.size() - 12) == "</timedemo>\n");
  const std::filesystem::path log = std::filesystem::temp_directory_path() / "ge_se_timedemo.log";
  std::filesystem::remove(log);
  std::string error;
  CHECK(cl::bench_dump(log, r, error) && cl::bench_dump(log, r, error));
  CHECK(std::filesystem::file_size(log) == 2 * r.size());
  CHECK(!cl::bench_dump(log / "no" / "such", r, error) && !error.empty());
  CHECK(cl::local_date_now().size() == 19);
}
