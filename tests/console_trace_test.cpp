// The trace: configs listed in the order they ran, with where they lie and what ran them; every
// place that set a setting listed with its value, the one in force marked, whatever stands over the
// others (a later file, the command line, a game's own value, a lock, a macro, a restart to come).
//
// ge:summary Tests cfg_trace: configs in order, every place that set a setting, the one in force
// ge:keywords test cfg_trace trace config-trace in-force provenance load-order
// ge:skill console testing
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cfg.hpp"
#include "console/console.hpp"
#include "console/preset.hpp"

using namespace ge::console;

namespace {

constexpr PresetRow kRows[] = {{"r_scale", "0.5 0.75"}};
constexpr PresetTable kTable{"r_quality", 2, kRows};

struct Fixture {
  std::map<std::string, std::string> files;
  Console con;
  Fixture() {
    con.set_files(
        [this](std::string_view name, std::string& text) {
          const auto it = files.find(std::string(name));
          if (it == files.end()) return false;
          text = it->second;
          return true;
        },
        [](std::string_view, std::string_view) { return false; });
    con.set_file_paths([](std::string_view name) { return "/games/" + std::string(name); });
    Cvars& cv = con.cvars();
    cv.add({.name = "r_scale", .fallback = "1", .flags = kArchive, .min = 0.25, .max = 1});
    cv.add({.name = "fov", .fallback = "90", .flags = kArchive, .min = 10, .max = 170});
    cv.add({.name = "sv_map", .fallback = "dm1", .flags = kLatch, .kind = CvarKind::text});
    cv.add({.name = "r_wall", .fallback = "0", .flags = kCheat});
    add_preset_command(con, kTable, "the picture's quality");
  }
  void begin(const std::vector<std::string>& line = {}) {
    start(con, client_order(con), line);
    con.clear_output();
  }
  // What `line` prints, its lines joined by newlines.
  std::string says(const std::string& line) {
    con.clear_output();
    con.execute(line, Source::local, {std::string(kTypedLine), 0});
    std::string s;
    for (const std::string& l : con.output()) s += (s.empty() ? "" : "\n") + l;
    return s;
  }
};

#define SAYS(f, line, want)                 \
  do {                                      \
    const std::string got = (f).says(line); \
    CHECK_MSG(got == (want), got);          \
  } while (0)

}  // namespace

TEST(the_configs_are_listed_in_the_order_they_ran) {
  Fixture f;
  f.files = {{"default.cfg", "fov 100\nr_scale 1\n"},
             {"config.cfg", "fov 110\n"},
             {"autoexec.cfg", "// mine\nexec video\n"},
             {"video.cfg", "r_scale 0.5\n"}};
  f.begin({"+set", "fov", "120"});
  f.con.execute("exec video", Source::local, {std::string(kTypedLine), 0});
  SAYS(f, "cfg_trace",
       "Configs read, in this order (a later one wins):\n"
       "  1. default.cfg: 2 settings (/games/default.cfg)\n"
       "  2. config.cfg: 1 setting (/games/config.cfg)\n"
       "  3. autoexec.cfg: 0 settings (/games/autoexec.cfg)\n"
       "  4. video.cfg, run by autoexec.cfg line 2: 1 setting (/games/video.cfg)\n"
       "  5. the command line: 1 setting\n"
       "  6. video.cfg, run from the console: 1 setting (/games/video.cfg)\n"
       "cfg_trace <name> shows every place that set a setting.");
}

// A game that finds its configs itself and runs their text.
TEST(a_config_the_host_runs_itself_is_listed) {
  Fixture f;
  f.con.append_file("shared.cfg", "/data/shared.cfg", "fov 105\nr_scale 1\n");
  f.con.run();
  SAYS(f, "cfg_trace",
       "Configs read, in this order (a later one wins):\n"
       "  1. shared.cfg: 2 settings (/data/shared.cfg)\n"
       "cfg_trace <name> shows every place that set a setting.");
}

TEST(a_startup_config_that_is_not_there_is_said) {
  Fixture f;
  f.begin();
  SAYS(f, "cfg_trace",
       "No config has been read.\n"
       "Looked for and not there: default.cfg, config.cfg, autoexec.cfg.\n"
       "cfg_trace <name> shows every place that set a setting.");
}

TEST(every_place_that_set_it_is_listed_and_the_one_in_force_marked) {
  Fixture f;
  SAYS(f, "cfg_trace fov", "fov is \"90\", its default.\n  > default: \"90\"");
  f.files = {{"default.cfg", "fov 100\n"}, {"config.cfg", "\nseta fov 110\n"}};
  f.begin({"+set", "fov", "120"});
  SAYS(f, "cfg_trace fov",
       "fov is \"120\", set by the command line.\n"
       "    default: \"90\"\n"
       "    1. default.cfg line 1: \"100\"\n"
       "    2. config.cfg line 2: \"110\"\n"
       "  > 3. the command line: \"120\"");
  f.says("fov 999");
  CHECK(f.says("cfg_trace FOV").find("  > 4. the console: \"999\"") != std::string::npos);
  CHECK(f.says("cfg_trace FOV").find("fov is \"170\", set by the console.") == 0);
}

