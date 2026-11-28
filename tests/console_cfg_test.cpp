// Cfg files: the startup order, the server's, the dump of every player setting, no cheat saved,
// the binds saved as the player's changes alone.
//
// ge:summary Tests cfg files: default, config, autoexec, then +commands; server.cfg; the dump
// ge:keywords test cfg start start_server autoexec config dump_text describe
// ge:skill console testing
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cfg.hpp"

using namespace ge::console;

namespace {

void use_files(Console& c, const std::map<std::string, std::string>& files) {
  c.set_files(
      [files](std::string_view name, std::string& text) {
        const auto it = files.find(std::string(name));
        if (it == files.end()) return false;
        text = it->second;
        return true;
      },
      [](std::string_view, std::string_view) { return true; });
}

}  // namespace

TEST(startup_order) {
  Console c;
  c.cvars().add({.name = "cl_fov", .fallback = "90", .flags = kArchive});
  use_files(c, {{"default.cfg", "cl_fov 80\necho default"},
                {"config.cfg", "cl_fov 100\necho config"},
                {"autoexec.cfg", "echo autoexec $cl_fov\nalias t \"wait; echo late\"; t"}});
  start(c, {"+echo", "cmdline", "+cl_fov", "110"});
  CHECK(c.output().size() >= 4);
  CHECK(c.output()[0] == "default" && c.output()[1] == "config");
  CHECK(c.output()[2] == "autoexec 100");
  CHECK(c.cvars().find("cl_fov")->number == 110);
  CHECK(c.problems().empty());
}

// A session's own config (a game's `-config <file>`): read in place of the player's config.cfg,
// autoexec.cfg skipped, and every save of config.cfg written to it; the player's files untouched.
TEST(a_session_config_is_read_and_saved_in_place_of_the_players) {
  Console c;
  c.cvars().add({.name = "cl_fov", .fallback = "90", .flags = kArchive});
  bool player_written = false;
  c.set_files(
      [](std::string_view name, std::string& text) {
        if (name == "config.cfg")
          text = "cl_fov 100\necho player config";
        else if (name == "autoexec.cfg")
          text = "echo player autoexec";
        else
          return false;
        return true;
      },
      [&player_written](std::string_view, std::string_view) {
        player_written = true;
        return true;
      });
  const std::filesystem::path file =
      std::filesystem::temp_directory_path() / "ge_console_session_test" / "session.cfg";
  std::error_code ec;
  std::filesystem::remove_all(file.parent_path(), ec);
  c.set_config_file(file);
  start(c, {});  // no session file yet: the defaults, nothing of the player's
  CHECK(c.output().empty());
  CHECK(c.cvars().find("cl_fov")->number == 90);
  c.execute("cl_fov 105; cfg_save");
  CHECK(!player_written);
  CHECK(std::filesystem::exists(file));
  Console again;
  again.cvars().add({.name = "cl_fov", .fallback = "90", .flags = kArchive});
  again.set_config_file(file);
  start(again, {});
  CHECK(again.cvars().find("cl_fov")->number == 105);
  std::filesystem::remove_all(file.parent_path(), ec);
}

TEST(missing_files_are_skipped_quietly) {
  Console c;
  use_files(c, {});
  start(c, {});
  CHECK(c.output().empty() && c.problems().empty());
}

TEST(server_reads_server_cfg) {
  Console c(true);
  c.cvars().add({.name = "sv_fps", .fallback = "77", .flags = kServer | kServerInfo});
  use_files(c, {{"server.cfg", "sv_fps 60\nserverinfo hostname \"a test\""}});
  start_server(c, {});
  CHECK(c.cvars().find("sv_fps")->number == 60);
  CHECK(c.cvars().info_string(kServerInfo) == "\\hostname\\a test\\sv_cheats\\0\\sv_fps\\60");
}

TEST(dump_lists_only_what_a_player_may_set) {
  Console c;
  c.cvars().add({.name = "cl_fov",
                 .fallback = "90",
                 .flags = kArchive,
                 .help = "field of view",
                 .min = 10,
                 .max = 140});
  c.cvars().add({.name = "sv_fps", .fallback = "77", .flags = kServer});
  c.cvars().add({.name = "net_fakelag", .fallback = "0", .flags = kCheat});
  const std::string d = dump_text(c);
  CHECK(d.find("// field of view [a number 10 to 140]\nseta cl_fov \"90\"") != std::string::npos);
  CHECK(d.find("sv_fps") == std::string::npos && d.find("net_fakelag") == std::string::npos);
}

