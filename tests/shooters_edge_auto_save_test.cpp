// The window's own saves by `cfg_save_auto` (client/window/settings.hpp `auto_save_settings`):
// nothing at 0, the config in force at 1, each game's own config at 2 with another game loaded
// after it, and the choice itself in the series' config whatever game is loaded and whichever
// config it has.
//
// ge:summary Tests the window's unasked saves by cfg_save_auto over a game change and a restart
// ge:keywords test cfg_save_auto auto-save auto_save_settings save-on-exit per-game-config
// ge:skill shooter console testing
// ge:test games/shooters_edge/client/window/settings.hpp
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/auto_save.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/game_configs.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;
namespace gc = ge::console;

namespace {

std::string read(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool has(const fs::path& file, std::string_view text) {
  return read(file).find(text) != std::string::npos;
}

// A player's data folder, kept from one run of the window to the next.
struct Player {
  fs::path data;
  std::vector<fs::path> series;
  explicit Player(const char* name) : data(fs::temp_directory_path() / name) {
    ge::test::clear_dir(data);
    series = cl::series_settings_files(data.string(), "");
  }
  ~Player() { ge::test::clear_dir(data); }
  fs::path config(const char* game) const {
    return data / game / "settings" / ge::classic::game_config_name(game);
  }
};

// One run of the window: its console, started in `game`.
struct Window {
  Player& player;
  gc::Console con;
  cl::BaseGame base;
  std::string game;
  Window(Player& p, const char* start) : player(p), game(start) {
    con.cvars().add({.name = "sensitivity", .fallback = "3", .flags = gc::kArchive});
    cl::add_auto_save_setting(con, player.series);
    (void)cl::bind_base_game(con.cvars(), &base);
    in(start);
    cl::run_global_settings(con, player.data.string(), game, {player.series, {}, {}});
    ge::classic::run_game_config(con);
  }
  void in(const char* now) {
    game = now;
    con.cvars().set_scope(now);
    con.set_search_path({player.data / now / "settings"});
  }
  void type(const std::string& line) {
    con.append(line, gc::Source::local, {.file = std::string(gc::kTypedLine), .line = 1});
    for (int f = 0; f < gc::kMaxFrames && con.pending(); ++f) con.run();
  }
  void save() { CHECK(cl::auto_save_settings(con, player.series.back())); }
  // Another game loaded, in the window's order (client/window/main_calls.cpp).
  void play(const char* next) {
    save();
    const bool left_own = ge::classic::has_game_config(con);
    in(next);
    if (left_own) cl::run_global_settings(con, player.data.string(), game, {player.series, {}, {}});
    ge::classic::run_game_config(con);
    con.cvars().set(cl::kBaseGame, next, gc::Source::code);
    save();
  }
  std::string value(std::string_view name) const { return con.cvars().find(name)->value; }
};

}  // namespace

TEST(at_0_nothing_is_saved_unasked_but_the_choice) {
  Player p("ge_se_auto_save_off");
  {
    Window w(p, "id1");
    w.type("cfg_save_auto 0");
    w.type("sensitivity 7");
    w.con.cvars().set(cl::basedir_setting("q2"), "/games/two", gc::Source::local);
    w.play("baseq2");
    w.save();
  }
  CHECK(!fs::exists(p.config("id1")) && !fs::exists(p.config("baseq2")));
  CHECK(!fs::exists(p.data / "id1" / "settings" / "config.cfg"));
  CHECK_MSG(read(p.series[0]) == "cfg_save_auto \"0\"\n", read(p.series[0]));
  CHECK(has(p.data / "games" / "q2.cfg", "/games/two"));  // a game added is kept
  Window w(p, "id1");
  CHECK(w.value("cfg_save_auto") == "0" && w.value("sensitivity") == "3");
  w.type("sensitivity 7");
  CHECK(cl::save_settings(w.con, p.series[0]));  // asked for by name
  CHECK(Window(p, "id1").value("sensitivity") == "7");
}

TEST(at_1_every_game_shares_the_series_config) {
  Player p("ge_se_auto_save_yes");
  Window w(p, "id1");
  CHECK(w.value("cfg_save_auto") == "1");
  w.type("sensitivity 7");
  w.play("baseq2");
  CHECK(w.value("sensitivity") == "7");
  CHECK(has(p.series[0], "sensitivity \"7\"") && !fs::exists(p.config("id1")));
}

TEST(at_2_each_game_keeps_its_own_settings) {
  Player p("ge_se_auto_save_game");
  Window w(p, "baseq2");
  w.con.cvars().set(cl::kBaseGame, "baseq2", gc::Source::code);
  w.type("cfg_save_auto 2");
  w.type("sensitivity 7");
  w.play("id1");
  CHECK(w.value("sensitivity") == "3");  // Quake II's own
  CHECK(has(p.config("baseq2"), "sensitivity \"7\""));
  w.type("sensitivity 5");
  w.play("baseq2");
  CHECK(w.value("sensitivity") == "7");
  // The series' config: the choice and the game played, nothing of a game's.
  CHECK(!has(p.series[0], "sensitivity"));
  CHECK(has(p.series[0], "cfg_save_auto \"2\"") && has(p.series[0], "fs_basegame \"baseq2\""));
  for (const char* game : {"id1", "baseq2"})
    CHECK(!has(p.config(game), "cfg_save_auto") && !has(p.config(game), "fs_basegame"));
  CHECK(Window(p, "id1").value("sensitivity") == "5");
}

TEST(the_choice_made_in_one_game_holds_in_one_with_its_own_config) {
  Player p("ge_se_auto_save_choice");
  Window w(p, "id1");
  w.type("cfg_save_game");
  w.play("baseq2");
  w.type("cfg_save_auto 2");
  w.play("id1");
  CHECK(w.value("cfg_save_auto") == "2");
  CHECK(Window(p, "id1").value("cfg_save_auto") == "2");
  // The menu's, kept by the save as it closes; one from the command line is never written.
  w.con.cvars().set(gc::kAutoSaveName, "0", gc::Source::local);
  w.save();
  CHECK(Window(p, "id1").value("cfg_save_auto") == "0");
}

TEST(a_session_s_own_config_is_the_one_file_written) {
  Player p("ge_se_auto_save_session");
  const fs::path own = p.data / "session.cfg";
  Window w(p, "id1");
  w.con.set_config_file(own);
  w.type("cfg_save_auto 2");
  w.type("sensitivity 7");
  w.save();
  CHECK_MSG(has(own, "sensitivity   \"7\""), read(own));
  CHECK(!fs::exists(p.config("id1")) && !fs::exists(p.series[0]));
}
