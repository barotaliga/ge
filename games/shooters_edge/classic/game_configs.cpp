// A classic game's own config over the series' one (game_configs.hpp): its file, the automatic
// save's part, the defaults put back, and the commands.
//
// ge:summary A classic game's own config: its file, its save, cfg_save_game and the resets
// ge:keywords game-config cfg_save_game cfg_load_game cfg_reset_game put_back_defaults
// ge:skill classic console
// ge:test tests/classic_game_configs_test.cpp
#include "shooters_edge/classic/game_configs.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>

#include "console/cfg.hpp"
#include "console/cfg_tidy.hpp"

namespace ge::classic {
namespace con = ge::console;

namespace {

// The file the command names: the game's own config without a name, `<name>.cfg` with one.
std::string named_or_own(const con::Console& c, const con::Args& a) {
  return a.size() > 1 ? con::cfg_file_name(a[1]) : game_config_name(c);
}

std::filesystem::path first_dir(const con::Console& c) {
  return c.search_path().empty() ? std::filesystem::path(".") : c.search_path()[0];
}

}  // namespace

std::string game_config_name(const con::Console& con) {
  const std::string& scope = con.cvars().scope();
  return "config." + (scope.empty() ? std::string("game") : scope) + ".cfg";
}

bool has_game_config(const con::Console& con) {
  std::error_code ec;
  return std::filesystem::is_regular_file(first_dir(con) / game_config_name(con), ec);
}

bool run_game_config(con::Console& con) {
  if (!has_game_config(con)) return false;
  const bool ran = con::load_named(con, "", game_config_name(con));
  for (int f = 0; f < con::kMaxFrames && con.pending(); ++f) con.run();
  return ran;
}

bool save_game_config(con::Console& con) {
  if (!has_game_config(con)) return false;
  con.write_file(game_config_name(con), con::saved_pretty(con, con.save_text()));
  return true;
}

void put_back_defaults(con::Console& con) {
  for (con::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & con::kArchive) == 0 || (v->flags & con::kReadOnly) != 0) continue;
    if (v->name == "game" || v->is_default()) continue;
    con.cvars().reset(*v, con::Source::local);
  }
  con.binds().restore_defaults();
}

void register_game_config(con::Console& con) {
  const std::string name = game_config_name(con);
  const std::vector<std::string>& layers = con.config_layers();
  if (std::find(layers.begin(), layers.end(), name) == layers.end()) con.add_config_layer(name);
}

void add_game_config_commands(con::Console& con, const GameConfigHost& host) {
  con.add_command(
      "cfg_save_game",
      "cfg_save_game [<name>]: Saves what you changed from the defaults (settings, aliases and key "
      "binds) as this game's own config, config.<game>.cfg in the game's settings folder. It is "
      "read after your config for every game, so it wins in this game alone, and it is kept up "
      "to date when the game saves on its own. With a name, saves <name>.cfg in the same folder "
      "instead (.cfg may be left off), which changes only when you save it again.",
      [](con::Console& c, const con::Args& a) { con::save_named(c, "", named_or_own(c, a)); });
  con.set_command_related("cfg_save_game", "cfg_load_game cfg_reset_game cfg_save");
  con.add_command(
      "cfg_load_game",
      "cfg_load_game [<name>]: Runs this game's own config, config.<game>.cfg, or the one you "
      "saved with cfg_save_game <name> (.cfg may be left off).",
      [](con::Console& c, const con::Args& a) {
        const std::string file = named_or_own(c, a);
        if (!con::load_named(c, "", file)) c.print("This game has no " + file + " to load.");
      });
  con.set_command_related("cfg_load_game", "cfg_save_game cfg_load");
  con.add_command(
      "cfg_reset_game",
      "cfg_reset_game [<name>]: Deletes this game's own config, so the game goes back to your "
      "config for every game. With a name, deletes that saved config instead.",
      [&host](con::Console& c, const con::Args& a) {
        const std::string file = named_or_own(c, a);
        std::error_code ec;
        const bool was = std::filesystem::remove(first_dir(c) / file, ec);
        if (ec) {
          c.print("Couldn't delete " + file + ".");
          return;
        }
        if (a.size() > 1) {
          c.print(was ? "Deleted " + file + "." : "There is no " + file + ".");
          return;
        }
        if (host.reload_global) host.reload_global(c);
        c.print(was ? "Deleted " + file + "; your config for every game is back."
                    : "This game had no config of its own.");
      });
  con.set_command_related("cfg_reset_game", "cfg_save_game cfg_reset");
  // `cfg_reset` without `all` keeps the loaded game's own config: it stands again over the
  // defaults the reset left.
  if (const auto it = con.commands().find("cfg_reset"); it != con.commands().end()) {
    con::CommandFn reset = it->second.fn;
    con.add_command(
        "cfg_reset",
        it->second.help + " This game's own config (cfg_save_game) stays unless you add all.",
        [reset](con::Console& c, const con::Args& a) {
          reset(c, a);
          if (a.size() < 2 || con::lower(a[1]) != "all") run_game_config(c);
        });
    con.set_command_related("cfg_reset", "resetall cfg_save cfg_load cfg_reset_game reset");
  }
}

}  // namespace ge::classic
