// QUAKE III ARENA'S DEDICATED SERVER: the served match (q3_serve.hpp) as a game the server core
// runs (engine/server), so `sesv +set fs_basegame q3` is a server of the game's own protocol
// that an existing client of the game joins, with the core's console, configs, logs and listing
// round it.
//
// - **A map by name**: `sv_map` (q3dm1 unset) is read out of the packs under the base folder at
//   `--root`, and served. The console's `map <name>` (and `devmap`) reads another and serves it
//   to whoever is in; a name no pack holds is said and the match goes on. `spmap` and
//   `spdevmap` serve it as the single-player game (no warm-up, cheats off); the
//   other words then go back to free for all.
// - **The rules' settings** are the game's own names (`fraglimit`, `g_gametype`, `g_speed`: the
//   rules runner's, q3_server.hpp), set by `set` in a config or on the command line before the
//   first map and by name on the console after; a latched one (`g_gametype`) waits for the next
//   map. `sv_fps` is the rules' frames a second, `sv_protocol` who may join (q3_host.hpp).
// - **What the rules ask of their server**: `map_restart` starts the match again in place;
//   `vstr nextmap` (a match's end) serves the next map of `sv_maprotation`, else the map
//   `nextmap` names, else the same map again; `map <name>` (a vote) that map; `clientkick <n>`
//   drops the client; a setting by name sets it.
// - **The clock**: the core calls a pass every 5 ms; the rules' frames run on the time that
//   passed, a client's moves as they come.
//
// ge:summary Quake III Arena's dedicated server: the served match behind the server core, maps
// ge:summary by name out of the packs, the rules' settings and asks on the console
// ge:keywords q3 dedicated server-game sesv fs_basegame sv_map map-change nextmap maprotation
// ge:keywords clientkick map_restart q3_dedicated_game settings cvars sv_fps sv_protocol
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "console/manual.hpp"
#include "server/server.hpp"

namespace shooters_edge::server {
struct PlayerPlace;  // server/game_module.hpp
}

namespace shooters_edge::net {

struct Q3Serve;

constexpr uint16_t kPortQ3 = 27960;

const ge::server::ServerGame& q3_dedicated_game();
// Its row for `sesv --scale` (net/scale_games.hpp).
ge::server::ScaleEntry q3_scale();
// The settings the server keeps beside its rules' (`sv_pure`, `sv_maxrate`, `sv_master1`...), made
// with no game, as entries for the reference manual in `layer` (NetModule::server_manual).
std::vector<ge::console::ManualEntry> q3_server_manual(std::string_view layer);
// The community's masters (`kQ3CommunityMasters`) made sv_master1..3's defaults (on), or none
// (off, the start): the shipped program's release build turns it on before the server is made.
void q3_ship_masters(bool on);
extern const char* const kQ3CommunityMasters[3];
// The served match behind a game `q3_dedicated_game().create` made (a test's and a lab's look).
Q3Serve& q3_dedicated_serve(void* game);
// Where the player in `slot` of that game stands, and the same player stood somewhere: false when
// nobody alive plays there (NetModule::served_player and serve_player_at). `sent_to` is the time of
// the last command he sent: the ones up to it that are still to come run nowhere.
bool q3_served_player(void* game, int slot, server::PlayerPlace& out);
bool q3_serve_player_at(void* game, int slot, const server::PlayerPlace& at, int32_t sent_to = 0);

}  // namespace shooters_edge::net
