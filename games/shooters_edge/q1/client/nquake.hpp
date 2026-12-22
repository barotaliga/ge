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
// - **The order, as nQuake keeps it** (`NquakePreset`): nQuake lays its defaults over the
//   player's config once, on the first start, and saves the two together; from then on the
//   player's saved config holds them. Here the saved settings hold every setting too, but the
//   binds and aliases a start runs before the player's files are the game's defaults and are not
//   saved, so:
//   - at the start, when the player's own files leave `cfg_nquake` on (the last line naming it;
//     `under_player`), the pack runs after default.cfg and before them: its binds and aliases
//     are the defaults the player's own changes sit on, and the player's saved settings win;
//   - when it is on and the pack has not run this session (turned on by the command line, or in
//     the console while playing; `check`, after the start and once a frame), the pack runs now,
//     over the settings as they stand, as nQuake's first start does. The next save keeps them.
//   Turning it off lays nothing back: the settings stay as they are, and the next start runs no
//   pack, so nQuake's binds and aliases are gone then.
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
#include "shooters_edge/client/home_preset.hpp"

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

// Whether `files`, run in turn, leave `cfg_nquake` on: the last line that sets it (`cfg_nquake
// 1`, `set`, `seta`); `otherwise` when none does. A file not there is skipped.
bool nquake_in_files(std::span<const std::filesystem::path> files, bool otherwise = false);

struct NquakePreset {
  bool on = false;      // `cfg_nquake`, bound in Quake's layer (client/cvar_layers.cpp)
  bool laid = false;    // the pack ran while it was on, this session
  int passed_over = 0;  // the last run's lines for settings this game does not have

  // Before the player's files: the pack when they, or the setting as it stands (a change to Quake
  // from another game), leave it on. Nothing in a game without the setting.
  void under_player(ge::console::Console& con, std::span<const std::filesystem::path> files);
  // `under_player` as a hook (client/install_configs.hpp's `under_player`): the start's, and every
  // game change's, which lays the game's defaults afresh.
  std::function<void(std::span<const std::filesystem::path>)> under(ge::console::Console& con);
  // On and not run yet: the pack now, over the settings as they stand. Off: run again when it is
  // next turned on.
  void check(ge::console::Console& con);
};

// The pack as Quake's client row gives it (`ClientModule::preset`, client/home_preset.hpp).
extern const ConfigPreset kNquakePreset;

}  // namespace shooters_edge::client
