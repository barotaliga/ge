// A DEDICATED SERVER'S PROCESS: what every game's `<game>_server` binary runs (cmake/Server.cmake's
// `ge_add_server` links a three-line main that calls `server_main` with the game's ServerGame).
//
// THE SETTINGS, later winning (config.hpp, docs/servers.md § The settings):
// 1. each cvar's fallback (server.hpp's ServerConfig, the game's default port and map);
// 2. the base game directory's `server.cfg` (`<root>/<base>/server.cfg`: `--root`, default the
//    working directory; `--base`, default the game's), then the one under `--keep`;
// 3. each mod's `server.cfg`, lowest first (`--mod=a,b`);
// 4. a profile (`--cfg=duel`: duel.cfg from the highest directory that has one);
// 5. the port's own file, `servers/<port>.cfg`, the base game's then each mod's;
// 6. the command line: the flags below, then any `+command args` (`+set sv_hostname "Arena"`).
// A cfg's mistake is printed at its file and line and stops the server before it opens.
// `--explain[=prefix]` prints every server value, where it was set and what it overrode, and
// exits.
//
// THE FLAGS (each a cvar, server.hpp): --name --description --ip --port --maxclients --map
// --seed --password --visibility --motd --admin; where the settings are read: --root --keep --base
// --mod --cfg --explain; and how the process runs: --for --status --realtime --offline --log
// --replay
// --record --commands --ports --scale --manual --help (`--manual=PATH`: every setting, command and
// flag written for the reference manual, console/manual.hpp, then quit).
//
// MANY SERVERS IN ONE PROCESS (`--ports=27500,27501`, or `27500-27503`): a server on each port,
// every one with its own console, settings, sockets and match, from the same flags and server.cfg,
// each then reading its own `servers/<port>.cfg` (so `qw/servers/27501.cfg` makes 27501 a duel
// server while 27500 stays the folder's deathmatch). Each runs on a thread of its own, but they
// take turns (one runs a frame at a time, the others waiting for theirs), so the games share
// nothing unguarded. Every line a server prints starts with its port (`[27501] `); the terminal's
// typed lines go to one of them, `@PORT` picks which, `@PORT LINE` runs a line on one and `@all
// LINE` on every one (a commands file's lines the same, an untagged one going to every server).
// `quit` ends the server it runs on; the process ends with the last. The machine's one LAN
// discovery port is the first server's. A setting one server takes alone (an own account
// service's sv_accountport, sv_tvport, sv_http_port, a log file's name) is set per port in its
// file. `--port`, `--offline`, `--replay`, `--record`, `--log` and `--manual` are one server's
// and refused with `--ports`; `--explain` explains each port's values in turn.
//
// SERVERS AS THEY ARE NEEDED (`--scale`, or `--scale=FILE`): one process on each game's one port,
// servers started behind it when people come (scale_run.hpp, docs/servers.md).
//
// THE CONSOLE AT RUN TIME: with `--commands=PATH` the server runs each line added to that file
// (a launcher's way in: spawn.hpp's hosted_command), a few times a second. `mod <dirs>` there
// switches the mods: the layers read again (server_switch_mods) and the match restarted under
// them, on the same port.
//
// STOPPED BY A SIGNAL (Ctrl-C, `kill`, a service manager), the process ends as `quit` ends it: the
// players told, the recordings finished, the exit code 0. A second signal ends it at once.
//
// THE FEATURES (feature.hpp): a game on the core's own session gets the administrator's
// (admin.hpp: status, kick, bans in a file, rcon over the session, the log), their cvars read
// with the rest; a game with its own protocol answers its own clients and gets none.
//
// THE RUN: the banner, a status line every `--status` seconds of server time, the digest at the
// end, the input log written when asked, the match recorded as a replay file with `--record=PATH`
// (record.hpp); `--replay` runs a log again and names the first frame that leaves it (exit 2).
// Frames are paced to the wall clock only with `--realtime`; the run itself never reads it. With
// no `--for`, `--offline` or `--replay` the process is a server people play on: paced to the wall
// clock until it is stopped. A game's window steps the same run from its own frame (hosted.hpp).
//
// ge:summary A dedicated server's process: flags, server.cfg, the run loop, status, digest, replay
// ge:keywords server_main dedicated-server server-cfg flags command-line port ip name description
// ge:keywords maxclients bots realtime offline replay input-log status digest server_configure
// ge:keywords keep kept_dir
// ge:keywords root base mod profile explain mod-switch server_switch_mods commands-file
// ge:keywords sync_created server_follow_console setting-changed game-told set-at-run-time
// ge:skill net
// ge:test tests/server_core_test.cpp
// ge:keywords ports many-servers one-process multi-port host_main port-cfg servers-folder
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "server/config.hpp"
#include "server/feature.hpp"
#include "server/server.hpp"

