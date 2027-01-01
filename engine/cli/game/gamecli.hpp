// A PLAYER'S GAME CLI: everything a player does with a game except the playing, as commands an
// agent can run for them (`<game>_cli`, docs/gamecli.md): the settings in the player's config,
// the servers out there and one server's players, a server hosted (in the window or as a
// dedicated process) and stopped, a friend's game joined, a server's remote console, the logs of
// what it launched. `ge` is the developer's command line; this is the player's.
//
// THE LAYERS. Every command a game's CLI answers is one row of a `Command` table. The engine's
// rows (`engine_commands`, this module) are the generic ones and work for every game through the
// `Spec` the game fills: its programs' names, its ports, its server protocol (net/server_list.hpp's
// `ServerQuery`, the remote console's packet), where it keeps its settings (`locate`) and the words
// that start its window on a server or a map. A plugin a game links adds its own group (a row's
// `group` names it: enhance's `content`); the game adds the rows only it has. The game's
// main is its Spec and one call:
//
//   int main(int argc, char** argv) { return ge::gamecli::main(argc, argv, my_game_cli()); }
//
// built by `ge_add_game_cli` (cmake/GameCli.cmake) at the build's root beside the window and the
// dedicated server, so the CLI finds both beside itself.
//
// THE ANSWER. Text by default, a few lines an agent or a person reads; with `--json`, one object:
// `{"command", "ok", "result", "summary", "next"}` on success and `{"command", "ok": false,
// "exit", "error", "next"}` on a refusal, `next` the action to take. Exit codes: 0 done, 1 refused
// (the error says why and what next), 2 a usage error. `help --json` is the whole catalog;
// `skill` prints a SKILL.md an agent installs to drive the game, generated from the same rows, so
// it never falls behind them.
//
// ge:summary A player's game CLI: the command table, the game's Spec, the answer, help and skill
// ge:keywords gamecli game-cli player-cli secli agentic settings servers host join
// ge:keywords rcon players logs command-table spec places answer json help skill catalog
// ge:keywords place game_words game-word path-command
// ge:keywords engine_commands locate join_words listen_words
// ge:skill agent-interface
// ge:test tests/gamecli_cli_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cli/toolkit/call.hpp"
#include "console/console.hpp"
#include "hops/forward/routes.hpp"
#include "net/server_list.hpp"
#include "net/shared_servers.hpp"
#include "server/server.hpp"

namespace ge::hub {
struct HubSpec;
}

namespace ge::console {
struct Ruleset;
}
namespace ge::serverlist {
struct BrowserGame;
}

