// nQuake's configs as a preset (games/shooters_edge/games/q1/client/nquake.hpp): the pack compiled
// in, run with only its own files found and in nQuake's first-start order, the console's keys kept,
// the player's files read for `cfg_nquake`, and the start's two moments.
//
// ge:summary Tests nQuake's preset: the pack, its run, cfg_nquake read off the player's files
// ge:keywords nquake cfg_nquake preset with_files first-start
// ge:skill console shooter
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "camera/cvars.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/window/home_preset.hpp"
#include "shooters_edge/games/q1/client/nquake.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace con = ge::console;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f << text;
}

// A console with the player's own files of the pack's names, and a setting nQuake sets.
void player_console(con::Console& c) {
  c.cvars().add({.name = "sensitivity", .fallback = "3", .flags = con::kArchive});
  c.cvars().add({.name = "cfg_nquake", .fallback = "0", .flags = con::kArchive});
  const std::map<std::string, std::string> files = {{"configs/config.cfg", "sensitivity 12"},
                                                    {"autoexec.cfg", "echo the player's"}};
  c.set_files(
      [files](std::string_view name, std::string& text) {
        const auto it = files.find(std::string(name));
        if (it == files.end()) return false;
        text = it->second;
        return true;
      },
      [](std::string_view, std::string_view) { return true; });
}

double sensitivity(const con::Console& c) { return c.cvars().find("sensitivity")->number; }

}  // namespace

TEST(the_pack_holds_the_four_files_of_the_first_start) {
  std::vector<std::string> names;
  for (const cl::NquakeFile& f : cl::nquake_files()) {
    names.emplace_back(f.name);
    CHECK(!f.text.empty());
  }
  CHECK(names == (std::vector<std::string>{"autoexec.cfg", "nquake_default.cfg",
                                           "configs/config.cfg", "configs/preset.cfg"}));
  CHECK(cl::nquake_files()[0].text.find("exec nquake_default.cfg") != std::string_view::npos);
  CHECK(cl::nquake_files()[1].text.find("unbindall") != std::string_view::npos);
}

// The chain runs from the pack alone: its `exec configs/config.cfg` finds the pack's (which marks
// the first start), never the player's of that name, so the defaults and the preset run.
TEST(the_pack_runs_as_on_the_first_start_from_its_own_files) {
  con::Console c;
  player_console(c);
  c.binds().set(con::BindMode::game, "nonus", "toggleconsole");
  c.add_command("+zoom", "Narrows the view.", [](con::Console&, const con::Args&) {
  });  // the game's own: nQuake's alias passed over
  const int passed_over = cl::run_nquake(c);
  CHECK(sensitivity(c) == 7.4);  // nquake_default.cfg's, not the player's 12
  CHECK(c.binds().get(con::BindMode::game, "w") == "+forward");           // configs/preset.cfg's
  CHECK(c.binds().get(con::BindMode::game, "nonus") == "toggleconsole");  // kept over unbindall
  CHECK(passed_over > 0);       // its client's own settings, passed over quietly
  CHECK(c.problems().empty());  // nor is an alias of the game's own command's name refused
  for (const std::string& line : c.output()) CHECK(line != "the player's");
  // The player's files are found again after.
  c.exec_file("autoexec.cfg");
  while (c.pending()) c.run();
  CHECK(!c.output().empty() && c.output().back() == "the player's");
}

TEST(cfg_nquake_is_the_last_line_of_the_player_s_files_that_sets_it) {
  const fs::path dir = fs::temp_directory_path() / "ge_nquake_test";
  ge::test::clear_dir(dir);
  write(dir / "series.cfg", "seta cfg_nquake \"1\"\n");
  write(dir / "own.cfg", "// nothing about it\nfov 100\n");
  write(dir / "off.cfg", "set cfg_nquake 0; fov 90\n");
  const std::vector<fs::path> on = {dir / "series.cfg", dir / "missing.cfg", dir / "own.cfg"};
  CHECK(cl::nquake_in_files(on));
  const std::vector<fs::path> off = {dir / "series.cfg", dir / "off.cfg"};
  CHECK(!cl::nquake_in_files(off));
  const std::vector<fs::path> none = {dir / "own.cfg"};
  CHECK(!cl::nquake_in_files(none));
  CHECK(cl::nquake_in_files(none, true));
  ge::test::clear_dir(dir);
}

