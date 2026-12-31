// THE DEDICATED COOP SERVER: `sesv` with `sv_coop 1` runs the campaign in coop
// (games/q1/server/campaign.hpp) in place of a match, with nobody's window behind it, and serves it
// over the QuakeWorld protocol through the coop door (qw_coop.hpp) as the window's coop game is
// served. Clients who connect enter the campaign on a free coop start and are carried from map
// to map; a coop game takes eight players. Companions are standalone bots that join it as any
// client does (`sebot connect <server> --coop=escort`, docs/sebot.md); the server seats none of
// its own.
//
// THE GAME: the game folder's single-player program (the packs' own, through the game's adapter:
// client/content/game_folder.hpp's `load_programs`) on its maps; `sv_map` is the first map (the
// default, `arena`, means the profile's start map); `skill` (0..3) is the monsters' for everyone;
// `sv_friendlyfire`, `sv_friendlyfire_push` and `sv_episodes_done` as in the window's coop mode
// (client/listen/coop_mode.hpp). A folder with no single-player program is refused, naming it.
//
// LISTED AS COOP: the server info a browser's status query reads says `coop 1`, `deathmatch 0`,
// the `skill` and the `map` playing (qw_server.cpp), and the status line says
// `coop=1 skill=… joined=…`.
//
// Offline (no socket: a test, a lab) each frame is the campaign's own frame; on the network it is
// the endpoint's frame at the network's time.
//
// ge:summary The dedicated coop server: the campaign in coop served on the QuakeWorld protocol
// ge:keywords dedicated-server coop co-op sv_coop campaign qw_coop_game
// ge:keywords dedicated-coop coop-server listed-coop server-browser status
// ge:skill net shooter
// ge:test tests/shooters_edge_coop_server_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "net/transport.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"

namespace shooters_edge::net {

// A map by name for a game with no folder (a test's or a lab's built-in maps); null when none.
using CoopMapSupply = std::unique_ptr<client::LoadedMap> (*)(const std::string& name);

struct CoopGame {
  // What the campaign plays: the folder's content, or a program and maps handed in.
  client::GameContent content;
  const ge::quakec::Progs* program = nullptr;
  client::SearchPath files;
  CoopMapSupply supply = nullptr;
  std::string first_map;

  std::unique_ptr<client::LoadedMap> next;  // read for the change asked, before it is made
  std::unique_ptr<client::LoadedMap> map;   // the map playing: the spec's models point into it
  server::Campaign campaign;
  void* door = nullptr;               // the endpoint (qw_coop()), once served
  size_t entered = 0;                 // the campaign's history whose map sets are taken
  ge::server::ServerConfig settings;  // as last taken
  uint32_t seed = 1;
  std::vector<std::string> said;  // lines for the server's console, not handed on yet
  size_t told = 0, told_map = 0;  // the running rules' own lines handed on, and of which map
  std::string failed;             // why the last map change did not happen ("": it did)
  ~CoopGame();
};

// True when the settings ask for a coop campaign (`sv_coop` 1).
bool coop_asked(const ge::server::ServerConfig& c);
// What a dedicated server says when its settings ask for coop the original's way (`coop 1` or
// `deathmatch 0`) and not by `sv_coop`, so a match starts; "" when they do not.
std::string coop_hint(const ge::server::ServerConfig& c);
// The coop campaign on its first map: from the folder under `c.root` (its
// single-player program and maps), or, when `program` is given, that program on the maps
// `supply` hands out. Null with `error` (what, and the next action).
std::unique_ptr<CoopGame> coop_open(const ge::server::ServerConfig& c, std::string& error,
                                    const ge::quakec::Progs* program = nullptr,
                                    CoopMapSupply supply = nullptr);
// Served on `port`: the endpoint opened on the campaign.
bool coop_serve(CoopGame& g, ge::net::Transport& port, std::string& error);
// The server's settings moved while it runs (qw_coop.hpp's `qw_coop_settings`).
bool coop_configured(CoopGame& g, const ge::server::ServerConfig& c, std::string& error);
void coop_frame(CoopGame& g);                      // offline
void coop_net_frame(CoopGame& g, int64_t now_us);  // on the network
int coop_seated(const CoopGame& g);                // joined players
uint64_t coop_hash(const CoopGame& g);
std::string coop_status(const CoopGame& g);
// A line of the server's console: an administrator's word, else the campaign's (`changelevel`,
// `skill`, `say`). False when it is neither.
bool coop_console(CoopGame& g, const std::string& line);
// The lines said to the server's console since the last call.
void coop_console_lines(CoopGame& g, std::vector<std::string>& out);

}  // namespace shooters_edge::net
