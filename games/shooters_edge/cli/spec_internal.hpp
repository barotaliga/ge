// What the player CLI's files share (spec.cpp, spec_demos.cpp): the demos commands the Spec
// lists and the helpers both call. Not part of the API: spec.hpp is.
//
// ge:summary The player CLI's internal commands and helpers shared by its files
// ge:keywords secli internal demos commands
// ge:skill shooter agent-interface
// ge:test tests/gamecli_cli_test.cpp
#pragma once

#include "shooters_edge/cli/spec.hpp"

#include "shooters_edge/cli/bots_train.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/cli/hotspots.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#include "bsp/cli/commands.hpp"
#include "capture/screenshot.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#if SE_CLASSIC_ENHANCE
#include "shooters_edge/enhance/cli/commands.hpp"
#endif
#include "console/clock_macros.hpp"
#include "console/ruleset.hpp"
#include "console/view.hpp"
#include "core/json_write.hpp"
#include "quakec/cli/commands.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "server/process.hpp"
#include "shooters_edge/cli/map_pack.hpp"
#include "shooters_edge/cli/mod_run.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_export.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_radar.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/hand.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::cli {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;

namespace detail::spec {

// The flags named for the window's settings: fs_basegame, fs_artifacts_basedir and each
// fs_basedir_<id>.
std::vector<std::string> setting_flags();

// The window's data folder (client/content/take_in.hpp).
std::string data_folder(const gc::Ctx& ctx);

// The series config's files the window reads, the program's own last (client/window/settings.hpp).
std::vector<fs::path> series_files(const gc::Ctx& ctx);

// The folders the games and what is written for them are kept in (client/content/data_folders.hpp).
cl::DataFolders data_folders(const gc::Ctx& ctx);

// Game `content`'s copy in them; "" none.
std::string taken_copy(const gc::Ctx& ctx, const ge::classic::content::Profile& content);

// The window's game and install (client/content/installs.hpp): its settings as the series config
// keeps them, each flag named for a setting (`--fs_basegame=q2`, `--fs_basedir_q2=<dir>`) over
// them.
cl::BaseGame base_game(const gc::Ctx& ctx);

// The window's choice of install and game folder, as it chooses them (`--game` its `-game`). Where
// the window would ask for the install (the folder holds no game it can play), the CLI still reads
// the folder the setting names: its settings, recordings and server lists need no packs.
cl::Args folders(const gc::Ctx& ctx);

// The window's words for the same game, install and game folder.
std::vector<std::string> game_words(const gc::Ctx& ctx);

// The recordings in the game folder, its demos/ folder and the player's own folder
// (client/content/installs.hpp's `own_files`: the install's with fs_artifacts_basedir 1), by name.
std::vector<fs::path> demo_files(const gc::Ctx& ctx, const cl::Args& a);

int cmd_demos(gc::Ctx& ctx);

int cmd_demos_play(gc::Ctx& ctx);

// The recording a name or a file names: one of `demos`' list, else a path.
fs::path find_demo_file(const gc::Ctx& ctx, const std::string& word);

bool read_bytes(const fs::path& f, std::vector<uint8_t>& out);

bool write_bytes(const fs::path& f, std::span<const uint8_t> bytes);

std::string kib(size_t bytes);

// `map pack`: the folders as the window finds them (cli/map_pack.hpp).
int cmd_map_pack(gc::Ctx& ctx);

// `demos pack <name>`: the recording (unpacked first if it is packed) as a replay file version 2
// beside it, `<name>.ged`, read back to check it gives the same bytes.
int cmd_demos_pack(gc::Ctx& ctx);

// A conversion one of the game modules has for `file` into `out` (by `out`'s extension), done
// and answered: the exit code, or -1 when no module has the pair.
int module_convert(gc::Ctx& ctx, const fs::path& file, const fs::path& out);

// `demos timeline <name>`: one player's recording as the marks several views of a match are
// lined up by (client/demos/demo_timeline.hpp): a level a row, with its server clock marks, its
// printed lines' keys and each player's path. `--json` gives every mark.
int cmd_demos_timeline(gc::Ctx& ctx);

// `demos convert <name> <file>`: the recording converted to the format `<file>`'s name asks for
// (client/demos/demo_convert.hpp), written there (beside the recording when it names no folder); a
// packed name (`.mvdz`) is packed as the recorders pack. What the target could not hold is listed.
int cmd_demos_convert(gc::Ctx& ctx);

// `demos unpack <name>`: a replay file version 2 back to the recording's own bytes beside it.
int cmd_demos_show(gc::Ctx& ctx);
int cmd_demos_unpack(gc::Ctx& ctx);
int cmd_demos_fetch_files(gc::Ctx& ctx);

// A recording's bytes as a replay file or a series: kept as they are when they are one, else
// unpacked when packed and packed as a replay file (`demos pack`'s way, checked to come back).
bool as_series_part(const fs::path& file, std::vector<uint8_t>& bytes, std::string& error);

// The name an entry of a recording keeps: its file's name less every extension.
std::string entry_name(const fs::path& file);

// `demos split <series> [<n>...]`: a demo series' recordings written beside it as replay files,
// `<series>-<n>-<entry>.ged`, each the very bytes merged into it (only entries `n`, from 1, when
// named).
int cmd_demos_split(gc::Ctx& ctx);

// `demos export <name>`: every single-view recording a replay file (.ged), a demo series (.geds)
// or a plain multiview recording holds, in the game's own format: one a player a level, or one
// player's with `--pov` (a slot or a name), in another of the game's formats with `--as`. The
// same export as `replay export` (the engine's, over cli/demo_formats.hpp); a plain multiview
// recording is packed as a replay file first. Written beside the file.
int cmd_demos_export(gc::Ctx& ctx);
int cmd_demos_pictures(gc::Ctx& ctx);

// `demos merge <series> <recording>...`: the recordings, replay files and series in order as one
// demo series (`<series>.geds`); a classic recording is packed as a replay file first.
int cmd_demos_merge(gc::Ctx& ctx);

}  // namespace detail::spec

}  // namespace shooters_edge::cli