namespace ge::gamecli {

// One more of the game's folders or files that `path` shows (the screenshots, the recordings, the
// saves): `path <name>` prints it and, for a folder, lists its files, newest first.
struct Place {
  std::string name;  // the word `path <name>` asks by: one word, lower case (`screenshots`)
  std::string path;  // the folder or the file
  std::string what;  // one line for people
  // More folders whose files `path <name>` lists with the first (the recordings a game keeps in
  // two places), and the endings a listed file has ("" none: every file).
  std::vector<std::string> also;
  std::vector<std::string> endings;
};

// Where a game keeps what its CLI reads and writes, as the game's `locate` works it out.
struct Places {
  std::string game;     // the game these are for, for people ("": the game's title)
  std::string install;  // the game's install: its content, server.cfg's directory under it
  // Where the game's servers keep what they write, when not beside the game (`--keep`,
  // engine/server/config.hpp; "": `install`): `server set` writes its server.cfg there.
  std::string keep;
  std::string settings;  // the folder of the player's config.cfg and the catalog (cvars.txt)
  std::string series;    // a series' one config the game reads before config.cfg ("": none)
  std::string own;       // the game's own config read after config.cfg, over it ("": none)
  std::string logs;      // where the programs the CLI starts write their output
  std::string state;     // where the CLI keeps the servers it hosts
  // Configs the game reads before the series' one, in order (a file it keeps one kind of setting
  // in): read by `settings`, never written, since a line in a later config wins.
  std::vector<std::string> first;
  // The folders `cfg_load <name>` and `exec` find configs in, the first also the one `cfg_save
  // <name>` writes to (none: `settings`).
  std::vector<std::string> configs;
  // The file the running window holds its mark on (core/running_mark.hpp), so a config it writes
  // as it quits is not changed under it ("": not known).
  std::string running;
  std::string hub_cfg;  // the hub's hub.cfg ("": where a hub started in this folder looks)
  std::vector<std::string> masters;  // masters the install names, beside the player's sb_masters
  std::vector<Place> more;           // the game's own folders and files beyond these (`path`)
};

// A word that names one of the games a CLI serves (`path quake3`): the flag it stands for, as if
// `--<flag>=<value>` were given.
struct GameWord {
  const char* word;   // `quake3`
  const char* flag;   // `fs_basegame`
  const char* value;  // `q3`
};

struct Ctx;
using RunFn = int (*)(Ctx& ctx);

// One command: `name` is one or two words (`settings set`); the longest name the command line
// starts with runs.
struct Command {
  const char* name;
  const char* args;     // the positional words, as help shows them ("<name> <value>")
  const char* summary;  // what it does, one line
  const char* example;  // a whole command line
  const char* group;    // who provides it: "engine", a plugin's name, the game's
  RunFn run;
};

// A flag a command reads (shown by `help`); every flag is `--name=value` or `--name`.
struct Flag {
  const char* name;
  const char* value;  // "" for a switch
  const char* help;
};

// The flags one command reads beyond every command's (a plugin's or the game's command names its
// own in `Spec::command_flags`).
struct CommandFlags {
  const char* command;
  std::vector<Flag> flags;
};

// Whose settings a command is about (`--side`, sides.hpp).
enum class Side : uint8_t { client, server, tv, proxy, hub, forward, all };

// A program of the game that keeps no config file: its settings are words on its command line, each
// a flag here, found by `settings search` and listed by `settings list` with `--side`.
struct SideProgram {
  Side side = Side::tv;
  std::vector<Flag> flags;
};

// What a host was asked for (the `host` command's flags, read by the engine).
struct HostAsk {
  std::string map, name, password;
  int port = 0, maxclients = 0;  // 0: the game's own default
  bool open_port = false;        // ask the home router to forward the port (sv_open_port)
  std::string gateway;           // the router to ask (sv_gateway; "": the default route's)
  // Listed at this rendezvous (`--listed`: sv_rendezvous, sv_visibility listed), so players find
  // it in their browser even behind a home router ("": not listed).
  std::string rendezvous;
  // A window hosting: the console file it runs the lines `host send` appends to
  // (server/spawn.hpp's hosted_commands_path), for the game's words to hand it.
  std::string commands;
};

// How a game's servers are asked: its protocol for the status, the forwarders' lists and the remote
// console, and its usual ports.
struct Asks {
  uint16_t default_port = 27500;
  uint16_t lan_first = 27500, lan_last = 27500;  // the ports a LAN broadcast reaches
  uint16_t master_port = 27000;                  // a master named without a port
  net::ServerQuery query;                        // the status and the listing
  forward::RouteQuery routes;                    // the forwarders' lists (none: empty)
  size_t (*rcon)(std::string_view password, std::string_view command, uint8_t* out,
                 size_t cap) = nullptr;
  bool (*read_rcon)(const uint8_t* data, size_t size, std::string& text) = nullptr;
  // The game as the shared masters' files name it ("": any), for `Spec::masters`' list.
  std::string shared_game;
};

// THE GAME'S HALF. Every pointer may be null: the commands that need it then say the game lacks
// it.
struct Spec {
  const char* game = "game";   // its folder and programs' stem: `shooters_edge`
  const char* title = "Game";  // its name for people
  const char* cli = "game_cli";
  const char* window = "";                // the window's program ("": none)
  const char* server = "";                // the dedicated server's program ("": none)
  const char* prefs_org = "gameengine2";  // the per-user folder the window keeps its state in
  const char* prefs_app = "game";
  uint16_t default_port = 27500;
  uint16_t lan_first = 27500, lan_last = 27500;  // the ports a LAN broadcast reaches
  uint16_t master_port = 27000;                  // a master named without a port
  net::GameMasters masters;                      // shipped with the game, and whose are asked
  // The player's data folder, whose `servers/` holds the shared masters every program of the game
  // reads, for a game whose data folder is not `prefs_dir` itself (or can be moved). Asked when
  // `--shared-servers` is not given; none, or an empty answer: `prefs_dir`.
  std::function<std::string(const Ctx& ctx)> data_folder;
  net::ServerQuery query;      // the server browser's protocol
  forward::RouteQuery routes;  // its forwarders' lists (`route`; none: empty)
  // The dedicated server's game: its settings (`server settings`, `server set`) are worked out
  // in this process exactly as the server works them out (engine/server/main.hpp).
  const server::ServerGame* server_game = nullptr;
  // The same for a CLI that serves several games: the one `ctx` names, in place of `server_game`;
  // may be null.
  const server::ServerGame* (*server_game_of)(const Ctx& ctx) = nullptr;
  // The game's hub (`--side=hub`: its hub.cfg); null: it has none.
  const hub::HubSpec* hub = nullptr;
  std::vector<SideProgram> programs;  // the TV, the proxy, the forwarder
  // How servers of the game `ctx` names are asked, for a CLI that serves several games: in place of
  // `query`, `routes`, `rcon`, `read_rcon` and the ports above; may be null.
  Asks (*asks_of)(const Ctx& ctx) = nullptr;
  // What the game `ctx` names gives its own server browser page beyond how its servers are asked,
  // which is filled already (serverlist/server_browser.hpp): its filters, the words its servers and
  // maps are read by, whether the player has a map, what else a join takes, how a match is watched.
  // The lists asked are not its to fill: the CLI sets `shipped` and the servers folder after it.
  // `servers find` and `servers join` then show and refuse what the page does. Its functions
  // outlive the call: they keep copies, never `ctx` itself. May be null.
  void (*browser_game)(const Ctx& ctx, serverlist::BrowserGame& game) = nullptr;
  // Words added to a dedicated server's command line (`host --dedicated`): the game it runs, for a
  // program that runs several; may be null.
  void (*dedicated_words)(const Ctx& ctx, std::vector<std::string>& words) = nullptr;
  // The remote console's request and its reply's text (false: not a reply).
  size_t (*rcon)(std::string_view password, std::string_view command, uint8_t* out,
                 size_t cap) = nullptr;
  bool (*read_rcon)(const uint8_t* data, size_t size, std::string& text) = nullptr;
  // The settings the CLI registers itself from the game's libraries it links (those without a
  // window), so they are described before the game has written its catalog; may be null.
  void (*add_cvars)(console::Console& con) = nullptr;
  // The game's own scripting on a console, for the game `ctx` names (its game values, its
  // functions, the commands its configs use: `script help`); may be null.
  void (*add_script)(const Ctx& ctx, console::Console& con) = nullptr;
  // The game's own spellings of settings on a console, for the game `ctx` names (its layer: the
  // synonyms its names reach ours by: every `settings` command); may be null.
  void (*add_game_layer)(const Ctx& ctx, console::Console& con) = nullptr;
  // The rulesets' book of the game `ctx` names (`script help rulesets`); may be null.
  std::span<const console::Ruleset> (*rulesets)(const Ctx& ctx) = nullptr;
  // The places; false with `error` (what is missing and the next action).
  bool (*locate)(const Ctx& ctx, Places& out, std::string& error) = nullptr;
  // The window's command line to join `address` (with `--password`'s value, when given, as the
  // password it sends; `spectate_words` the same), and to host a listen server on `ask`.
  void (*join_words)(const Ctx& ctx, const std::string& address,
                     std::vector<std::string>& words) = nullptr;
  void (*listen_words)(const Ctx& ctx, const HostAsk& ask,
                       std::vector<std::string>& words) = nullptr;
  // The window's command line for its SETTINGS REPORT: the whole start a player's own start makes,
  // no window shown, then `console::answer_lines` on the file `ask`, then its end with no
  // config saved and no running mark held; the catalog (console/catalog.hpp) is written, so the
  // other commands know every setting of the game. What `config` and `settings trace` answer from,
  // so they say what the game really ends up with; null: they work it out from the configs in the
  // CLI.
  void (*report_words)(const Ctx& ctx, const std::string& ask,
                       std::vector<std::string>& words) = nullptr;
  // A hub's links (`link open`, hub/link.hpp): the window's command line to watch `address` as a
  // spectator, to watch a TV node's stream, and to play a replay file (version 2) kept at
  // `path` (false with `error` when the game cannot play it). Null: the game cannot.
  void (*spectate_words)(const Ctx& ctx, const std::string& address,
                         std::vector<std::string>& words) = nullptr;
  void (*tv_words)(const Ctx& ctx, const std::string& node, uint32_t stream,
                   std::vector<std::string>& words) = nullptr;
  bool (*demo_words)(const Ctx& ctx, const std::string& path, std::vector<std::string>& words,
                     std::string& error) = nullptr;
  std::vector<Command> commands;  // the plugins' and the game's rows, after the engine's
  std::vector<Flag> flags;        // the game's own flags (`--basedir`), every command takes them
  // The words naming each game this CLI serves, a series' games (`path <game>`); empty: one game.
  std::vector<GameWord> game_words;
  std::vector<CommandFlags> command_flags;  // the flags of the plugins' and the game's commands
  // What the game offers the toolkit's rows that need it (engine/cli/toolkit/call.hpp,
  // `Row::needs`): "qc" (the quakec plugin's tool, which `tool` runs), "mod" (C++ mod packages); a
  // row whose need is not listed is not offered.
  std::vector<std::string> offers;
  toolkit::ToolRunner tool;
  // The game's demo writers (replay/export.hpp), tried in order by `replay export`, which is
  // offered when `offers` lists "demo-export".
  std::vector<replay::DemoFormat> demo_formats;
  // The game's readers of single-view demos (replay/merge.hpp), tried in order by `replay
  // merge`, which is offered when `offers` lists "demo-merge".
  std::vector<replay::ViewReader> view_readers;
  // The game's readers of its demos into metadata (replay/metadata_index.hpp), for `replay
  // metadata` and `replay index`.
  std::vector<replay::metadata::DemoReader> demo_readers;
  // The game's readers of the players' controls in its demos (input/controls_demo.hpp), for
  // `controls cut` and `controls find`, which are offered when `offers` lists "demo-controls".
  std::vector<input::ControlsDemoReader> controls_readers;
  std::string notes;  // the game's paragraph in `skill`
  // The game's own topics of the player's agent skill, beside the engine's (skills.cpp): each a
  // whole markdown file with its front matter, from ge_embed_topics (cmake/EmbedTopics.cmake).
  std::vector<std::string> topics;
};

// A command's call.
struct Ctx {
  explicit Ctx(const Spec& s) : spec(s) {}
  const Spec& spec;
  std::string command;                                    // the command's name as run
  std::vector<std::string> words;                         // the positional words after it
  std::map<std::string, std::string, std::less<>> flags;  // `--name=value` (a switch: "")
  bool json = false;
  std::string self_dir;  // the folder of the running CLI: the game's programs are looked for there
  std::string out;       // what the command prints
  std::string picked;    // `--game`'s word for one of the games, or "all" (sides.hpp)
  Side side = Side::client;  // `--side`
  Places places;
  bool located = false;
  std::string locate_error;
  // `link open`: the game the link is of, as the hub names it (hub/link.hpp's `?game=`), for a CLI
  // of several games: `join_words`, `spectate_words` and `tv_words` read it. "" when the link says
  // none, and for every other command.
  std::string link_game;