TEST(what_set_it_is_named_when_it_was_not_a_plain_set) {
  Fixture f;
  f.files = {{"config.cfg", "r_quality 0\nalias half \"r_scale 0.6\"\nhalf\n"}};
  f.begin();
  f.con.cvars().set("r_scale", "0.7", Source::local);
  f.con.cvars().set("r_scale", "0.8", Source::local);
  f.con.cvars().set("r_scale", "0.9", Source::code);
  SAYS(f, "cfg_trace r_scale",
       "r_scale is \"0.9\", set by the game.\n"
       "    default: \"1\"\n"
       "    1. config.cfg line 1: \"0.5\" (by r_quality 0)\n"
       "    2. config.cfg line 3: \"0.6\" (by the alias half)\n"
       "    3. a menu or a start option: \"0.8\" (moved 2 times, the last shown)\n"
       "  > 4. the game: \"0.9\"");
}

TEST(a_games_own_value_stands_over_a_later_common_one) {
  Fixture f;
  f.con.cvars().set_scope("q2");
  f.files = {{"config.cfg", "set q2:fov 105\nset q1:fov 80\nfov 110\n"}};
  f.begin();
  SAYS(f, "cfg_trace fov",
       "fov is \"105\", set by config.cfg line 1.\n"
       "    default: \"90\"\n"
       "  > 1. config.cfg line 1: \"105\" (q2's own value)\n"
       "    2. config.cfg line 2: \"80\" (q1's own value)\n"
       "    3. config.cfg line 3: \"110\" (under q2's own value)");
  f.con.cvars().set_scope("q1");
  CHECK(f.says("cfg_trace fov").find("fov is \"80\", set by config.cfg line 2.") == 0);
  f.con.cvars().set_scope("q3");
  CHECK(f.says("cfg_trace fov").find("fov is \"110\", set by config.cfg line 3.") == 0);
}

TEST(a_lock_a_macro_and_a_restart_are_said) {
  Fixture f;
  f.files = {{"config.cfg", "fov 100\nsv_map dm2\nr_wall 1\n"}};
  f.begin();
  SAYS(f, "cfg_trace sv_map",
       "sv_map is \"dm1\", its default.\n"
       "  > default: \"dm1\"\n"
       "    1. config.cfg line 2: \"dm2\" (after a restart)");
  f.con.cvars().apply_latched();
  CHECK(f.says("cfg_trace sv_map").find("sv_map is \"dm2\", set by config.cfg line 2.") == 0);
  CHECK(f.says("cfg_trace r_wall").find("1. config.cfg line 3: \"1\" (not taken: ") !=
        std::string::npos);
  ge::console::CvarLock lock;
  lock.owner = "duel";
  lock.why = "fov is held by the duel.";
  lock.value = "90";
  f.con.cvars().lock("fov", lock);
  f.says("fov 120");
  SAYS(f, "cfg_trace fov",
       "fov is \"90\". fov is held by the duel.\n"
       "    default: \"90\"\n"
       "    1. config.cfg line 1: \"100\"\n"
       "    2. the console: \"120\" (not taken: fov is held by the duel.)");
  f.con.cvars().unlock("duel");
  CHECK(f.says("cfg_trace fov").find("fov is \"120\", set by the console.") == 0);
  std::string error;
  CHECK(f.con.cvars().add_meta("sv_fast", {{"1", {{"r_scale", "0.5"}}}}, error));
  f.says("sv_fast 1");
  CHECK(f.says("cfg_trace r_scale").find("r_scale is \"0.5\", set by sv_fast 1.") == 0);
}

TEST(a_saved_value_waits_for_its_setting) {
  Fixture f;
  f.files = {{"config.cfg", std::string(kSavedHeader) + "\nhud_late 7\n"}};
  f.begin();
  SAYS(f, "cfg_trace hud_late",
       "The game has no setting called hud_late now. It was set by:\n"
       "    1. config.cfg line 2: \"7\" (kept for when the game has this setting)");
  f.con.cvars().add({.name = "hud_late", .fallback = "1", .max = 5});
  CHECK(f.says("cfg_trace hud_late").find("hud_late is \"5\", set by config.cfg line 2.") == 0);
}

TEST(other_names_and_unknown_ones) {
  Fixture f;
  f.con.cvars().add_synonym("cg_fov", "fov");
  f.says("cg_fov 95");
  CHECK(f.says("cfg_trace cg_fov").find("  > 1. the console: \"95\" (as cg_fov)") !=
        std::string::npos);
  SAYS(f, "cfg_trace fovv", "There is no setting called fovv. Did you mean fov?");
  SAYS(f, "cfg_trace r_quality",
       "r_quality is not a setting: cfg_trace follows settings, and \"type r_quality\" says what "
       "it is.");
}

TEST(a_file_in_a_search_folder_is_shown_with_its_whole_path) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_console_trace_test";
  fs::create_directories(dir);
  std::ofstream(dir / "mine.cfg") << "fov 100\n";
  Console con;
  con.set_search_path({dir / "none", dir});
  con.execute("exec mine");
  CHECK(con.trace().reads().size() == 1);
  CHECK(con.trace().reads()[0].path == (fs::absolute(dir) / "mine.cfg").string());
  fs::remove_all(dir);
}
