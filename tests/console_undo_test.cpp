// Undo and redo: a typed line's settings are one step (a preset's many, an alias's, a line of
// several commands), undo puts them back and prints each, again goes further back, redo changes
// them again, a new step forgets what was undone, and a config's lines and the game's are no steps.
//
// ge:summary Tests undo and redo: a line's settings as one step, put back, changed again, printed
// ge:keywords test undo redo undo-step settings-history
// ge:skill console testing
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "console/preset.hpp"

using namespace ge::console;

namespace {

constexpr PresetRow kRows[] = {
    {"r_shade", "0 1"},
    {"r_scale", "0.5 1"},
};
constexpr PresetTable kTable{"r_quality", 2, kRows};

struct Fixture {
  Console con;
  Fixture() {
    Cvars& cv = con.cvars();
    cv.add({.name = "r_shade", .fallback = "1", .flags = kArchive, .kind = CvarKind::boolean});
    cv.add({.name = "r_scale", .fallback = "1", .flags = kArchive, .min = 0.25, .max = 1});
    cv.add({.name = "name", .fallback = "player", .flags = kArchive, .kind = CvarKind::text});
    add_preset_command(con, kTable, "the picture's quality");
  }
  std::string value(const char* name) { return con.cvars().find(name)->value; }
  // The last `n` lines printed, joined by newlines.
  std::string last(size_t n) {
    const std::vector<std::string>& out = con.output();
    std::string s;
    for (size_t i = out.size() - n; i < out.size(); ++i) s += (s.empty() ? "" : "\n") + out[i];
    return s;
  }
};

}  // namespace

TEST(a_preset_is_one_step_and_undo_prints_each_setting) {
  Fixture f;
  f.con.execute("r_quality 0");
  CHECK(f.value("r_shade") == "0" && f.value("r_scale") == "0.5");
  f.con.execute("undo");
  CHECK(f.value("r_shade") == "1" && f.value("r_scale") == "1");
  CHECK_MSG(
      f.last(3) == "Undid r_quality 0: 2 settings.\n  r_scale 1 (was 0.5)\n  r_shade 1 (was 0)",
      f.last(3));
  f.con.execute("redo");
  CHECK(f.value("r_shade") == "0" && f.value("r_scale") == "0.5");
  CHECK_MSG(
      f.last(3) == "Redid r_quality 0: 2 settings.\n  r_shade 0 (was 1)\n  r_scale 0.5 (was 1)",
      f.last(3));
}

TEST(undo_again_goes_further_back_and_a_new_step_forgets_the_undone) {
  Fixture f;
  f.con.execute("r_shade 0");
  f.con.execute("r_scale 0.5; name ranger");  // one line, one step
  f.con.execute("r_quality");                 // moves nothing: no step
  CHECK(f.con.undo_steps().size() == 2);
  f.con.execute("undo");
  CHECK(f.value("r_scale") == "1" && f.value("name") == "player" && f.value("r_shade") == "0");
  f.con.execute("undo");
  CHECK(f.value("r_shade") == "1");
  f.con.execute("undo");
  CHECK(f.con.output().back() == "Nothing to undo.");
  f.con.execute("redo");
  CHECK(f.value("r_shade") == "0" && f.con.redo_steps().size() == 1);
  f.con.execute("r_scale 0.25");  // a new step: the undone one is forgotten
  f.con.execute("redo");
  CHECK(f.con.output().back() == "Nothing to redo.");
  CHECK(f.value("name") == "player");
}

TEST(an_alias_is_the_step_of_the_line_that_ran_it) {
  Fixture f;
  f.con.execute("alias low \"r_shade 0; r_scale 0.5\"");
  f.con.execute("low");
  f.con.execute("undo");
  CHECK(f.value("r_shade") == "1" && f.value("r_scale") == "1");
  CHECK(f.last(3).starts_with("Undid low: 2 settings."));
}

TEST(a_setting_moved_and_back_in_one_line_is_no_step) {
  Fixture f;
  f.con.execute("r_shade 0; r_shade 1");
  CHECK(f.con.undo_steps().empty());
}

TEST(a_config_and_the_game_make_no_steps) {
  Fixture f;
  f.con.set_files(
      [](std::string_view name, std::string& text) {
        if (name != "config.cfg") return false;
        text = "r_shade 0\nr_scale 0.5\n";
        return true;
      },
      [](std::string_view, std::string_view) { return false; });
  f.con.exec_file("config.cfg");  // the host's exec at startup
  f.con.run();
  f.con.cvars().set("name", "bot", Source::code);
  f.con.append("r_scale 0.25", Source::local, {"command line", 0});
  f.con.run();
  CHECK(f.value("r_shade") == "0" && f.value("r_scale") == "0.25");
  CHECK(f.con.undo_steps().empty());
  f.con.execute("exec config.cfg");  // typed: a step
  CHECK(f.con.undo_steps().size() == 1);
}
