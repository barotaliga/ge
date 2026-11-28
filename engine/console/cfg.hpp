// CFG FILES: the player's config as data, and the order a game reads its cfgs at startup.
//
// STARTUP (`start`): `default.cfg` (the game's shipped defaults and binds), then `config.cfg`
// (what `cfg_save` last wrote), then `autoexec.cfg` (the player's own, never written by the game),
// then the command line's `+commands`; with a session's own config (`Console::set_config_file`)
// that file is the config.cfg read and written, and autoexec.cfg is skipped. A file that is not
// there is skipped silently; every other
// problem is the console's (file and line). A dedicated server reads `server.cfg` in place of the
// first three (`start_server`).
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
// ge:keywords start_server save_text describe help command-line dump template
// ge:keywords save-scope series-config one-config per-game-config
// ge:skill console
// ge:test tests/console_cfg_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"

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

// The client's startup order queued and run; `args` the command line's words.
void start(Console& c, const std::vector<std::string>& args);
// A dedicated server's: server.cfg, then the command line.
void start_server(Console& c, const std::vector<std::string>& args);

// `name` described for `help`: a cvar's value, default, range, flags and help; a command's help;
// an alias's body.
std::string describe(const Console& c, std::string_view name);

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
