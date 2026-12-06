// Tests: the shooter tool's `pmove` over the committed recording: the list names every
// scenario; one scenario answers its worst errors within the tolerance, keeps the worst line in a
// thinned table and writes its three charts as SVG and PNG; a missing scenario, a missing
// recording and a bad flag are refusals with their exit codes.
//
// ge:summary Tests: the pmove command's list, one scenario's table and charts, its refusals
// ge:keywords test shooter pmove tool recording scenario chart refusal
// ge:skill shooter testing
// ge:test tests/shooter_pmove_tool_test.cpp
#include <algorithm>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/json_read.hpp"
#include "shooter/pmove_tool.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;

namespace {

int run(std::vector<std::string> args, ge::core::FlatJson& m) {
  // ctest runs a test in the build folder: the committed recording is named from the source's.
  if (std::none_of(args.begin(), args.end(),
                   [](const std::string& a) { return a.starts_with("--recording="); }))
    args.push_back("--recording=" + std::string(GE_SOURCE_DIR) +
                   "/tests/golden/shooter_recording.txt");
  std::vector<const char*> argv{"shooter"};
  for (const std::string& a : args) argv.push_back(a.c_str());
  std::ostringstream out;
  const int code = ge::shooter::shooter_tool_main(static_cast<int>(argv.size()), argv.data(), out);
  std::string error;
  m.clear();
  CHECK(ge::core::read_flat(out.str(), m, error, true));
  return code;
}

}  // namespace

TEST(the_list_names_every_recorded_scenario) {
  ge::core::FlatJson m;
  CHECK((run({"pmove"}, m)) == (0));
  CHECK((m["scenarios.0.name"].text) == (std::string("run_and_stop")));
  CHECK(m.contains("scenarios.34.name"));
  CHECK(m["scenarios.0.row"].boolean);
}

TEST(a_scenario_answers_its_worst_errors_a_thinned_table_and_three_charts) {
  const fs::path dir = fs::temp_directory_path() / "ge_shooter_pmove_tool_test";
  ge::test::clear_dir(dir);
  ge::core::FlatJson m;
  CHECK((run({"pmove", "strafe_jump", "--chart=" + (dir / "sj").string()}, m)) == (0));
  CHECK((m["scenario"].text) == (std::string("strafe_jump")));
  CHECK((m["classic.failed"].number) == (0.0));
  CHECK(m["classic.worst_position"].number <= 0.01);
  CHECK(m["row_covers"].boolean);
  CHECK((m["row_run.failed"].number) == (0.0));
  // The table keeps about 40 lines, the last and the classic move's worst among them.
  int lines = 0;
  bool worst_kept = false;
  while (m.contains("lines." + std::to_string(lines) + ".cmd")) {
    if (m["lines." + std::to_string(lines) + ".cmd"].number ==
        m["classic.worst_position_cmd"].number)
      worst_kept = true;
    lines++;
  }
  CHECK(lines > 1 && lines <= 46);
  CHECK(worst_kept);
  for (const char* v : {"top", "side", "error"})
    for (const char* ext : {".svg", ".png"})
      CHECK(fs::file_size(dir / (std::string("sj-") + v + ext)) > 100);
  CHECK((m["charts.5"].text.empty()) == (false));
  ge::test::clear_dir(dir);
}

TEST(every_keeps_one_line_in_n) {
  ge::core::FlatJson m;
  CHECK((run({"pmove", "run_and_stop", "--every=1"}, m)) == (0));
  CHECK((m["every"].number) == (1.0));
  CHECK(m.contains("lines." + std::to_string(static_cast<int>(m["commands"].number) - 1) + ".cmd"));
}

TEST(a_missing_scenario_or_recording_and_a_bad_flag_are_refused) {
  // What is asked for and is not there fails (1) and says what; what is asked wrongly is a usage
  // fault (2).
  const struct {
    std::vector<std::string> words;
    int exit;
    const char* says;
  } refusals[] = {
      {{"pmove", "no_such"}, 1, "no scenario 'no_such'"},
      {{"pmove", "--recording=/no/such/file.txt"}, 1, "cannot read the recording"},
      {{"pmove", "--every=0"}, 2, nullptr},
      {{"pmove", "--colour=red"}, 2, nullptr},
      {{"jump"}, 2, nullptr},
  };
  for (const auto& refusal : refusals) {
    ge::core::FlatJson answer;
    CHECK(run(refusal.words, answer) == refusal.exit);
    if (refusal.says != nullptr)
      CHECK(answer["error"].text.find(refusal.says) != std::string::npos);
  }
}
