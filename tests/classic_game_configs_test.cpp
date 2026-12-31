// games/shooters_edge/classic/game_configs.hpp: a game's own config is config.<game>.cfg in its
// settings folder; cfg_save_game writes it and the automatic save keeps it, a named one changes
// only when saved again; cfg_load_game reads either; cfg_reset_game puts this game's settings back,
// its own config saying so, and saves, keeping the games set up; cfg_reset deletes everything,
// games too.
//
// ge:summary Test: a classic game's own config saved, kept, loaded and reset
// ge:keywords test game-config cfg_save_game cfg_load_game cfg_reset_game config-layer
// ge:skill classic testing
#include "shooters_edge/classic/game_configs.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

#include "check.hpp"
#include "console/cfg.hpp"
#include "console/console.hpp"

namespace gc = ge::console;
namespace fs = std::filesystem;
using ge::classic::GameConfigHost;

namespace {

struct Fixture {
  fs::path dir;
  gc::Console con;
  int reloads = 0;
  int saves = 0;
  GameConfigHost host;
  explicit Fixture(const char* name) : dir(fs::temp_directory_path() / name) {
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    con.set_search_path({dir});
    con.cvars().add({.name = "sensitivity", .fallback = "3", .flags = gc::kArchive});
    con.cvars().add(
        {.name = "fs_basegame", .fallback = "", .flags = gc::kArchive, .kind = gc::CvarKind::text});
    con.cvars().set_scope("baseq3");
    host.reload_global = [this](gc::Console& c) {
      ++reloads;
      ge::classic::put_back_defaults(c);
    };
    host.keeps = [](std::string_view setting) { return setting == "fs_basegame"; };
    host.save = [this](gc::Console&) { ++saves; };
    ge::classic::add_game_config_commands(con, host);
    ge::classic::register_game_config(con);
  }
  void type(const std::string& line) {
    con.execute(line);
    for (int f = 0; f < gc::kMaxFrames && con.pending(); ++f) con.run();
  }
  std::string value() const { return con.cvars().find("sensitivity")->value; }
  std::string file(const std::string& name) const {
    std::ifstream in(dir / name, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
  }
};

}  // namespace

TEST(the_game_config_is_saved_kept_by_the_automatic_save_and_named_ones_only_by_hand) {
  Fixture f("ge_classic_game_configs_save");
  CHECK(ge::classic::game_config_name(f.con) == "config.baseq3.cfg");
  CHECK(!ge::classic::has_game_config(f.con));
  CHECK(!ge::classic::save_game_config(f.con));  // none yet: the series' config is the one
  f.type("sensitivity 5");
  f.type("cfg_save_game");
  CHECK(ge::classic::has_game_config(f.con));
  CHECK_MSG(f.file("config.baseq3.cfg").find("sensitivity \"5\"") != std::string::npos,
            f.file("config.baseq3.cfg"));
  f.type("sensitivity 7");
  CHECK(ge::classic::save_game_config(f.con));  // the automatic save keeps it
  CHECK(f.file("config.baseq3.cfg").find("sensitivity \"7\"") != std::string::npos);
  f.type("cfg_save_game empezar.cfg");  // ".cfg" may be given
  f.type("sensitivity 9");
  CHECK(ge::classic::save_game_config(f.con));
  CHECK(f.file("empezar.cfg").find("sensitivity \"7\"") != std::string::npos);  // left as saved
  f.type("cfg_load_game empezar");
  CHECK(f.value() == "7");
  f.type("sensitivity 2");
  f.type("cfg_load_game");
  CHECK(f.value() == "9");
  f.type("cfg_load_game nobody");
  CHECK(f.con.output().back().find("no nobody.cfg") != std::string::npos);
}

TEST(a_setting_or_key_put_back_to_its_default_in_one_game_stands_over_the_series_config) {
  Fixture f("ge_classic_game_configs_default");
  f.type("bind x \"echo game\"");
  f.con.binds().keep_defaults();
  // The series' config: another mouse speed and another key.
  f.type("sensitivity 5");
  f.type("bind x \"echo mine\"");
  ge::classic::note_series_config(f.con);
  f.type("cfg_save_game");
  f.type("sensitivity 3");
  f.type("bind x \"echo game\"");
  CHECK(ge::classic::save_game_config(f.con));
  // The next start: the series' config, then the game's own over it, twice over.
  for (int start = 0; start < 2; ++start) {
    f.type("sensitivity 5");
    f.type("bind x \"echo mine\"");
    ge::classic::note_series_config(f.con);
    CHECK(ge::classic::run_game_config(f.con));
    CHECK_MSG(f.value() == "3", f.file("config.baseq3.cfg"));
    CHECK(f.con.binds().get(gc::BindMode::game, "x") == "echo game");
    CHECK(ge::classic::save_game_config(f.con));
  }
  // The game reset: nothing is the player's any more, the default they chose included.
  f.type("cfg_reset_game");
  CHECK(ge::classic::save_game_config(f.con));
  // The next start: the series' config is as it was for the other games, this one at its defaults.
  f.type("sensitivity 5");
  f.type("bind x \"echo mine\"");
  CHECK(ge::classic::run_game_config(f.con));
  CHECK_MSG(f.value() == "3", f.file("config.baseq3.cfg"));
  CHECK(f.con.binds().get(gc::BindMode::game, "x") == "echo game");
  f.type("cfg_reset_game");
  CHECK(!f.con.cvars().find("sensitivity")->explicit_set);  // the next game's default reaches it
  CHECK_MSG(f.con.save_text().find("sensitivity") == std::string::npos, f.con.save_text());
}

TEST(resetting_the_game_keeps_the_games_and_resetting_everything_forgets_them) {
  Fixture f("ge_classic_game_configs_reset");
  f.type("fs_basegame q3");
  f.type("sensitivity 5");
  f.type("cfg_save_game");
  f.type("cfg_save_game empezar");
  f.type("cfg_reset_game empezar");  // a named one: deleted, nothing else
  CHECK(!fs::exists(f.dir / "empezar.cfg"));
  CHECK(f.saves == 0 && f.value() == "5");
  f.type("cfg_reset_game");                    // this game's settings back, the game kept, saved
  CHECK(ge::classic::has_game_config(f.con));  // for its defaults to stand over the series' config
  CHECK(f.value() == "3" && f.saves == 1 && f.reloads == 0);
  CHECK(f.con.cvars().find("fs_basegame")->value == "q3");
  CHECK_MSG(f.con.output().back() ==
                "1 setting and every key put back to default. Your games and their folders are "
                "kept.",
            f.con.output().back());

  // cfg_reset is everything: the game's own config deleted and the games forgotten.
  f.type("sensitivity 6");
  f.type("cfg_save_game");
  f.type("cfg_reset");
  CHECK(f.value() == "3");
  CHECK(!ge::classic::has_game_config(f.con));
  CHECK(f.con.cvars().find("fs_basegame")->value.empty());
}

TEST(a_reset_in_a_file_deletes_no_config_and_is_left_out_while_the_configs_run) {
  Fixture f("ge_classic_game_configs_file_reset");
  int deleted = 0;
  f.con.set_remover([&deleted](std::string_view) { return ++deleted > 0; });
  std::ofstream(f.dir / "autoexec.cfg") << "cfg_reset\n";
  std::ofstream(f.dir / "game.cfg") << "cfg_reset_game\ncfg_reset_game empezar\n";
  f.type("fs_basegame q3");
  f.type("sensitivity 5");
  f.type("cfg_save_game");
  f.type("cfg_save_game empezar");
  {
    const ge::classic::ConfigsRunning start(f.con);
    f.type("exec autoexec.cfg");
    CHECK_MSG(f.con.output().back() ==
                  "Left out cfg_reset in autoexec.cfg: your settings stay. Type cfg_reset here to "
                  "reset them.",
              f.con.output().back());
    f.type("exec game.cfg");
    CHECK(f.value() == "5");
  }
  // Run by the player later: the settings go back, the files and the games stay.
  for (const char* line : {"exec autoexec.cfg", "exec game.cfg"}) {
    f.type("sensitivity 5");
    f.type(line);
    CHECK(f.value() == "3" && f.saves == 0);
    CHECK(f.con.cvars().find("fs_basegame")->value == "q3");
  }
  CHECK(deleted == 0 && fs::exists(f.dir / "empezar.cfg") && ge::classic::has_game_config(f.con));
  f.type("alias fresh cfg_reset");  // the player's own word, by an alias too
  f.type("fresh");
  CHECK(deleted > 0 && f.con.cvars().find("fs_basegame")->value.empty());
}
