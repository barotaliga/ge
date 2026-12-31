// THE PLAYER'S SETTINGS IN THE WINDOW: where they are kept, the user info they send, and the keys
// the console's binds and the menu take.
//
// - **Kept**: ONE CONFIG FOR THE SERIES, `<data folder>/settings/config.cfg`
//   (`series_settings_file`), and over it the program's own when there is one,
//   `data/settings/config.cfg` beside the program (`series_settings_files`): its lines run after
//   and win, and the settings are written to it, so a game kept on a stick or in a shared folder
//   carries its own settings; `cfg_save_global` writes the player's own instead. They hold the
//   binds the player changed (never a game's own default keys: each game keeps its own, and the
//   player's changes are laid over them, console/binds.hpp § THE DEFAULTS) and every setting in
//   our names, which every classic game reads, a game's own spellings being synonyms of them
//   (client/window/cvar_layers.hpp).
//   Beside each game, `<game folder>/settings/config.cfg` (`settings_dir`, the console's first
//   search directory) keeps only that game's own meanings of shared names (Quake II's `crosshair`).
//   Both are written (`save_settings`; unasked by `auto_save_settings`, where `cfg_save_auto`
//   says) when the menu closes, before another game is loaded and when the game quits, with the
//   catalog of every setting beside the game's (`cvars.txt`, console/catalog.hpp), which the
//   player's CLI (`secli settings`) describes and checks them by. A game folder's config from
//   before the series config held everything: it is read as the game's own file and written back
//   split.
// - **The user info**: `topcolor` and `bottomcolor` (`add_user_info_cvars`, archived) and the
//   console's `name` go to the listen server's slot 0 whenever one changes or the server is a new
//   one (`send_user_info`); a lobby's team game keeps the team's colours over the player's own.
//   `cl_speedjump` (archived, 0 by default) turns on the easy jump (shooter/speedjump_assist.hpp)
//   and says so: sent the same way, and again whenever the server's slot lost it (a rejoin).
//   `cl_speedjump_view` (archived, 0..1, 0.5) is how much of its swing the screen shows; not sent.
// - **The keys**: the mouse's buttons and wheel go to the game's binds (`mouse_to_binds`, the
//   keyboard's go with the console's keys); while CUSTOMIZE CONTROLS waits for a key, the first
//   key, button or wheel turn down this frame is handed to the menu (`keys_to_menu`).
//
// ge:summary The window's settings kept in config.cfg, the user info sent, the mouse on binds
// ge:keywords settings config-cfg save_settings settings_dir user-info topcolor bottomcolor name
// ge:keywords skin model player-model series-config one-config series_settings_file
// ge:keywords series_settings_files local-config portable relative-config cfg_save_global
// ge:keywords cfg_save_auto auto_save_settings add_auto_save_setting auto-save
// ge:keywords cl_speedjump cl_speedjump_view easy-jump
// ge:keywords mouse_to_binds keys_to_menu mouse1 mwheelup customize-controls
// ge:skill console input
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "input/event.hpp"
#include "input/state.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace shooters_edge::client {

// The line under the series config's first: what a game's own files set is not in it. A file
// without it is an older build's, which saved Quake II's `cl_run 0` as the player's for every game
// (`without_older_leftovers`, install_configs.cpp).
inline constexpr std::string_view kSeriesMark = "// each game's own defaults are left out";

// `<basedir>/<game>/settings`.
std::filesystem::path settings_dir(const std::string& basedir, const std::string& game);
// `cfg_reset`'s part here: every config of `series` with the games' files (kept_games.hpp), the
// loaded game's own and every other game's, so the next start is a first run in each. A named
// config the player saved stays. False when one could not be deleted.
bool remove_player_configs(const std::vector<std::filesystem::path>& series,
                           const std::string& basedir, const std::string& game);
// Every game folder's configs under `basedir`: `<game>/settings/config.cfg` and its own config
// `config.<game>.cfg` (classic/game_configs.hpp), never a named one; what `cfg_reset` deletes.
std::vector<std::filesystem::path> game_config_files(const std::string& basedir);
// The series' one config: `<data folder>/settings/config.cfg`, every classic game's; empty with no
// data folder (each game's file then holds everything).
std::filesystem::path series_settings_file(const std::string& data_root);
// The series config's files in the order they run: the player's (`series_settings_file`), then the
// program's own beside it, `<placed>/data/settings/config.cfg` (`placed`: the folder the program
// was placed in, the one holding the app on a Mac), when that exists and is another file; its
// lines win. The last is the one the settings are written to.
std::vector<std::filesystem::path> series_settings_files(const std::string& data_root,
                                                         const std::string& placed);
