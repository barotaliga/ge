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

int put_back_defaults(con::Console& con, const std::function<bool(std::string_view)>& keeps) {
  int put_back = 0;
  for (con::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & con::kArchive) == 0 || (v->flags & con::kReadOnly) != 0) continue;
    if (v->name == "game" || v->is_default() || (keeps && keeps(v->name))) continue;
    const con::SetResult r = con.cvars().reset(*v, con::Source::local);
    if (r == con::SetResult::changed || r == con::SetResult::latched) ++put_back;
  }
  con.binds().restore_defaults();
  return put_back;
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
      "cfg_reset_game [<name>]: Puts this game's settings and keys back to their defaults and "
      "deletes its own config, but keeps your games: the ones added on SELECT GAME, their folders "
      "and the game you play. cfg_reset resets everything, games too. With a name, deletes that "
      "saved config (cfg_save_game <name>) instead.",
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
        const int put_back = put_back_defaults(c, host.keeps);
        if (host.save) host.save(c);  // the configs read at the next start say so too
        c.print(std::to_string(put_back) + (put_back == 1 ? " setting" : " settings") +
                " and every key put back to default. Your games and their folders are kept.");
      });
  con.set_command_related("cfg_reset_game", "cfg_save_game cfg_reset");
  // `cfg_reset` is everything: every setting and key, every config (the loaded game's own too) and
  // the games added (their settings are settings like any), so the next start is a first run.
  if (const auto it = con.commands().find("cfg_reset"); it != con.commands().end()) {
    con::CommandFn reset = it->second.fn;
    con.add_command(
        "cfg_reset",
        "cfg_reset: Puts every setting and every key back to its default and deletes your "
        "configs, every game's own config too, and forgets the games you added: the next start "
        "is like the first. Your aliases stay. cfg_reset_game resets this game alone and keeps "
        "your games.",
        [reset](con::Console& c, const con::Args& a) {
          con::Args all = a;
          all.words.resize(1);
          all.words.emplace_back("all");
          reset(c, all);
        });
    con.set_command_related("cfg_reset", "cfg_reset_game resetall cfg_save cfg_load reset");
  }
}

}  // namespace ge::classic
