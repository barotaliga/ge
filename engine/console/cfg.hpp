// CFG FILES: the player's config as data, and the order a game reads its cfgs at startup.
//
// STARTUP (`start`): every program starts through one function, from an ORDER given as data: the
// steps in turn, each a file run when it is there (to its end, waits and all), the command line's
// `+set` pairs, its other `+commands`, the whole line, or a step of the program's own (a classic
// install's main config, a pack's default.cfg, a server's layer). A file that is not there is
// skipped silently; every other problem is the console's (file and line).
// - `client_order`: `default.cfg` (the game's shipped defaults and binds), then `config.cfg` (what
//   `cfg_save` last wrote), then `autoexec.cfg` (the player's own, never written by the game), then
//   the command line; with a session's own config (`Console::set_config_file`) that file is the
//   config.cfg read and written, and autoexec.cfg is skipped.
// - `server_order`: a dedicated server's `server.cfg`, then the command line (a server with
//   layers passes its own: server/config.hpp).
// - A classic game passes its own order (games/shooters_edge/classic/content/load_order.hpp, run by
// Shooter's
//   Edge's `start_configs`).
//
// SAVING (`Console::save_text`, the `cfg_save` command) writes, in a stable order a diff can
// read: a header line (`kSavedHeader`), `unbindall`, every bind (mode, then key), every alias but
// the temporary ones (by name), every archived cvar (by name) and every created user-info key
// (`setinfo`). Values are quoted; a `$` is written `$$` so it reads back as written. A setting the
// code archives is written as its name and value (`r_bloom "0.2"`), so a name no game has any
// more (renamed or taken away) is an unknown line when the file is read and is gone from the next
// save; what only a `seta` made (a player's own variable) or archived is written with `seta`,
// which makes it again.
//
// SAVING ONE PART (`save_text(SaveScope)`): the binds or not, and only the settings of the layers
// `layers` accepts (console/cvar.hpp § LAYERS), each with the value it has THERE: a definition a
// later layer set aside (`own`) gives the value it keeps; a setting met as `same` belongs to the
// layer that first registered it, with the player's value when they set one and that layer's own
// otherwise; a name no accepted layer defines is left out. So a series' one config (every layer
// but the loaded game's) never takes a game's own meaning of a shared name, and the game's own
// file holds only those. The binds may be only the player's changes (`bind_changes`,
// binds.hpp § THE DEFAULTS) and the aliases only the player's (`keep_alias_defaults`), so the
// series' config keeps no game's default keys or aliases.
//
// ge:summary Cfg files: the startup order (default, config, autoexec, +commands), saving, help
// ge:keywords cfg config cfg_save config-cfg autoexec default-cfg server-cfg start
// ge:keywords start-order client_order server_order start-step split_command_line save_text
// ge:keywords describe help command-line dump template
// ge:keywords save-scope series-config one-config per-game-config
// ge:skill console
// ge:test tests/console_cfg_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "console/words.hpp"

namespace ge::console {

inline constexpr std::string_view kDefaultFile = "default.cfg";
inline constexpr std::string_view kConfigFile = "config.cfg";
inline constexpr std::string_view kAutoexecFile = "autoexec.cfg";
inline constexpr std::string_view kServerFile = "server.cfg";
// The first line cfg_save writes (SAVING above), and the one it wrote before settings were written
// by their names: a file with the older line has its `seta` lines of names no game has left out
// as it is read, once (the next save writes the newer line).
inline constexpr std::string_view kSavedHeader =
    "// written by cfg_save: binds, aliases, settings by name, the player's own with seta";
inline constexpr std::string_view kOldSavedHeader =
    "// written by cfg_save: every archived cvar, alias and bind";

// One step of a startup order (STARTUP above).
struct StartStep {
  enum class Kind : uint8_t {
    file,          // `file`, run to its end when it is there
    command_sets,  // the command line's `+set` pairs
    command_rest,  // its other `+commands`
    command_line,  // the whole command line, in its own order
    own,           // `run`: the program's own step
  };
  Kind kind = Kind::file;
  std::string file;
  std::function<void()> run;
};
// The engine's client order and a dedicated server's (STARTUP above).
std::vector<StartStep> client_order(const Console& c);
std::vector<StartStep> server_order();
// `order` run on `c`, each step to its end before the next; `args` the command line's words.
void start(Console& c, std::span<const StartStep> order, const std::vector<std::string>& args);
// The command line's words split into its `+set` pairs and its other `+commands`, each with its
// `+` (a first word without one given it).
void split_command_line(const std::vector<std::string>& args, std::vector<std::string>& sets,
                        std::vector<std::string>& rest);

// `name` described for `help`: a cvar's value, default, range, flags and help; a command's help;
// an alias's body.
std::string describe(const Console& c, std::string_view name);
// What `help <name>` prints, in a player's words (console/words.hpp § THE ANSWER): a cvar's
// value, help and values; a command's usage, help and values; an alias's body.
// The values a setting takes by its kind and range ("0 or 1", "a number 0 to 1", "text").
std::string range_text(const Cvar& v);

std::vector<std::string> help_answer(const Console& c, std::string_view name);
// A cvar's answer (console/words.hpp `cvar_answer`) with what a meta-cvar adds: the meta that set
// it, or a meta's levels. What its name typed alone prints.
// `detail` how much (console/words.hpp kAnswerValue..kAnswerFull); a meta's levels come with full.
std::vector<std::string> setting_answer(const Console& c, const Cvar& v, int detail = kAnswerFull);
// The RELATED names a setting's or command's answer lists, names split by spaces: the ones stored
// with it (`CvarSpec::related`, `set_command_related`) first, then every setting or command its
// help or values name (a word with a "_" or a leading "+"), then its parent (the name with its last
// "_<word>" taken off, when that is a setting or command), its own sub-settings and commands (the
// name, "_" and one more word), and its family (the names that share its stem, when the stem is
// more than a category's prefix: hud_ammo_x and hud_ammo_y, adr0 and adr1), at most `most` in
// all, never the name itself.
std::string related_names(const Console& c, std::string_view name, std::string_view stored,
                          std::string_view help, std::string_view values, size_t most = 8);
// The same over a table of settings alone (a game's rules outside any console); `c`, when not
// null, adds its commands.
std::string related_names(const Cvars& cvars, const Console* c, std::string_view name,
                          std::string_view stored, std::string_view help, std::string_view values,
                          size_t most = 8);

// A cfg of every cvar a player may set, each commented with its help and range and set to its
// default (`ge cfg dump`): the starting point for a config of one's own.
std::string dump_text(const Console& c);

// The flags as letters (A archived, U user info, S server info, V server's, C cheat, L latched,
// R read-only, * created).
std::string flags_text(uint32_t flags);
// One `cvarlist` line: the flags, the name, the value, a meta's or an implied value's mark, the
// help.
std::string cvar_list_line(const Cvars& cvars, const Cvar& v);

}  // namespace ge::console