// The settings written; a line saying what failed when they cannot be. With `series`: the binds,
// aliases and every setting but the loaded game's own there (in our names, the value each has
// outside the game: console/cfg.hpp § SAVING ONE PART), and the game's own settings alone in the
// first search directory's config.cfg. Without it, or with a session's own config, all of them
// in that one file.
// While the loaded game has its own config (classic/game_configs.hpp) the changes go there and the
// series' config is left as it was, unless `to_series` (`cfg_save_global`).
bool save_settings(ge::console::Console& con, const std::filesystem::path& series = {},
                   bool to_series = false);
// The save the window makes unasked (the menu closed, another game loaded, the quit), where
// `cfg_save_auto` says (console/auto_save.hpp): 0 writes no config, only each game's folder in its
// own file (kept_games.hpp); 1 is `save_settings`; 2 writes the loaded game's own config, made when
// it has none, and of the series' config only the lines of what no one game's config may hold (the
// choice itself, the game played). A session's own config is one file: 2 is 1 there.
bool auto_save_settings(ge::console::Console& con, const std::filesystem::path& series = {});
// `cfg_save_auto`, its choice kept in the series' config (`series.back()`; with none, the first
// search directory's), whatever game is loaded. `series` outlives `con`.
void add_auto_save_setting(ge::console::Console& con,
                           const std::vector<std::filesystem::path>& series);
// `cfg_save_global`: the settings written to the player's own series config (`series.front()`),
// even when the program's own beside it is the one they are written to (`series_settings_files`).
// `series` outlives `con`.
void add_save_global_command(ge::console::Console& con,
                             const std::vector<std::filesystem::path>& series);

// `cfg_save` and `cfg_load` over the series' config: without a name `cfg_save` is the window's own
// save (`save`: the series' config and the game's own file, or the game's own config,
// classic/game_configs.hpp); a named config (`cfg_save empezar`) is the player's for every game,
// written beside the series' config (the folder of `series.back()`) and read from there first by
// `cfg_load empezar`, so it never meets a game's named config (`cfg_save_game empezar`). With no
// series' config (a session's own, no data folder) the engine's commands stay as they are.
// `series` and `save` outlive `con`.
void add_series_config_commands(ge::console::Console& con,
                                const std::vector<std::filesystem::path>& series,
                                const std::function<void()>& save);

struct UserInfo {
  int top = 0, bottom = 0;  // topcolor, bottomcolor
  int rate = 2500;          // rate (the loaded game's)
  std::string password;     // password: a closed server's
  std::string spectator;    // spectator: join to watch ("" or 0: play; 1 or a server's password)
  int msg = 1;              // msg: the lowest print level
  bool noaim = false;       // noaim: no aim help asked
  bool speedjump = false;   // cl_speedjump
  float speedjump_view = 0.5f;                                  // cl_speedjump_view
  const shooters_edge::server::RulesCommon* sent_to = nullptr;  // null: send again
  std::string name;
  int sent_top = -1, sent_bottom = -1;
  std::string skin, sent_skin;  // skin: the picture others draw you in
  // model: the figure others draw you as (players/<model>/ in their files; "": the game's own)
  std::string model, sent_model;
  // fov: the field of view a Quake II server holds the view to (its rules read it); -1 unsent
  std::string sent_fov = "-";
  // cl_stride: the walk the window draws itself (v_stride 1, v_stride_gun 2), for rules that work
  // the view out themselves (Quake II's) to leave theirs out; "0" unasked
  std::string sent_stride = "0";
};
// `topcolor`, `bottomcolor`, `skin`, `model` and `cl_speedjump` over `info` (it must outlive
// `con`), and the classic layer's `rate`, `password` and `spectator` and the `color` command.
void add_user_info_cvars(ge::console::Console& con, UserInfo& info);
// The name and colours sent to the server playing when they changed or it is a new server; to
// Quake II's rules the field of view too (`fov`), which they send back for the view.
void send_user_info(Listen& l, const ge::console::Console& con, UserInfo& info);

// This frame's mouse buttons and wheel through the game's binds; with `queue` (the frame's events)
// each button's edge at its event's own time (ui::console_time), else now.
void mouse_to_binds(ge::console::Console& con, const ge::input::InputState& in,
                    const ge::input::Queue* queue = nullptr);
// The first key, button or wheel turn down this frame to the menu waiting for one.
void keys_to_menu(shooters_edge::menu::GameMenu& menu, shooters_edge::menu::Host& host,
                  const ge::input::Queue& queue, const ge::input::InputState& in);

}  // namespace shooters_edge::client