// Before the player's files when they hold it on (their settings then win); turned on later, the
// pack laid under the settings they changed, once, and again only after it was turned off.
TEST(the_preset_runs_under_the_player_s_files_or_over_once_turned_on) {
  const fs::path dir = fs::temp_directory_path() / "ge_nquake_preset_test";
  ge::test::clear_dir(dir);
  write(dir / "config.cfg", "cfg_nquake 1\n");
  const std::vector<fs::path> files = {dir / "config.cfg"};
  {
    con::Console c;
    player_console(c);
    cl::NquakePreset p;
    p.under_player(c, files);
    CHECK(p.laid && sensitivity(c) == 7.4);
    c.cvars().set("sensitivity", "5", con::Source::local);  // the player's own config after it
    p.on = true;
    p.check(c);  // already under them: not again
    CHECK(sensitivity(c) == 5);
  }
  {
    con::Console c;
    player_console(c);
    cl::NquakePreset p;
    p.under_player(c, {});  // the player's files never turned it on
    CHECK(!p.laid && sensitivity(c) == 3);
    p.check(c);
    CHECK(sensitivity(c) == 3);
    p.on = true;  // turned on in the console
    p.check(c);
    CHECK(p.laid && sensitivity(c) == 7.4);
    CHECK(c.output().back() == "nQuake's settings are loaded.");
    c.cvars().set("sensitivity", "5", con::Source::local);
    p.check(c);
    CHECK(sensitivity(c) == 5);
    p.on = false;
    p.check(c);
    p.on = true;
    p.check(c);                  // off and on again: laid again
    CHECK(sensitivity(c) == 5);  // laid again, under the player's own
  }
  ge::test::clear_dir(dir);
}

// Turned on while playing, the pack is a baseline: its values are the game's defaults, by its own
// names too, nothing of it is saved as the player's, and what they changed before or after stands.
TEST(the_pack_turned_on_in_play_changes_the_defaults_alone) {
  con::Console c;
  player_console(c);
  for (const char* name : {"r_muzzleflash", "v_bob", "cl_maxfps"})
    c.cvars().add({.name = name, .fallback = "1", .flags = con::kArchive});
  c.cvars().add_synonym("cl_muzzleflash", "r_muzzleflash");
  c.cvars().add_synonym("cl_bob", "v_bob");
  c.cvars().set_scope("id1");
  c.cvars().begin_defaults();
  c.append("cl_maxfps 72", con::Source::local, {"default.cfg", 1});
  c.append("shipped_one 4", con::Source::local, {"default.cfg", 2});
  (void)c.run();
  c.cvars().keep_defaults();
  c.binds().keep_defaults();
  c.execute("sensitivity 5; v_bob 0.5; bind w +jump");
  cl::NquakePreset p;
  p.on = true;
  p.check(c);
  const auto value = [&c](std::string_view name) { return c.cvars().find(name)->number; };
  CHECK(sensitivity(c) == 5 && value("v_bob") == 0.5);  // theirs, over the pack's
  CHECK(c.binds().get(con::BindMode::game, "w") == "+jump");
  CHECK(value("r_muzzleflash") == 0 && value("cl_maxfps") == 308);  // the pack's
  CHECK(c.cvars().find("r_muzzleflash")->is_default());
  CHECK(c.cvars().find("r_muzzleflash")->shipped_by == "nQuake");
  CHECK(c.cvars().find("r_muzzleflash")->scoped.empty());
  const std::string saved = c.save_text();
  CHECK_MSG(saved.find("muzzleflash") == std::string::npos, saved);
  CHECK(saved.find("maxfps") == std::string::npos && saved.find("+forward") == std::string::npos);
  CHECK(saved.find("sensitivity") != std::string::npos);
  c.execute("r_muzzleflash 1");  // theirs from here on, though the game's own files said 1 too
  CHECK(value("r_muzzleflash") == 1);
  CHECK(c.save_text().find("r_muzzleflash") != std::string::npos);
}

// An older save kept nQuake's values as the player's (`seta id1:<name>`). With the pack off they
// go; another value, and the same one chosen since (`set id1:<name>`), stay.
TEST(what_an_older_save_kept_of_the_pack_goes_while_it_is_off) {
  con::Console c;
  player_console(c);
  for (const char* name : {"r_muzzleflash", "v_bob", "cl_maxfps"})
    c.cvars().add({.name = name, .fallback = "1", .flags = con::kArchive});
  c.cvars().add_synonym("cl_muzzleflash", "r_muzzleflash");
  c.cvars().set_scope("id1");
  c.append("seta id1:r_muzzleflash 0", con::Source::local, {"config.cfg", 1});
  c.append("set id1:cl_maxfps 308", con::Source::local, {"config.cfg", 2});
  c.append("seta id1:v_bob 0.7", con::Source::local, {"config.cfg", 3});
  (void)c.run();
  const auto value = [&c](std::string_view name) { return c.cvars().find(name)->number; };
  CHECK(value("r_muzzleflash") == 0 && value("cl_maxfps") == 308 && value("v_bob") == 0.7);
  cl::NquakePreset p;
  p.check(c);
  CHECK(value("r_muzzleflash") == 1 && value("cl_maxfps") == 308 && value("v_bob") == 0.7);
  c.append("seta id1:r_muzzleflash 0", con::Source::local, {"config.cfg", 1});
  (void)c.run();
  p.check(c);  // once a reading of the player's files, not once a frame
  CHECK(value("r_muzzleflash") == 0);
  p.under_player(c, {});
  p.check(c);
  CHECK(value("r_muzzleflash") == 1);
}

