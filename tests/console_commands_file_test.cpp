// A console fed by a file (engine/console/commands_file.hpp): the lines there at the start are
// old, whole lines only, a half line waits for its newline, a file cut shorter starts again.
//
// ge:summary Tests the console fed by a file: old lines skipped, whole lines, a cut file
// ge:keywords test commands-file commands_added commands_file_open console-file
// ge:skill console testing
#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "console/commands_file.hpp"
#include "console/console.hpp"

namespace fs = std::filesystem;
namespace gc = ge::console;

namespace {

void append(const fs::path& p, const std::string& text) {
  std::ofstream(p, std::ios::app | std::ios::binary) << text;
}

}  // namespace

TEST(only_whole_lines_added_after_the_start_are_run) {
  const fs::path p = fs::temp_directory_path() / "ge_console_commands_file.txt";
  fs::remove(p);
  append(p, "old line\n");
  gc::CommandsFile f = gc::commands_file_open(p.string());
  CHECK(gc::commands_added(f).empty());  // what was there is old
  append(p, "sv_bots 4\nsay hel");
  CHECK_MSG(gc::commands_added(f) == "sv_bots 4\n", "the whole line only");
  CHECK(gc::commands_added(f).empty());  // the half line waits
  append(p, "lo\n");
  CHECK(gc::commands_added(f) == "say hello\n");
  // Cut shorter (a launcher started it again): read from its start.
  std::ofstream(p, std::ios::trunc | std::ios::binary) << "map dm6\n";
  CHECK(gc::commands_added(f) == "map dm6\n");
  fs::remove(p);
}

TEST(no_file_and_a_missing_file_answer_nothing) {
  gc::CommandsFile none = gc::commands_file_open("");
  CHECK(gc::commands_added(none).empty());
  const fs::path p = fs::temp_directory_path() / "ge_console_commands_missing.txt";
  fs::remove(p);
  gc::CommandsFile f = gc::commands_file_open(p.string());
  CHECK(gc::commands_added(f).empty());
  append(p, "echo here\n");  // made later: every line is new
  CHECK(gc::commands_added(f) == "echo here\n");
  fs::remove(p);
}

TEST(the_feed_runs_added_lines_on_the_console_four_times_a_second_at_most) {
  const fs::path p = fs::temp_directory_path() / "ge_console_commands_feed.txt";
  fs::remove(p);
  append(p, "");
  ge::console::Console con;
  std::string bots;
  con.add_command("sv_bots", "",
                  [&bots](ge::console::Console&, const ge::console::Args& a) { bots = a[1]; });
  gc::CommandsFeed feed{gc::commands_file_open(p.string())};
  append(p, "sv_bots 4\n");
  feed.feed(con, 1'000'000'000);
  con.run();
  CHECK(bots == "4");
  append(p, "sv_bots 6\n");
  feed.feed(con, 1'100'000'000);  // a tenth of a second on: not looked at yet
  con.run();
  CHECK(bots == "4");
  feed.feed(con, 1'250'000'000);
  con.run();
  CHECK(bots == "6");
  fs::remove(p);
}