  bool has(std::string_view name) const { return flags.find(name) != flags.end(); }
  std::string flag(std::string_view name, std::string_view fallback = "") const;
};

// The places worked out once (the game's `locate`, then `--settings`, `--logs` and `--state`
// over it); false with the answer already refused. `try_places` refuses nothing: false leaves
// the reason in `ctx.locate_error`.
bool need_places(Ctx& ctx);
bool try_places(Ctx& ctx);

// The answer: `result` is JSON (an object), `text` the lines printed without --json.
int answer(Ctx& ctx, const std::string& result, const std::string& text, const std::string& summary,
           const std::string& next = "");
// A refusal: `exit` 1 or 2, `error` what failed, `next` the action.
int refuse(Ctx& ctx, int exit, const std::string& error, const std::string& next);

// The engine's commands, every game's.
std::span<const Command> engine_commands();
// The common flags every command takes, and those named commands read.
std::span<const Flag> common_flags();
std::span<const Flag> command_flags(std::string_view command);
// A command's own flags: the engine's for its commands and the Spec's for the rest.
std::vector<Flag> flags_of(const Spec& spec, std::string_view command);

// The command line `args` (without the program's name) run, printing into `out`; the exit code.
int run(const Spec& spec, const std::vector<std::string>& args, std::string& out,
        const std::string& self_dir);
// The process: `run` on argv, printed to stdout.
int main(int argc, char** argv, const Spec& spec);

std::string help_text(const Spec& spec, std::string_view command = {});
std::string catalog_json(const Spec& spec);
// A SKILL.md for an agent driving the game through its CLI.
std::string skill_text(const Spec& spec);
// What is wrong with the topics of the skill `install-skills` writes (one missing from the index or
// never named, no front matter, words only the source tree has); empty when it may ship. A game
// with topics of its own holds its Spec to this in a test.
std::vector<std::string> skill_faults(const Spec& spec);

// The platform's per-user folder for `org`/`app`, ending in a separator, as the window's
// platform layer names it: `~/Library/Application Support/<org>/<app>/` on macOS,
// `$XDG_DATA_HOME/<org>/<app>/` (else `~/.local/share/...`) on Linux, `%APPDATA%\<org>\<app>\` on
// Windows; "" when the home folder is unknown.
std::string prefs_dir(std::string_view org, std::string_view app);

}  // namespace ge::gamecli
