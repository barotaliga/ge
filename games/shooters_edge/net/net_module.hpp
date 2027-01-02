// THE GAME MODULES ON THE NETWORK: what each classic game built into Shooter's Edge answers for
// the shared network code (the dedicated server, the TV node, the status queries), as
// server/game_module.hpp is for the rules. `SE_GAMES` (cmake) picks the modules; the table holds a
// row for each one with a network side (`net_modules.cpp`, written at configure time). Quake and
// QuakeWorld's row is games/q1/net/q1_module.cpp.
//
// - **Its dedicated server**: the server game a module's own protocol serves (`server_game`), so
//   `sesv +set fs_basegame <id>` runs it, and the reference manual's pass for it.
// - **Its TV node**: `setv +set fs_basegame <id>` relays the module's own protocol's server, or
//   plays one of its recordings round and round (`tv_open`), behind four calls.
// - **Joining its servers from the window** (`remote_*`): the window's remote (remote.hpp)
//   joins a server of the module's own protocol when the window plays that game, and asks the row
//   for what differs: its start, its step, its stop, a command, the line under the loading screen,
//   the voice, the user info, a weapon key's command, its console commands and settings, its
//   `netstatus` lines and the level's world for its prediction. What the remote reads of the
//   joined client it reads off the end's shared part (`JoinedEnd`, joined_end.hpp). The module's
//   own state on a remote lives across joins (`remote_state`).
// - **Not built**: `net_module` answers null, and the program says the game is not in this build.
//
// ge:summary The game modules' network side: each built classic game's own dedicated server
// ge:keywords game-module net-module module-table se_games modular-build net_module
// ge:keywords server-game fs_basegame dedicated-server manual-pass
// ge:keywords remote_multiplayer
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/manual.hpp"
#include "net/address.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/client_stage.hpp"
#include "shooters_edge/net/join_quirks.hpp"
#include "shooters_edge/net/module_forward.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/net/server_asks.hpp"

namespace ge::bsp {
struct Map;
}
namespace ge::console {
class Console;
struct Ruleset;
}  // namespace ge::console

namespace shooters_edge::client {
struct GameBindings;
struct JoinShown;
}  // namespace shooters_edge::client

namespace shooters_edge::server {
struct PlayerPlace;  // server/game_module.hpp
}

namespace shooters_edge::net {

struct Remote;
struct JoinConfig;
struct JoinedEnd;
enum class RemoteStep : uint8_t;

// What a TV node is opened with: the face's socket, the server it watches (or a recording it
// plays), the names and passwords, and how far behind it plays.
struct TvOpen {
  ge::net::Address bind;  // the face's address; port 0: the module's own `tv_port`
  bool has_server = false;
  ge::net::Address server;
  // A server of the game itself, watched as a spectator on its own protocol (`--watch`): for a
  // module whose TV can take one.
  bool has_watch = false;
  ge::net::Address watch;
  // An install of the game on this machine (the folder holding its base folder), whose packs the
  // spectator proves to a server that checks files; "" none.
  std::string content;
  // Where the watched server's map is looked for, in turn (`--maps`), and the web folders asked for
  // one they lack (`--map-sources`).
  std::vector<std::string> map_folders;
  std::string map_sources;
  // One stream of a relay at `server` (`--stream`; "" a server's own match), and the game server
  // whose match it is (`--match-of`; "" not said), for a module whose TV can take one.
  std::string stream, match_of;
  std::string name, password, server_password;
  double delay_s = -1;  // the node's own delay; below 0: by its source (net/tv_delay.hpp)
  std::vector<ge::net::Address> masters;  // listed there (port 0: the game's own master port)
  std::string demo;  // a recording's name, played instead of a server ("" none)
  std::vector<uint8_t> demo_bytes;
  int web_port = 0;       // browsers' TCP port (0: none), for a TV that serves pages
  bool autotrack = true;  // a multiview recording's followed view rides the hottest player
  // A second face for the game's single-player clients, the recording played as a netgame
  // (port 0: none), for a game whose TV has one.
  ge::net::Address netgame_bind{};
  // The match also broadcast on the engine's TV wire for our own game windows (`se -tv`), on this
  // address (port 0: none), for a game whose TV's face speaks only the game's own protocol.
  ge::net::Address wire_bind{};
};

// A module's open TV node, behind its calls: a step (new log lines appended to `log`), its status
// line, and its close (which frees it).
struct ModuleTv {
  void* node = nullptr;
  void (*update)(void* node, int64_t now_us, std::vector<std::string>& log) = nullptr;
  std::string (*status)(const void* node) = nullptr;
  void (*close)(void* node) = nullptr;
};

struct DemoPiece {
  std::string name;  // a file name for it, its extension the game's own
  std::string map;
  int level = 0;  // its place among the file's levels, from 0
  int player = -1;
  std::string player_name;  // as the recording names the player ("" when it names no one)
  int64_t frames = 0;
  std::vector<uint8_t> bytes;
};

struct NetModule {
  const char* id;    // "q2": fs_basegame's word
  const char* name;  // "Quake II", as players read it
  // Its own protocol's server game, which the dedicated server runs.
  const ge::server::ServerGame& (*server_game)();
  // Its row for `sesv --scale`, one port for the game and servers as people come (scale_games.hpp):
  // how the port answers with none running, its TV's words. Null: not served that way.
  ge::server::ScaleEntry (*scale)() = nullptr;
  // That server's game as the dedicated server's manual names it, when it is not the module's:
  // Quake's serves QuakeWorld ("qw", "QuakeWorld"); null: `id` and `name`.
  const char* served_id = nullptr;
  const char* served_name = nullptr;
  // The settings its dedicated server keeps in the game's own table, beside its rules' and the
  // server core's, for the reference manual in `layer`. Null: it keeps none there.
  std::vector<ge::console::ManualEntry> (*server_manual)(std::string_view layer) = nullptr;
  int tv_port;  // its TV face's port when none is given
  // Its TV node opened into `out` with the line it says on starting (`said`); false with what
  // failed (`error`) and what to do (`next`).
  bool (*tv_open)(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
                  std::string& next);
  // Whether that node, told to watch a server (`TvOpen::watch`), shows it to browsers too
  // (`TvOpen::web_port`): what lets the hub's page show a server no relay carries.
  bool tv_watch_web = false;
  // Whether that node is listed at the game's own masters, in its protocol's words (`--master`
  // names those), and not at the engine's, where a hub finds it.
  bool tv_own_masters = false;

