// games/shooters_edge/classic/game_configs.hpp: a game's own config is config.<game>.cfg in its
// settings folder; cfg_save_game writes it and the automatic save keeps it, a named one changes
// only when saved again; cfg_load_game reads either; cfg_reset_game deletes it and has the series'
// settings read again; cfg_reset keeps it standing over the defaults, cfg_reset all deletes it.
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
  GameConfigHost host;
  explicit Fixture(const char* name) : dir(fs::temp_directory_path() / name) {
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    con.set_search_path({dir});
    con.cvars().add({.name = "sensitivity", .fallback = "3", .flags = gc::kArchive});
    con.cvars().set_scope("baseq3");
    host.reload_global = [this](gc::Console& c) {
      ++reloads;
      ge::classic::put_back_defaults(c);
    };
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

TEST(resetting_the_game_config_deletes_it_and_reads_the_series_settings_again) {
  Fixture f("ge_classic_game_configs_reset");
  f.type("sensitivity 5");
  f.type("cfg_save_game");
  f.type("cfg_save_game empezar");
  f.type("cfg_reset_game empezar");  // a named one: deleted, nothing read again
  CHECK(!fs::exists(f.dir / "empezar.cfg"));
  CHECK(f.reloads == 0 && f.value() == "5");
  f.type("cfg_reset_game");
  CHECK(!ge::classic::has_game_config(f.con));
  CHECK(f.reloads == 1 && f.value() == "3");
  CHECK(!ge::classic::save_game_config(f.con));

  // cfg_reset keeps it standing over the defaults; cfg_reset all deletes it (a config layer).
  f.type("sensitivity 6");
  f.type("cfg_save_game");
  f.type("sensitivity 8");
  f.type("cfg_reset");
  CHECK(f.value() == "6");
  CHECK(ge::classic::has_game_config(f.con));
  f.type("cfg_reset all");
  CHECK(f.value() == "3");
  CHECK(!ge::classic::has_game_config(f.con));
}
