// cfg_save_auto: where a program saves on its own at each value, and the choice itself kept in the
// series' config alone, whatever game is loaded and even when nothing else is saved.
//
// ge:summary Tests cfg_save_auto: where a save goes by it, and the choice kept in config.cfg alone
// ge:keywords test cfg_save_auto auto-save autosave save-on-exit keep_setting
// ge:skill console testing
#include <map>
#include <string>

#include "check.hpp"
#include "console/auto_save.hpp"
#include "console/cfg.hpp"
#include "console/console.hpp"

using namespace ge::console;

namespace {

struct Fixture {
  std::map<std::string, std::string> files;
  bool writable = true;
  Console con;
  Fixture() {
    con.set_files(
        [this](std::string_view name, std::string& text) {
          const auto it = files.find(std::string(name));
          if (it == files.end()) return false;
          text = it->second;
          return true;
        },
        [this](std::string_view name, std::string_view text) {
          if (writable) files[std::string(name)] = std::string(text);
          return writable;
        });
    con.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
    add_auto_save(con);
  }
  void type(std::string_view line) {
    con.append(line, Source::local, {.file = std::string(kTypedLine), .line = 1});
    con.run();
  }
};

}  // namespace

TEST(where_a_save_goes) {
  Fixture f;
  CHECK(auto_save(f.con) == SaveTo::config);
  CHECK(f.files.empty());  // the default is nothing to keep
  f.type("cfg_save_auto 2");
  CHECK(auto_save(f.con) == SaveTo::config);  // no game loaded: it has no config
  f.con.cvars().set_scope("baseq2");
  CHECK(auto_save(f.con) == SaveTo::game_config);
  f.type("cfg_save_auto 0");
  CHECK(auto_save(f.con) == SaveTo::nothing);
  Console none;  // a program without the setting saves as it always did
  CHECK(auto_save(none) == SaveTo::config);
}

TEST(a_typed_choice_is_kept_at_once_and_alone) {
  Fixture f;
  f.files["config.cfg"] = "// mine\nfov 100\n";
  f.type("fov 120; cfg_save_auto 0");
  CHECK(f.files["config.cfg"] == std::string("// mine\nfov 100\ncfg_save_auto \"0\"\n"));
  f.type("cfg_save_auto 1");
  CHECK(f.files["config.cfg"] == std::string("// mine\nfov 100\n"));
  f.writable = false;
  f.type("cfg_save_auto 2");
  CHECK(!f.con.problems().empty());
}

TEST(a_menu_s_choice_is_kept_by_the_next_save) {
  Fixture f;
  f.con.cvars().set(kAutoSaveName, "0", Source::local);
  CHECK(f.files.empty());
  CHECK(auto_save(f.con) == SaveTo::nothing);
  CHECK(f.files["config.cfg"] == std::string("cfg_save_auto \"0\"\n"));
}

// What holds for one session (the command line, a config read by name) never reaches the file, and
// a game loading, which puts every setting back before it reads the config, takes nothing out.
TEST(only_the_player_s_own_change_is_kept) {
  Fixture f;
  start(f.con, client_order(f.con), {"+cfg_save_auto", "0"});
  CHECK(auto_save(f.con) == SaveTo::nothing);
  CHECK(f.files.empty());

  f.files["config.cfg"] = "cfg_save_auto \"2\"\n";
  f.files["party.cfg"] = "cfg_save_auto \"0\"\n";
  f.type("exec config.cfg");
  f.type("exec party.cfg");
  CHECK(auto_save(f.con) == SaveTo::nothing);
  CHECK(f.files["config.cfg"] == std::string("cfg_save_auto \"2\"\n"));

  f.con.add_command("game", "game <name>: Loads a game.", [](Console& c, const Args&) {
    Cvar* v = c.cvars().find(kAutoSaveName);
    c.cvars().set(*v, v->fallback, Source::local);
    c.exec_file("config.cfg");
  });
  f.type("game baseq2");
  CHECK(f.files["config.cfg"] == std::string("cfg_save_auto \"2\"\n"));
  CHECK(f.con.cvars().find(kAutoSaveName)->value == std::string("2"));
}

// A game's own config is read last, so a copy of the choice there would stand over the player's.
TEST(a_game_s_own_config_never_holds_it) {
  Fixture f;
  f.type("cfg_save_auto 2; fov 110");
  CHECK(f.con.save_text().find("cfg_save_auto \"2\"") != std::string::npos);
  const std::string own = f.con.save_text({.program_wide = false});
  CHECK(own.find("fov \"110\"") != std::string::npos);
  CHECK(own.find("cfg_save_auto") == std::string::npos);
}