// SAVING ONE PART: the series' part (every layer but the game's) and the game's own part.
TEST(saving_one_part_writes_each_setting_with_its_value_there) {
  Console c;
  Cvars& v = c.cvars();
  {
    CvarLayer l(v, "engine");
    v.add({.name = "crosshair", .fallback = "1", .flags = kArchive});
    v.add({.name = "gamma", .fallback = "1", .flags = kArchive});
    v.add({.name = "centertime", .fallback = "2", .flags = kArchive});
  }
  v.set("crosshair", "5", Source::local);
  c.execute("bind x +jump");
  {
    CvarLayer l(v, "game:second");
    v.add({.name = "crosshair", .fallback = "1", .flags = kArchive, .overlap = Overlap::own});
    v.add({.name = "centertime", .fallback = "2.5", .flags = kArchive, .overlap = Overlap::same});
    v.add({.name = "railtrail", .fallback = "1", .flags = kArchive});
  }
  v.set("crosshair", "3", Source::local);
  v.set("gamma", "0.8", Source::local);
  const auto game = [](std::string_view l) { return l.starts_with("game:"); };
  const std::string series =
      c.save_text({.binds = true, .layers = [&](std::string_view l) { return !game(l); }});
  const std::string own = c.save_text({.binds = false, .layers = game});
  CHECK_MSG(series.find("seta crosshair \"5\"") != std::string::npos, series);  // set aside
  CHECK(series.find("seta gamma \"0.8\"") != std::string::npos);
  CHECK(series.find("seta centertime \"2\"") != std::string::npos);  // unset: the engine's
  CHECK(series.find("railtrail") == std::string::npos);
  CHECK(series.find("\nbind x") != std::string::npos);
  CHECK_MSG(own.find("seta crosshair \"3\"") != std::string::npos, own);
  CHECK(own.find("seta railtrail") != std::string::npos);
  CHECK(own.find("centertime") == std::string::npos && own.find("\nbind ") == std::string::npos);
  v.set("centertime", "4", Source::local);  // one setting: the player's value is the series'
  CHECK(c.save_text({.layers = [&](std::string_view l) {
           return !game(l);
         }}).find("seta centertime \"4\"") != std::string::npos);
  CHECK(c.save_text() == c.save_text({}));
}

// A CHEAT IS NEVER SAVED: the config is read before a server allows cheats, so it would only be
// refused there, a warning at every start.
TEST(an_archived_cheat_is_left_out_of_the_saved_config) {
  Console c;
  c.cvars().add({.name = "cl_kick", .fallback = "1", .flags = kArchive | kCheat});
  c.cvars().add({.name = "cl_fov", .fallback = "90", .flags = kArchive});
  const std::string saved = c.save_text();
  CHECK_MSG(saved.find("cl_kick") == std::string::npos, saved);
  CHECK(saved.find("seta cl_fov \"90\"") != std::string::npos);
}

// Only the player's changes to the binds: no `unbindall`, the defaults left out, a key bound
// anew, rebound or unbound; read back over other defaults, they lay the same changes on those.
TEST(saving_only_the_bind_changes_keeps_each_game_s_defaults) {
  Console c;
  c.execute("bind space +jump");
  c.execute("bind tab +showscores");
  c.execute("bind -menu escape togglemenu");
  c.binds().keep_defaults();
  c.execute("bind f +attack");
  c.execute("bind space +moveup");
  c.execute("unbind tab");
  const std::string text = c.save_text({.binds = true, .bind_changes = true});
  CHECK_MSG(text.find("unbindall") == std::string::npos, text);
  CHECK_MSG(text.find("escape") == std::string::npos, text);  // a default as it was
  CHECK_MSG(text.find("bind f \"+attack\"") != std::string::npos, text);
  CHECK_MSG(text.find("bind space \"+moveup\"") != std::string::npos, text);
  CHECK_MSG(text.find("unbind tab") != std::string::npos, text);
  Console other;
  other.execute("bind tab inven");
  other.execute("bind 1 \"use Blaster\"");
  other.binds().keep_defaults();
  other.execute(text);
  CHECK(other.binds().get(BindMode::game, "1") == "use Blaster");
  CHECK(other.binds().get(BindMode::game, "tab").empty());
  CHECK(other.binds().get(BindMode::game, "f") == "+attack");
  const std::vector<BindChange> changes = other.binds().changes();
  CHECK_MSG(changes.size() == 3, std::to_string(changes.size()));
}

// The game's own aliases (its default.cfg's demo loop) stay out of a save of the player's changes:
// one made or changed is written, and the game's go when another game's defaults come.
TEST(saving_only_the_changes_leaves_the_game_s_aliases_out) {
  Console c;
  c.execute("alias d1 \"demomap xdemo1.dm2 ; set nextserver d2\"");
  c.execute("alias newgame \"map base1\"");
  c.keep_alias_defaults();
  c.execute("alias zoom \"fov 30\"");
  c.execute("alias newgame \"map base2\"");
  const std::string text = c.save_text({.binds = true, .bind_changes = true});
  CHECK_MSG(text.find("alias d1") == std::string::npos, text);
  CHECK_MSG(text.find("alias zoom \"fov 30\"") != std::string::npos, text);
  CHECK_MSG(text.find("alias newgame \"map base2\"") != std::string::npos, text);
  CHECK(c.save_text().find("alias d1") != std::string::npos);  // a whole save keeps every one
  CHECK(c.drop_default_aliases() == 1);
  CHECK(c.aliases().count("d1") == 0 && c.aliases().count("zoom") == 1 &&
        c.aliases().count("newgame") == 1);
}
