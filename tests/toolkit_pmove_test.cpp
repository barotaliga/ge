// Tests: the pmove row run through the shooter tool in this process, as ge runs its executable:
// the list becomes one text line a scenario, one scenario a table with its summary and the
// charts as written files, a refusal a finding whose next step is the tool's; the row hands the
// tool its words and flags, and a front door with no shooter tool refuses.
//
// ge:summary Tests: the pmove row over the shooter tool and the reading of its answer
// ge:keywords test toolkit pmove shooter answer table summary tool-runner refusal
// ge:skill agent-interface shooter testing
// ge:test tests/toolkit_pmove_test.cpp
#include <sstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/toolkit/pmove.hpp"
#include "shooter/pmove_tool.hpp"

using namespace ge::toolkit;

namespace {

ToolRun in_process(std::string_view, std::string_view name, const std::vector<std::string>& args) {
  ToolRun r;
  CHECK(name == "shooter");
  std::vector<const char*> argv{"shooter"};
  for (const std::string& a : args) argv.push_back(a.c_str());
  std::ostringstream out;
  r.code = ge::shooter::shooter_tool_main(static_cast<int>(argv.size()), argv.data(), out);
  r.output = out.str();
  return r;
}

Outcome run(std::vector<std::string> words,
            std::vector<std::pair<std::string, std::string>> flags = {}) {
  const Row* row = find_row("pmove");
  CHECK(row != nullptr);
  if (row == nullptr) return {};
  CHECK(row->tool == "shooter");
  Call c;
  c.words = std::move(words);
  c.flags = std::move(flags);
  // ctest runs a test in the build folder: the committed recording is named from the source's.
  c.flags.emplace_back("recording",
                       std::string(GE_SOURCE_DIR) + "/tests/golden/shooter_recording.txt");
  c.tool = in_process;
  return run_row(*row, c);
}

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

}  // namespace

TEST(no_scenario_lists_them_one_a_line) {
  const Outcome o = run({});
  CHECK(exit_of(o) == 0);
  CHECK(has(o.text, "  run_and_stop  ("));
  CHECK(has(o.text, "old_spectator") && has(o.text, "not on the engine's row"));
  CHECK(has(o.summary, "35 recorded scenarios"));
  CHECK(has(o.next, "ge pmove <scenario>"));
}

TEST(a_scenario_is_a_table_and_a_summary) {
  const Outcome o = run({"stairs_up"}, {{"every", "10"}});
  CHECK(exit_of(o) == 0);
  CHECK(has(o.text, "classic err"));
  CHECK(has(o.summary, "stairs_up, "));
  CHECK(has(o.summary, "every line within tolerance"));
  CHECK(o.findings.empty());
  CHECK(has(o.next, "--chart=build/pmove/stairs_up"));
  CHECK(has(o.result, "\"scenario\":\"stairs_up\""));
}

TEST(a_refusal_is_a_finding_with_the_tools_next_step) {
  const Outcome o = run({"no_such"});
  CHECK(exit_of(o) == 1);
  CHECK(has(o.findings.at(0).what, "no scenario 'no_such'"));
  CHECK(has(o.findings.at(0).next, "lists the recording's scenarios"));
  const Outcome usage = run({}, {{"every", "0"}});
  CHECK(exit_of(usage) == 2);
}

TEST(the_row_hands_the_tool_its_words_and_flags_and_no_tool_refuses) {
  const Row* row = find_row("pmove");
  CHECK(row != nullptr);
  if (row == nullptr) return;
  Call c;
  c.program = "ge";
  c.words = {"fall"};
  c.flags = {{"every", "2"}};
  std::vector<std::string> seen;
  c.tool = [&](std::string_view, std::string_view, const std::vector<std::string>& args) {
    seen = args;
    ToolRun r;
    r.output = "{\"error\":\"x\"}\n";
    r.code = 1;
    return r;
  };
  run_row(*row, c);
  CHECK((seen == std::vector<std::string>{"pmove", "fall", "--every=2"}));
  Call none;
  none.program = "fall_line_cli";
  const Outcome refused = run_row(*row, none);
  CHECK(exit_of(refused) == 2);
  CHECK(refused.findings.at(0).what == "fall_line_cli runs no shooter tool");
}
