// A CLASSIC GAME'S OWN CONFIG: settings that stand over the series' one config for one game.
//
// Every classic game reads the series' one config (what `cfg_save` and the automatic save write,
// every game's) and then its own small file of the meanings only it has (the window's,
// `<game folder>/settings/config.cfg`). A player who wants one game set apart (a mouse speed,
// binds, a look kept for Quake III Arena alone) saves THE GAME'S OWN CONFIG over both:
//
// - **The file** (`game_config_name`): `config.<game>.cfg` beside the game's own file, `<game>`
//   the loaded game's scope (cvar.hpp § SCOPES: its base folder, lowercased: `config.baseq3.cfg`).
//   It holds everything the player changed from the defaults while that game was loaded (settings
//   of every layer, binds, aliases): `cfg_save_game`; and what they moved and put back to its
//   default there (`set cl_run "1"`), or the series' config's own value would come back at the next
//   start (`note_series_config` keeps which settings and keys those may be). A NAMED game config
//   (`cfg_save_game empezar`) is `<name>.cfg` in the same folder (".cfg" may be left off), written
//   and read only when the player asks (`cfg_load_game empezar`, or the start hook `f_start`).
// - **The order**: read after the series' config and the game's own file at the start and when
//   the game is loaded in a running window, so it wins.
// - **The automatic save** (menu closed, another game loaded, quit) keeps it: while the loaded game
//   has one, what the player changes goes there and the series' config is left as it was, so the
//   other games never see it (`save_game_config`). A named one is never written on its own.
//   With `cfg_save_auto 2` (console/auto_save.hpp) every game gets one by its first automatic save,
//   with 0 there is no automatic save. What is about the program and not one game (`kProgramWide`:
//   `cfg_save_auto`, `fs_basegame`) is never in it.
// - **Leaving the game** for another in a running window puts the settings and keys back to the
//   defaults and reads the series' config again, so the next game starts from the series' values,
//   never the last game's own (the host's `reload_global`).
// - **Resets**: `cfg_reset_game` puts the settings and keys back to the defaults and has the
//   window save at once, but keeps the games set up (the host's `keeps`: the games added on SELECT
//   GAME, their folders, the game played), so the next start comes back to the same game. A game
//   with its own config keeps it, saying the defaults over the series' values, so the other games
//   keep theirs; with none, the series' config is the one reset. With a name, it deletes that named
//   config alone. `cfg_reset` is everything: the engine's reset with `all` (every config layer, the
//   series' config, the games' settings with the rest), so the next start is a first run.
// - **A reset a file asks for** (a mod's `autoexec.cfg`, a config of someone else's run with
// `exec`)
//   deletes and saves nothing and keeps the games: only a player's own word (typed, a key, a menu,
//   the command line) empties their configs. While the configs of a start or of a game being
//   loaded run (`ConfigsRunning`) it is left out whole, or the settings just read would be gone
//   from the next save.
//
// ge:summary A classic game's own config over the series' one: cfg_save_game, cfg_load_game, resets
// ge:keywords game-config per-game-config override cfg_save_game cfg_load_game cfg_reset_game
// ge:keywords game_config_name config-layer named-config series-config reload_global
// ge:keywords configs-running reset-from-a-file lost-settings
// ge:skill classic console
// ge:test tests/classic_game_configs_test.cpp
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "console/console.hpp"

namespace ge::classic {

// `config.<scope>.cfg` for the loaded game's scope (`config.game.cfg` with none).
std::string game_config_name(const ge::console::Console& con);
std::string game_config_name(const std::string& scope);
// Whether the loaded game has its own config in the console's first search directory.
bool has_game_config(const ge::console::Console& con);
// The loaded game's own config run to its end; false when it has none.
bool run_game_config(ge::console::Console& con);
// The settings and keys that are the player's now noted: called once the series' config and the
// game's own file have run, before the game's own config; every save notes them again.
void note_series_config(ge::console::Console& con);
// The automatic save's part: the player's changes written to the game's own config when the game
// has one, or made now with `make` (`cfg_save_auto 2`); nothing said unless it cannot be written.
// False when the game has none (the series' config is then the one to write).
bool save_game_config(ge::console::Console& con, bool make = false);
// Every archived setting the player changed and every key back to the defaults (what the series'
// config is read over again when another game comes in), but the settings `keeps` names; returns
// how many settings moved.
// What is about the program (`kProgramWide`) stays too.
int put_back_defaults(ge::console::Console& con,
                      const std::function<bool(std::string_view)>& keeps = {});
// The loaded game's own config named among the config layers `cfg_reset all` deletes (once).
void register_game_config(ge::console::Console& con);

// Held while the configs of a start, or of a game being loaded, run (§ A reset a file asks for).
class ConfigsRunning {
 public:
  explicit ConfigsRunning(ge::console::Console& con);
  ~ConfigsRunning();
  ConfigsRunning(const ConfigsRunning&) = delete;
  ConfigsRunning& operator=(const ConfigsRunning&) = delete;

 private:
  std::shared_ptr<int> held_;
};

// What the commands need of the window.
struct GameConfigHost {
  // The settings as the series' config has them: `put_back_defaults`, then the series' config and
  // the game's own file run again (the window's start order without the game's own config).
  std::function<void(ge::console::Console&)> reload_global;
  // The settings `cfg_reset_game` keeps: the games set up (SELECT GAME's, their folders).
  std::function<bool(std::string_view)> keeps;
  // The configs written now (the automatic save), after `cfg_reset_game`.
  std::function<void(ge::console::Console&)> save;
};
// `cfg_save_game`, `cfg_load_game` and `cfg_reset_game`, and `cfg_reset` wrapped so it resets
// everything (`all`). `host` outlives `con`.
void add_game_config_commands(ge::console::Console& con, const GameConfigHost& host);

}  // namespace ge::classic
