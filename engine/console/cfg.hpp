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
//   config.cfg read and written, and autoexec.cfg is skipped. The binds and aliases default.cfg
//   leaves are kept as the defaults (`keep_defaults`) before config.cfg runs, and the config
//   layers a program added (`Console::add_config_layer`, a game's own config.<game>.cfg) run after
//   config.cfg.
// - Every order ends with the player's START HOOK: the alias `f_start`, run once after every config
//   and the command line when the player defined one (`alias f_start "cfg_load mine"` in
//   autoexec.cfg loads their own named config at every start); without one, nothing is said. Its
//   pair, the EXIT HOOK `f_exit`, runs when the program quits (`run_exit_hook`), before its save.
// - THE DEFAULT CONFIG AND NAMED ONES: what a program saves on its own (on quit, when a menu
//   closes) goes to config.cfg, and a game's own part to config.<game>.cfg (`game_file`); a NAMED
//   config (`cfg_save empezar`) is written only when the player asks and read only by `cfg_load
//   empezar` (or the start hook), so a change made for one session is gone the next time unless
//   it was saved on purpose.
// - `server_order`: a dedicated server's `server.cfg`, then the command line (a server with
//   layers passes its own: server/config.hpp).
// - A classic game passes its own order (games/shooters_edge/classic/content/load_order.hpp, run by
// Shooter's
//   Edge's `start_configs`).
//
// SAVING (`Console::save_text`, the `cfg_save` command) writes, in a stable order a diff can
// read: a header line (`kSavedHeader`), then ONLY WHAT THE PLAYER CHANGED from the defaults (so a
// later change to the shipped defaults reaches every setting they never touched): each bind they
// changed or unbound (mode, then key), each alias they made or changed (by name, the temporary
// ones never), each archived cvar whose value is not its default (by name) and every created
// user-info key (`setinfo`), then each SAVE PART a subsystem added (`Console::add_save_part`: the
// HUD's `hud_element` lines), by its name. `SaveScope{.bind_changes = false, .setting_changes =
// false}` is the whole snapshot instead: `unbindall`, every bind, every archived cvar. `cfg_reset`
// deletes config.cfg, so the defaults rule until the next save. Values are quoted; a `$` is written
// `$$` so it reads back as written. A setting the code archives is written as its name and value
// (`r_bloom "0.2"`), so a name no game has any more (renamed or taken away) is left out quietly
// when the file is read (one line in the scrollback names them, no error) and is gone from the next
// save, a game's own value of it (`seta q1:r_bloom`) too; what only a `seta` made (a player's own
// variable) or archived is written with `seta`, which makes it again.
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
// The player's START and EXIT HOOKS (STARTUP above): aliases the program runs when the player
// defined them, with no gate (a team's events wait for a teammate; these never do).
inline constexpr std::string_view kStartHook = "f_start";  // last in `start`, once
inline constexpr std::string_view kExitHook = "f_exit";    // on quit, before the program's save
// The first line cfg_save writes (SAVING above), and the one it wrote before settings were written
// by their names (every one with `seta`, so there a `seta` of a name no game has is left out too).
inline constexpr std::string_view kSavedHeader =
    "// written by cfg_save: what you changed from the defaults: binds, aliases, settings";
inline constexpr std::string_view kOldSavedHeader =
    "// written by cfg_save: every archived cvar, alias and bind";

// One step of a startup order (STARTUP above).
struct StartStep {
  enum class Kind : uint8_t {
    file,           // `file`, run to its end when it is there
    command_sets,   // the command line's `+set` pairs
    command_rest,   // its other `+commands`
    command_line,   // the whole command line, in its own order
    own,            // `run`: the program's own step
    keep_defaults,  // the binds and aliases as they stand become the defaults (binds.hpp)
  };
  Kind kind = Kind::file;
  std::string file;
  std::function<void()> run;
};
// The engine's client order and a dedicated server's (STARTUP above).
std::vector<StartStep> client_order(const Console& c);
std::vector<StartStep> server_order();
// A config's file name: `name` with ".cfg" put on when it has no extension, so `cfg_save mine` and
// `cfg_save mine.cfg` are one file. Every cfg command names its file through this.
std::string cfg_file_name(std::string_view name);
// NAMED CONFIGS IN A FOLDER (a game's own configs): `save_named` writes `scope`'s part of the
// config (pretty, cfg_tidy.hpp) to `dir`/cfg_file_name(`name`) and prints what it wrote or why it
// could not; `dir` empty is the config folder itself. Refused, with a line saying so, when the
// folder or the name leads out of the config folder. `load_named` runs that file and answers
// whether it was there (a missing file prints nothing).
bool save_named(Console& c, std::string_view dir, std::string_view name,
                const SaveScope& scope = {});
bool load_named(Console& c, std::string_view dir, std::string_view name,
                Source source = Source::local);
// The alias `alias` run to its end when the player defined it; false (and nothing said) when not.
bool run_hook(Console& c, std::string_view alias);
// THE EXIT HOOK: a program calls it once as it quits, before its own save of config.cfg and before
// shutting down (`alias f_exit "cfg_save mine"` keeps a named config on the way out).
bool run_exit_hook(Console& c);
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