// Earlier builds' pack gave the bob no length, kept as the setting's least: with the bob on, the
// eye shook twenty times a second as the player walked. nQuake has no bob, and the length it says
// now is Quake's own; what an older save kept goes, with the pack on or off.
TEST(nquake_has_no_bob_and_an_older_save_s_never_shakes_the_walk) {
  for (const bool on : {true, false}) {
    con::Console c;
    player_console(c);
    ge::camera::CameraCvars camera;
    cl::add_view_camera_cvars(c.cvars(), camera);
    c.cvars().add_synonym("cl_bob", "v_bob");
    c.cvars().add_synonym("cl_bobcycle", "v_bob_cycle");
    c.cvars().add_synonym("cl_bobup", "v_bob_up");
    c.cvars().set_scope("id1");
    c.append("seta id1:v_bob 0\nseta id1:v_bob_cycle 0.05\nseta id1:v_bob_up 0.01\n",
             con::Source::local, {"config.cfg", 1});
    (void)c.run();
    CHECK(camera.bob == 0 && camera.bobcycle == 0.05);
    cl::NquakePreset p;
    p.on = on;
    p.check(c);
    CHECK(camera.bob == (on ? 0 : 0.02) && camera.bobcycle == 0.6 && camera.bobup == 0.5);
    c.execute("v_bob 0.02; v_bob_cycle 0");  // no length asked for: no bob
    cl::ViewState eyes;
    cl::apply_view_cvars(camera, eyes);
    CHECK(eyes.row.bob == 0);
  }
}

// Another game's settings run with Quake's setting held in the shared config: the pack stays out of
// it. Back in Quake it runs again, each time, and the player's own choice stands over it.
TEST(the_preset_keeps_to_quake_and_under_the_player_s_choices_at_a_game_change) {
  const fs::path dir = fs::temp_directory_path() / "ge_nquake_change_test";
  ge::test::clear_dir(dir);
  write(dir / "config.cfg", "cfg_nquake 1\n");
  const std::vector<fs::path> files = {dir / "config.cfg"};
  const ge::classic::content::Profile& content = ge::classic::content::kProfiles[0];
  cl::NquakePreset p;
  p.on = true;
  con::Console other;  // no `cfg_nquake` here
  other.cvars().add({.name = "sensitivity", .fallback = "3", .flags = con::kArchive});
  p.under_player(other, files);
  p.check(other);
  CHECK(!p.laid && sensitivity(other) == 3);

  con::Console c;
  player_console(c);
  c.cvars().set("cfg_nquake", "1", con::Source::local);
  c.append("sleep 5\n");  // a script waiting meanwhile holds nothing of the pack back
  (void)c.run();
  cl::run_game_settings(c, dir.string(), "id1", content, p.under(c));
  CHECK(p.laid && sensitivity(c) == 7.4);
  const std::string key = c.binds().get(con::BindMode::game, "e");
  CHECK(!key.empty());
  c.cvars().set("sensitivity", "5", con::Source::local);
  c.binds().set(con::BindMode::game, "e", "");
  for (const char* defaults : {"1", "0"}) {  // the game's own files read or not
    c.cvars().add({.name = "fs_default", .fallback = "1"});
    c.cvars().set("fs_default", defaults, con::Source::local);
    cl::run_game_settings(c, dir.string(), "id1", content, p.under(c));
    p.check(c);
    CHECK_MSG(sensitivity(c) == 5, defaults);
  }
  ge::test::clear_dir(dir);
}

// The window keeps the home game's pack through its client row: in a build of every game, Quake's
// nQuake pack, laid once its switch is on.
TEST(the_window_s_home_preset_is_quake_s_nquake_pack) {
  con::Console c;
  player_console(c);
  cl::HomePreset p;
  CHECK(p.on() != nullptr && !*p.on());
  CHECK(static_cast<bool>(p.under(c)));
  p.check(c);
  CHECK(sensitivity(c) == 3);
  CHECK(!p.plays_match(c));
  *p.on() = true;
  p.check(c);
  CHECK(sensitivity(c) == 7.4);
  CHECK(p.plays_match(c));  // a map named with no rules set is a deathmatch
  con::Console other;       // a game without the setting
  CHECK(!p.plays_match(other));
}

// The welcome and help it prints read the glyph escapes (Quake turns con_escapes on): no caret
// or `$x20` left in a line, the second set's letters and the spaces in their place, the columns
// lined up.
TEST(the_welcome_reads_its_escapes_and_lines_up) {
  con::Console c;
  player_console(c);
  c.execute("con_escapes 1");
  cl::run_nquake(c);
  c.execute("bots");
  std::vector<std::string> help;
  for (const std::string& line : c.output()) {
    CHECK_MSG(line.find('^') == std::string::npos && line.find("$x") == std::string::npos, line);
    if (line.find(" - ") != std::string::npos && !line.empty() && line[0] == '\xc3')
      help.push_back(line);
  }
  CHECK_MSG(help.size() == 5, std::to_string(help.size()));  // maps, bots, graphics, teamsays,
                                                             // weapons
  const auto column = [](const std::string& line) {          // glyphs before the dash, not bytes
    size_t n = 0;
    for (size_t i = 0; i < line.find(" - "); i++) n += (line[i] & 0xC0) != 0x80;
    return n;
  };
  for (const std::string& line : help)  // weapons: the dash in one column
    CHECK_MSG(column(line) == column(help.front()), line);
}
