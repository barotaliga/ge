// NQUAKE'S SETTINGS AS A PRESET (`cfg_nquake`): the configs of nQuake, the QuakeWorld bundle,
// compiled into the window (`nq/`, its README says which files and their licence) and laid under
// the player's own settings while the setting is on.
//
// - **The pack** (`nquake_files`): nQuake's `autoexec.cfg`, `nquake_default.cfg`,
//   `configs/config.cfg` and `configs/preset.cfg`. While they run, `exec` finds these files and no
//   other (console.hpp's `with_files`), so the chain runs as on nQuake's first start:
//   `autoexec.cfg` execs `configs/config.cfg` (which marks the first start), then
//   `nquake_default.cfg` (an `unbindall`, then nQuake's binds and every setting), then
//   `configs/preset.cfg` (the installer's choices), then the rest of `autoexec.cfg` (its help
//   aliases and the startup message). The console's keys are kept over the `unbindall`.
// - **A baseline** (`NquakePreset`): the pack changes the game's defaults and nothing else. Every
//   setting, by nQuake's name or ours, and every key the player changes goes on top and stays
//   there; what the player never changed is not saved as theirs. It is laid:
//   - at the start and at a change of game, when the player's own files leave `cfg_nquake` on (the
//     last line naming it; `under_player`): after default.cfg and before those files;
//   - when it is on and the pack has not run this session (turned on by the command line, or in
//     the console while playing; `check`, after the start and once a frame): now, under the
//     settings and keys the player has changed (install_configs.hpp's `lay_as_defaults`).
//   With it on, a map named while no rules are set (`map dm3`) is a deathmatch, not Quake's single
//   player; `deathmatch 0`, `coop 1`, `newgame` and the menus still say otherwise.
//   Turning it off lays nothing back at once: the next start runs no pack, so the game's own
//   defaults stand again then, under the player's changes.
// - **What older saves kept of it** goes while it is off (`drop_nquake_leftovers`): they wrote the
//   pack's values as if the player had chosen them, so nQuake's went on after it was turned off.
//
// ge:summary nQuake's configs as a preset under the player's settings: cfg_nquake, the pack
// ge:keywords nquake cfg_nquake preset config-preset nquake_default autoexec first-start
// ge:keywords with_files pack-configs quakeworld-bundle
// ge:skill console shooter
// ge:test tests/shooters_edge_nquake_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string_view>

#include "console/console.hpp"
#include "shooters_edge/client/window/home_preset.hpp"

namespace shooters_edge::client {

inline constexpr std::string_view kNquakeCvar = "cfg_nquake";

struct NquakeFile {
  std::string_view name;  // as `exec` names it: "autoexec.cfg", "configs/config.cfg"
  std::string_view text;
};

// The pack: nQuake's configs as they ship.
std::span<const NquakeFile> nquake_files();

// The pack run over `con` as nQuake's first start runs it (above). Returns how many of its lines
// name a setting or command this game does not have: counted and passed over, never printed.
int run_nquake(ge::console::Console& con);

// The loaded game's own values that an older save wrote and that say no more than the pack does,
// taken away (`Cvars::drop_leftover`); a value the player chose stays. Returns how many went.
int drop_nquake_leftovers(ge::console::Console& con);

// Whether `files`, run in turn, leave `cfg_nquake` on: the last line that sets it (`cfg_nquake
// 1`, `set`, `seta`); `otherwise` when none does. A file not there is skipped.
bool nquake_in_files(std::span<const std::filesystem::path> files, bool otherwise = false);

struct NquakePreset {
  bool on = false;       // `cfg_nquake`, bound in Quake's layer (client/window/cvar_layers.cpp)
  bool laid = false;     // the pack ran while it was on, this session
  bool cleared = false;  // off, and its leftovers looked for since the player's files were read
  bool mended = false;   // earlier builds' bad defaults looked for since the files ran
  int passed_over = 0;   // the last run's lines for settings this game does not have

  // Before the player's files: the pack when they, or the setting as it stands (a change to Quake
  // from another game), leave it on. Nothing in a game without the setting.
  void under_player(ge::console::Console& con, std::span<const std::filesystem::path> files);
  // `under_player` as a hook (client/content/install_configs.hpp's `under_player`): the start's,
  // and every game change's, which lays the game's defaults afresh.
  std::function<void(std::span<const std::filesystem::path>)> under(ge::console::Console& con);
  // On and not run yet: the pack now, as the game's defaults, the player's changes on top. Off: its
  // leftovers cleared once, and run again when it is next turned on.
  void check(ge::console::Console& con);
};

// The pack as Quake's client row gives it (`ClientModule::preset`, client/window/home_preset.hpp).
extern const ConfigPreset kNquakePreset;

}  // namespace shooters_edge::client
