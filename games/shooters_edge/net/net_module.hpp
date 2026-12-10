// THE GAME MODULES ON THE NETWORK: what each classic game built into Shooter's Edge answers for
// the shared network code (the dedicated server, the TV node, the status queries), as
// server/game_module.hpp is for the rules. `SE_GAMES` (cmake) picks the modules; the table holds a
// row for each one with a network side (`net_modules.cpp`, written at configure time). Quake and
// QuakeWorld's row is q1/net/q1_module.cpp.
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
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/client_stage.hpp"

namespace ge::brush {
struct Map;
}
namespace ge::console {
class Console;
struct Ruleset;
}  // namespace ge::console

namespace shooters_edge::menu {
class ServersPage;
}  // namespace shooters_edge::menu

namespace shooters_edge::client {
struct GameBindings;
struct MatchFacts;
}  // namespace shooters_edge::client
namespace ge::hud {
struct NetHistory;
}  // namespace ge::hud

namespace shooters_edge::net {

struct Remote;
struct ClientConfig;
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
  std::string name, password, server_password;
  double delay_s = 15;
  std::vector<ge::net::Address> masters;  // listed there (port 0: the game's own master port)
  std::string demo;  // a recording's name, played instead of a server ("" none)
  std::vector<uint8_t> demo_bytes;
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
  int tv_port;  // its TV face's port when none is given
  // Its TV node opened into `out` with the line it says on starting (`said`); false with what
  // failed (`error`) and what to do (`next`).
  bool (*tv_open)(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
                  std::string& next);

  // JOINING ITS SERVERS FROM THE WINDOW.
  uint16_t port;               // its servers' port when an address names none
  const char* rcon_unjoined;   // what `rcon` says neither joined nor given an rcon_address
  const char* connect_second;  // what `connect` says of a second argument
  const char* record_ext;      // its recordings' extension ("dm2")
  const char* base_folder;     // its base game's folder ("baseq2"), a match report's game folder
  // A recording's last bytes (Quake II's: a block of length -1), and the line `stop` says.
  std::vector<uint8_t> (*record_tail)();
  std::string (*record_stopped)(const std::string& path, int64_t bytes);
  bool login_by_message;  // its server says the account key in a message, once in the game
  bool stuffed_local;     // the lines its server stuffs run as the player's own
  bool proxy_chain;       // `cl_proxyaddr`'s chain of forwarders taken
  std::span<const ge::console::Ruleset> (*rulesets)();  // its competition rulesets' book
  // Its state on a remote, made when first asked and kept across joins (`remote_state`).
  void* (*remote_new)();
  void (*remote_free)(void* state);
  // The join started on `r.transport` to `r.server`; the client stepped, stopped (its goodbye
  // sent), and its end's shared part (null while not joined).
  void (*remote_start)(Remote& r, const ClientConfig& cfg);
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
  void (*remote_teleporters)(Remote& r, const ge::brush::Map* level);
  void (*remote_world)(Remote& r, const ge::brush::Map* brushes);
  // JOIN A GAME in its words: the server list's query, routes, LAN ports and master's port.
  void (*browse)(menu::ServersPage& page) = nullptr;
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

  // WHERE A GAME'S JOIN DIFFERS FROM THE REST (Quake's, q1/net/q1_module.cpp): each null or at its
  // usual value for a game that has no such difference.
  bool client_port = true;    // `net_clientport` picks the client's port (false: any free one)
  bool skins_by_look = true;  // `skins` lists the players' looks (false: their skins, every slot)
  bool counts_unanswered = true;  // `remote_unanswered` counts its moves (Quake II's lag graph)
  bool rules_words = true;        // the game's own words (`use`, `inven`) go to its server
  // The packets as they came for the net graph (null hook: the end's `net`; the hook may answer
  // null: none), and whether the net icon shows (null: never).
  const ge::hud::NetHistory* (*remote_net)(const Remote& r) = nullptr;
  bool (*remote_trouble)(const Remote& r) = nullptr;
  // Every window frame, joined or not, with the console: what the game's join runs there.
  void (*remote_console)(Remote& r, ge::console::Console& con) = nullptr;
  // The account key its server names in its info ("" none), when it says it that way.
  std::string (*account_tag)(const Remote& r) = nullptr;
  // THE MATCH RECORDED: its phase as the server says it (false: not said this way), the facts a
  // match's file is named by, and the line `stop` says, with the player's input kept beside a
  // plain file (null: `record_stopped`).
  bool (*match_phase)(const Remote& r, std::string& status) = nullptr;
  void (*match_facts)(const Remote& r, client::MatchFacts& f) = nullptr;
  std::string (*record_closed)(Remote& r, const std::string& path, int64_t bytes,
                               bool plain) = nullptr;
};

// The module's state on `r` (NetModule::remote_new), made on the first ask.
void* remote_state(Remote& r, const NetModule& m);
// The joined module's end's shared part, or null while not joined to a module's server.
JoinedEnd* joined_end(Remote& r);
const JoinedEnd* joined_end(const Remote& r);
// The window's game's module (`Remote::game`), or null for Quake's.
const NetModule* window_module(const Remote& r);

// Every module with a network side this build holds, in SE_GAMES's order.
std::span<const NetModule* const> net_modules();
// The module of id `id`, or null when this build has none.
const NetModule* net_module(std::string_view id);

}  // namespace shooters_edge::net
