// THE CONFIGS OF A CLASSIC INSTALL, RUN IN THE INSTALL'S ORDER: a player's install (a classic game
// as its bundle lays it out, with its client's folder beside the game folders) carries the configs
// that client runs at its start; the window runs the same files in the same order, so the
// player's binds, names and settings come with them, and then its own saved settings.
//
// - **Where `exec` looks** (`config_dirs`): the window's own settings folder (what it saves),
//   then the game folder played (the multiplayer folder or a mod), the bundled client's folder,
//   and the base folder, each on disk; the game's archives after them
//   (client/module/game_adapter.hpp's `read_configs_from`). So `exec configs/config.cfg` in the
//   game folder's `autoexec.cfg` finds the client folder's `configs/config.cfg`, as the bundled
//   client finds it.
// - **The order** (`start_configs`, each game's steps in client/content/load_order.hpp):
// `default.cfg` (a
//   copy on disk; the one inside the base folder's first pack is the game's own and is not run);
//   then a preset under the player's settings where the game has one and the player's files hold
//   it on (`SeriesConfig::under_player`: Quake's `cfg_nquake`, games/q1/client/nquake.hpp); then
//   the install's main config and the files its client runs after it (below); then the series' one
//   config and the window's own saved `config.cfg` (client/window/settings.hpp), so a change
//   made in this game sticks; then the command line's `+set` pairs, then its other `+` commands.
//   - Quake: `<client folder>/configs/config.cfg`, with `autoexec.cfg` run just before
//     it and again after it, as the bundled client does;
//   - Quake II: `config.cfg` (`q2config.cfg` on Windows, each tried after the other), the mod
//     folder's before the base folder's; after it the base folder's `autoexec.cfg`, then the
//     mod's, then `postexec.cfg`; and `postinit.cfg` last, after the command line.
// - **Settings this game does not have** (the bundled client's own HUD, its renderer's), met in
//   the install's configs, are passed over quietly and counted: one line says how many.
//
// Without a main config, the order is the engine's (console/cfg.hpp's `start`: default, the
// window's own config.cfg, autoexec, the command line) over the same folders. `-config <file>` (a
// session's own config) keeps the engine's order.
//
// ge:summary A classic install's configs run in its own order: default, main config, autoexec
// ge:keywords install-configs config-order startup-order autoexec default-cfg config-cfg
// ge:keywords client-folder configs-folder start_configs config_dirs unknown-settings q2config
// ge:keywords postexec postinit
// ge:keywords plus-set command-line nquake
// ge:skill shooter console
// ge:test tests/shooters_edge_install_configs_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::client {

// The folders `exec` reads on disk for the install at `basedir` playing `game` (above).
std::vector<std::filesystem::path> config_dirs(const std::string& basedir, const std::string& game,
                                               const ge::classic::content::Profile& content);

// What `start_configs` ran, for the status line and the tests.
struct ConfigsRun {
  std::vector<std::string> files;  // each file run, in order, as found
  int passed_over = 0;             // lines naming a setting or command this game does not have
  bool safe = false;  // started safe: the saved settings left unread (LoadOrder's safe_start)
  std::string
      films;  // the films queued for a start with no command (LoadOrder's logo_film, intro_film)
};

// Whether the command line's words `plus` hold a command other than a `set` line (`+set`,
// `+seta`, ...): a start with none plays the game's start films.
bool commands_given(const std::vector<std::string>& plus);
// `order`'s start films queued as `cinematic` (run once the window's film player is up): the logo,
// and the intro after it while `com_introplayed` is 0, which is then set to 1. Returns them as
// the chain the command takes (`idlogo.RoQ+intro.RoQ`), "" when none plays.
std::string start_films(ge::console::Console& con, const ge::classic::content::LoadOrder& order);

// The first line of the command line's words `plus` whose command is `+safe` or `+cvar_restart`
// taken off it, with its words; false when there is none.
bool take_safe_line(std::vector<std::string>& plus);

// The series' one config (client/window/settings.hpp), run just before the game's own saved file,
// by `outside` (the loaded game's layer away while it runs: client/window/cvar_layers.hpp's
// `without_game_cvars`; empty: run as it is).
struct SeriesConfig {
  std::vector<std::filesystem::path> files;  // in turn: settings.hpp's `series_settings_files`
  std::function<void(const std::function<void()>&)> outside;
  // A preset under the player's settings (Quake's `cfg_nquake`: games/q1/client/nquake.hpp), run
  // after default.cfg and before any file of the player's, and given those files (the install's
  // main config, the series' and the game's own saved ones) to read whether it is wanted.
  std::function<void(std::span<const std::filesystem::path>)> under_player;
};

// The settings as the series' config has them, for a game whose own config
// (classic/game_configs.hpp) went away or was left: every changed setting and key back to the
// defaults, then the series' config (by `series.outside`) and the game's own file run again.
void run_global_settings(ge::console::Console& con, const std::string& basedir,
                         const std::string& game, const SeriesConfig& series);

// The game's own saved settings (`<game folder>/settings/config.cfg`) run, as another game is
// loaded, and its own config over them (`config.<game>.cfg`, classic/game_configs.hpp); false when
// there are none. Where the loaded game has `fs_autoexec` (Quake II) and it is
// on, each game folder's autoexec.cfg (the base's, then the mod's) and postexec.cfg run after.
// `under_player` (as SeriesConfig's) is given the game's own saved file before it runs.
bool run_game_settings(
    ge::console::Console& con, const std::string& basedir, const std::string& game,
    const ge::classic::content::Profile& content,
    const std::function<void(std::span<const std::filesystem::path>)>& under_player = {});

// A preset's files run by `run` while the game is played, as the game's own defaults: what
// default.cfg gave stays under them, and every setting and key the player changed goes back on top.
void lay_as_defaults(ge::console::Console& con, const std::function<void()>& run);

// The startup over `con` (its search path set to `config_dirs` first by the caller), with the
// command line's words `plus` (from the first `+` word on).
ConfigsRun start_configs(ge::console::Console& con, const std::string& basedir,
                         const std::string& game, const ge::classic::content::Profile& content,
                         const std::vector<std::string>& plus, const SeriesConfig& series = {});
// `start_configs`, and one status line when the install's configs named settings this game does
// not have (the window's start).
void start_configs_told(ge::console::Console& con, const std::string& basedir,
                        const std::string& game, const ge::classic::content::Profile& content,
                        const std::vector<std::string>& plus, const SeriesConfig& series);

// The recordings a mod folder's own start file plays at the title (in the mod's packs or loose:
// `quake.rc`'s `startdemos` words, the last such line's, or else default.cfg's demo aliases, as
// Quake II's packs name theirs), so a mission pack's title loop plays the pack's own demos;
// `fallback` when `game` is the base folder or the files name none.
std::string mod_startdemos(const std::string& basedir, const std::string& game,
                           const ge::classic::content::Profile& content,
                           std::string_view fallback = {});

// The title loop's list: the menu's own (`menu_attract`), or with `auto` the mod's own
// (`mod_startdemos`), else `fallback`, the game's.
inline std::string attract_list(const std::string& menu, const std::string& basedir,
                                const std::string& game,
                                const ge::classic::content::Profile& content,
                                std::string_view fallback) {
  return menu != "auto" ? menu : mod_startdemos(basedir, game, content, fallback);
}

}  // namespace shooters_edge::client