namespace ge::server {

struct AdminFeatures;
struct OrderFeatures;

// The folder everything the server writes for its game goes in: `<keep>/<base>`, or `<root>/<base>`
// when `--keep` names none.
std::filesystem::path kept_dir(const ServerConfig& c, const std::string& base);

// The settings worked out for `game`: the cvars bound to `config` on `console`, the layers read
// (config.hpp: through the console's reader, `--root` setting its search path) with every value's
// source kept in `cfg` (which, like `config`, must outlive the console), then the command line
// `args` (flags and `+commands`, without the program's name). False with `error` (the flag, file
// or line and the next action).
// With `features`, theirs are attached (their cvars and commands) before the layers are read.
bool server_configure(console::Console& console, const std::vector<std::string>& args,
                      ServerConfig& config, ServerCfg& cfg, const ServerGame& game,
                      std::string& error, Features* features = nullptr);

// The features every server's process runs for `game`, over `admin` and `order` (which must outlive
// `f`): the admin's tools and the talk rule, or for a game that answers its own clients the log
// alone. Their settings are then a server's too.
void process_features(Features& f, AdminFeatures& admin, OrderFeatures& order,
                      const ServerGame& game);

// What a game's declared word did when run (add_game_words).
enum class GameWordRun : uint8_t { taken, refused, no_game };
// The game's declared console words (ServerGame::words) registered on `console` in the game's
// own layer (`game:<id>` of the console's manual pass), each running `run` with the whole line,
// each `also` spelling a synonym; a name the console has already is skipped (the core's wins).
// A refused line or one with no game prints what happened.
void add_game_words(console::Console& console, const ServerGame& game,
                    std::function<GameWordRun(const std::string& line)> run);
// The game's spellings of the core's commands (ServerGame::command_names) as synonyms on `console`
// in the game's own layer, as add_game_words places its words; returns how many were added (a name
// the console has already, or a command it lacks, is skipped).
int add_command_names(console::Console& console, const ServerGame& game);

// THE CREATED SETTINGS (`ServerConfig::created`: what `set` made that nothing registered, a mod's
// or the game's rules' own) brought up to the console's. A game reads them once, at `create`;
// after that the console knows the name, so a line that sets it (`fraglimit 50`, `set fraglimit
// 50`, a vote, rcon) never reaches the game as an unknown line. So with a game up (`state`), each
// one whose value moved, or that is new, is offered to `ServerGame::console` as the line `<name>
// <value>` (the value quoted when it has a space, a semicolon or nothing in it); a game that does
// not take the line is left alone. `state` null: `config.created` filled, nobody told. Returns
// the lines the game took. THE GAME'S DECLARED RULES (`ServerGame::rules`) go the same way:
// `create` reads them once from `ServerConfig::rules`, and one that moved since is offered as its
// line; one put back to empty (the game's own default) is not, as no line says that: the next map's
// create reads it.
int sync_created(const console::Console& console, ServerConfig& config, const ServerGame& game,
                 void* state);

// What the console set since the last call, told to the running server and its game: the core's
// settings taken (`server_take_settings`, which puts a refused one back), then every created
// setting and rule that moved offered as its line (`sync_created`), so the game never plays by a
// value that was refused. Returns the line for the operator, "" when all was taken. The dedicated
// server calls it before a frame whenever the console set anything (`ServerCfg::sets`).
std::string server_follow_console(Server& s, console::Console& console, ServerConfig& config,
                                  TakenSettings& taken);

// The line under a declared rule's value on the console: what the running match plays by
// (`ServerGame::rule_now`), "" when the setting is no declared rule, no game is up (`state` null),
// the game has nothing to say, or it says what the console holds (numbers compared as numbers).
std::string rule_note(const ServerGame& game, const void* state, const console::Cvar& cvar);

// THE MOD SWITCH (`mod arena,ctf` on the server's console): every server value back to its
// fallback, the search path remounted over `mods` (lowest first; none: the base game alone),
// `sv_mod` set, and the layers read again with the command line kept in `cfg`, so a mod's
// server.cfg takes over what it sets and the command line still wins. The running match is the
// caller's to restart under `config`. False with `error` when a layer refuses; the mods before
// are then read again and kept. With `fs_autoexec` 0 only the search path and `sv_mod` change:
// no value is reset and no layer read.
bool server_switch_mods(console::Console& console, ServerCfg& cfg, const ServerConfig& config,
                        const std::vector<std::string>& mods, std::string& error);

// The flags' help, for `game`.
std::string server_help(const ServerGame& game);
// The flags as the reference manual lists them (console/manual.hpp).
std::vector<console::FlagDoc> server_flag_docs(const ServerGame& game);

// The whole process: 0 done, 1 refused (a flag, a cfg, a socket), 2 a replay that left its log.
// `manual`: what `--manual` writes about the program (its id and name, the game it serves and the
// pass, the flags its own main takes before these); empty, the binary and the game's title.
int server_main(int argc, char** argv, const ServerGame& game,
                const console::ManualInfo& manual = {});

}  // namespace ge::server
