// THE ORDER EACH CLASSIC GAME LOADS IN: how its own client ranks the files of an install and runs
// its configs at the start, one table a game, so the window loads each game as that game loads.
//
// - **Files** (`layout`, read by content/files.hpp's `open_game_dir`): in every game a folder's
//   packs named `pak` and a digit come first by number (`pak0`, `pak1` ... `pak10`, a `.pkz` or
//   `.pk3` too), then every other pack and zip (`.pak`, `.pkz`, `.pk3`) by name; one whose name
//   starts with `_` is turned off and never mounted. Quake's folders mount their loose
//   files over those (a loose file wins), with the bundled client's folder between the base folder
//   and the game folder. Quake II's mount their loose files first and their archives over them (a
//   pack in a folder wins over a loose file there), with the rerelease's archive at the install's
//   root (`Q2Game.kpf` in its client's spelling, `root_archive`) under the base folder.
//   Quake III Arena's folders mount their loose files first too, then their zips (`.pk3`, its only
//   archive) in name order with no pack numbered ahead of another and none turned off by its name.
// - **Startup** (`start`, run by the game's own start: Shooter's Edge's `start_configs`): each
//   step in order. `main` is the install's own main config (`main_where`, `main_files`), or the
//   window's own saved config when the install has none; `own` runs the window's config after the
//   install's. Quake II's `default.cfg` comes from its packs when no copy is on disk
//   (`defaults_in_packs`): the one its pak0 holds, binds and all. Quake III Arena runs its packs'
//   `default.cfg`, its own saved config (`q3config.cfg`) and one `autoexec.cfg`, then the command
//   line.
//
// ge:summary Each classic game's load order: its files' ranks and its startup configs, in order
// ge:keywords load-order startup-order search-order game-layout archives-over-loose pkz
// ge:keywords pak-names underscore-off pack-order off-prefixes single-player-packs
// ge:keywords multiplayer-packs
// ge:keywords load_order_of start-step defaults-in-packs root-archive q2game-kpf
// ge:keywords new_game_map newgame-alias first-map title_demos demomap title-loop
// ge:keywords two_programs
// ge:skill classic shooter console vfs
// ge:test tests/shooters_edge_install_configs_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/search.hpp"

namespace ge::classic::content {

// One step of a game's startup, in the order the game runs them.
enum class StartStep : uint8_t {
  defaults,              // default.cfg
  autoexec_before_main,  // autoexec.cfg, only when the install has a main config
  main,                  // the install's main config, else the window's own saved config
  autoexec,              // autoexec.cfg, the first found
  folder_autoexecs,      // the base folder's autoexec.cfg, then the mod folder's
  postexec,              // postexec.cfg
  own,                   // the window's own saved config, when the install had a main config
  command_sets,          // the command line's +set pairs
  command_rest,          // the command line's other + commands
  postinit,              // postinit.cfg
};

// Where an install keeps its main config.
enum class MainWhere : uint8_t {
  client_configs,  // `<the bundled client's folder>/configs/<file>`
  game_folders,    // the mod folder, then the base folder
};

struct LoadOrder {
  ge::vfs::GameLayout layout;
  std::string_view client_folder;  // the bundled client's folder between base and game ("" none)
  std::string_view root_archive;   // an archive at the install's root under the base folder
  bool defaults_in_packs = false;  // default.cfg from the packs when no copy is on disk
  MainWhere main_where = MainWhere::client_configs;
  std::array<std::string_view, 2> main_files{};  // the main config's names, the first tried first
  // A command line with a `safe` or `cvar_restart` line starts without the saved settings (the
  // main config and the window's own), that line taken off the command line; the first such line.
  bool safe_start = false;
  // A start with no command on the command line (`set` lines aside) plays the game's logo film,
  // and the intro film after it the first time (`com_introplayed` then kept at 1); each empty: the
  // game has none.
  std::string_view logo_film, intro_film;
  std::vector<StartStep> start;
};

// The load order of the game whose content profile is `content` (Quake's for any other); for a
// game whose single player and multiplayer programs load differently, `multiplayer` picks the
// second's (Return to Castle Wolfenstein's: each program leaves the other's packs unmounted).
const LoadOrder& load_order_of(const ge::classic::content::Profile& content,
                               bool multiplayer = false);

// Whether the game's single player and multiplayer programs load differently, so a window playing
// both holds the packs of one of them at a time (files.hpp's `SearchPath::multiplayer`).
bool two_programs(const ge::classic::content::Profile& content);

// The map a game's own `newgame` starts on, read off a config's `newgame` alias: Quake II's
// default.cfg (`alias newgame "killserver ; ... ; map *ntro.cin+base1"`) gives `base1`, and a
// mission pack's own default.cfg, which wins on its folder's search path, names the pack's first
// map. The level string's shows (`+` joined), its new-unit `*` and its spawn spot (`$...`) are
// left off; "" when the text has no such alias.
std::string new_game_map(std::string_view config);

// The recordings a game's title loop plays, read off a config's demo aliases (Quake II's
// default.cfg: `alias d2 "demomap xdemo1.dm2 ; set nextserver d3"`), in the file's order, space
// between and the extension left off; the cinematics between them are skipped. "" when it has none.
std::string title_demos(std::string_view config);

}  // namespace ge::classic::content