  // JOINING ITS SERVERS FROM THE WINDOW.
  uint16_t port;               // its servers' port when an address names none
  const char* rcon_unjoined;   // what `rcon` says neither joined nor given an rcon_address
  const char* connect_second;  // what `connect` says of a second argument
  const char* record_ext;      // its recordings' extension ("dm2")
  const char* base_folder;     // its base game's folder ("baseq2"), a match report's game folder
  // Its ranked games' ladder: the game its servers offer seats on ("baseq2"; `ranked`); null:
  // it has no ranked games.
  const char* ladder = nullptr;
  // A recording's last bytes (Quake II's: a block of length -1), and the line `stop` says.
  std::vector<uint8_t> (*record_tail)();
  std::string (*record_stopped)(const std::string& path, int64_t bytes);
  // What a recording of a joined server warns of as it begins ("" nothing; null: never).
  std::string (*record_warning)(const Remote& r) = nullptr;
  bool login_by_message;  // its server says the account key in a message, once in the game
  bool stuffed_local;     // the lines its server stuffs run as the player's own
  bool proxy_chain;       // `cl_proxyaddr`'s chain of forwarders taken
  std::span<const ge::console::Ruleset> (*rulesets)();  // its competition rulesets' book
  // Its state on a remote, made when first asked and kept across joins (`remote_state`).
  void* (*remote_new)();
  void (*remote_free)(void* state);
  // The join started on `r.transport` to `r.server`; the client stepped, stopped (its goodbye
  // sent), and its end's shared part (null while not joined).
  void (*remote_start)(Remote& r, const JoinConfig& cfg);
  RemoteStep (*remote_step)(Remote& r, double wall_s, std::vector<std::string>& said);
  void (*remote_stop)(Remote& r);
  JoinedEnd* (*remote_end)(Remote& r);
  void (*remote_command)(Remote& r, const std::string& line);  // a line for its server
  // The line under the loading screen ("" none), and its progress (-1 none).
  std::string (*remote_foot)(const Remote& r, double& progress);
  bool (*remote_live_mic)(const Remote& r);    // the microphone wanted now
  bool (*remote_spectator)(const Remote& r);   // joined as a spectator
  void (*remote_user_info)(Remote& r);         // the window's settings told when they moved
  std::string (*weapon_command)(int impulse);  // a weapon key's command for its server ("" none)
  // How far up or down its move lets a view look, degrees, when that is less than the window's
  // own limit; 0: no such limit.
  float pitch_limit = 0;
  // Its console commands, added with the remote's, and its join's settings read from the cvars
  // just before a join (`cvar(name, fallback)`).
  void (*remote_commands)(ge::console::Console& con, Remote& r);
  void (*remote_settings)(Remote& r,
                          const std::function<std::string(const char*, const char*)>& cvar);
  // Every frame, joined or not (Quake II's `pingservers` and `passive`): lines to say, and an
  // address to join now ("" none).
  std::string (*remote_frame)(Remote& r, double wall_s, std::vector<std::string>& said);
  // `netstatus`'s lines past the first.
  void (*remote_status)(const Remote& r, std::vector<std::string>& lines);
  // The level's world for its prediction: its teleporters (`r.tele`, filled from `level`; null:
  // none) and its brushes.
  void (*remote_teleporters)(Remote& r, const ge::bsp::Map* level);
  void (*remote_world)(Remote& r, const ge::bsp::Map* brushes);
  // What a program asks its servers (net/server_asks.hpp): the server list's query, routes, LAN
  // ports, master's port, the remote console.
  ServerAsks asks{};
  // Its maps in the order the hub's Play page shows them (`HubGame::popular_maps`): the ones played
  // most, the most played first, then the ones that came with the game. Lower case, a table in its
  // `defs/`. Both empty: the page lists its maps by name.
  std::span<const char* const> popular_maps, built_in_maps;
  // Its joined game's own settings bound in `b` to its state on `r` (its prediction's and its
  // net's settings: cvar_layers.hpp's GameBindings). Null: it has none.
  void (*remote_bindings)(Remote& r, client::GameBindings& b) = nullptr;
  // A recording converted between its own single-view form and the replay file a server of
  // ours writes: `to_ext` is the target's extension in lower case ("ged", or its own), `pov`
  // the player whose eye a replay file gives (-1: the first in it). 1 with `out` and a line of
  // what was converted (`said`); -1 with `error`; 0 when the pair is not one of its own (the
  // source is not its recording). Null: it converts none.
  int (*demo_convert)(std::span<const uint8_t> in, std::string_view to_ext, int pov,
                      std::vector<uint8_t>& out, std::string& said, std::string& error) = nullptr;
  // Every single-view recording a replay file of its game holds: one a player a level, each
  // with a file name of its own (`DemoPiece`). `pov` is the one player to write, or -1 for
  // every player. The count written; -1 with `error`; 0 when the file is not its game's. Null:
  // it exports none.
  int (*demo_export)(std::span<const uint8_t> in, int pov, std::vector<DemoPiece>& out,
                     std::string& error) = nullptr;
  // A release build's own defaults for its dedicated server, set before the server is made: the
  // community's masters a public server reports to. The shipped program calls it; a debug build,
  // a test and a lab never do, so their servers report nowhere. Null: none.
  void (*release_defaults)() = nullptr;
  // The file coming down on the join `r` into `shown`'s `file`, `got`, `size` and `held`; false
  // when none is (`Remote::coming`). Null: its own connecting screen tells it (`join_shown`), or it
  // fetches none.
  bool (*remote_fetching)(const Remote& r, client::JoinShown& shown) = nullptr;
  // Whether the join on `r` is the multiplayer program's, of a game whose two programs read
  // different packs (classic/content/load_order.hpp's `two_programs`): the window holds that
  // program's packs from then on (`remote_mount_program`). A third-generation game's join
  // (gen3_remote.hpp) asks before each of its steps, and once more when a level is told, before
  // what the window lacks of it is looked for. A server that checks packs hears the window's as the
  // level comes, so a game joining one answers from the join's start. Null: the game has one
  // program.
  bool (*remote_multiplayer)(const Remote& r) = nullptr;
  // Its listen server (net/module_listen.hpp).
  ModuleListen listen{};
  // THE WINDOW'S OWN PLAYER ON THE WINDOW'S OWN SERVER (client/listen/host_local.hpp), for a game
  // whose matches are its server's: `served` is that server's game (`server_game`'s `create`), `r`
  // the window's join to it. `served_player` reads how he stands as the server has him (false
  // when he does not play in it; dead, he does), and `serve_player_at` stands him somewhere
  // (GameModule::place_player's rule; false when he is not alive). Null: the window's own rules
  // hold its player.
  bool (*served_player)(const Remote& r, void* served, server::PlayerPlace& out) = nullptr;
  bool (*serve_player_at)(const Remote& r, void* served, const server::PlayerPlace& at) = nullptr;
  // The level's own opening passed (a briefing left, a scripted scene skipped), so that a recording
  // made after it begins as soon as he stands. Called each frame from when a recording's map is in
  // until he plays in it, never while one is made or played. Null: its levels begin at once.
  void (*serve_past_opening)(const Remote& r, void* served) = nullptr;
  // Its face on the forward (net/module_forward.hpp).
  ModuleForward forward{};

  // Where its join differs from the rest (net/join_quirks.hpp; Quake's sets them).
  JoinQuirks quirks{};
};

// The module's state on `r` (NetModule::remote_new), made on the first ask.
void* remote_state(Remote& r, const NetModule& m);
// The joined module's end's shared part, or null while not joined to a module's server.
JoinedEnd* joined_end(Remote& r);
const JoinedEnd* joined_end(const Remote& r);
// The window's game's module (`Remote::game`), or null when the window names none.
const NetModule* window_module(const Remote& r);

// Every module with a network side this build holds, in SE_GAMES's order.
std::span<const NetModule* const> net_modules();
// The game a program serves when none is asked: the first SE_GAMES names (null: none built).
const NetModule* home_net_module();
// The module of id `id`, or null when this build has none.
const NetModule* net_module(std::string_view id);

}  // namespace shooters_edge::net
