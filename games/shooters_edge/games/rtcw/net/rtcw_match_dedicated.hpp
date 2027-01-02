// A MULTIPLAYER MATCH AS A GAME THE SERVER CORE RUNS (engine/server): the served match
// (rtcw_serve.hpp) opened on a map by name out of the game's packs, for `sesv` and for the window
// that starts a match of its own (client/listen/host_local.hpp). Clients of the original release
// join it.
//
// - **Maps**: `map <map>` and `devmap <map>` (the cheats on) take everyone, bots too, to another.
//   Settings and their values may follow the map's name: they count from that map on. A kind of
//   match the map is not laid out for (its world's flags leave it out, or checkpoints with no
//   script for them) becomes the objectives, or the checkpoints where the map has nothing else.
// - **What comes next**: a match over goes on to what `nextmap` holds, else to the next map of
//   `sv_maprotation`, else starts again where it is. A stopwatch's two halves are one match.
// - **Settings**: the rules' own (rtcw_match_settings.hpp) and the bots' (gen3/bot_server.hpp, and
//   `g_spSkill`), by their names. A vote moves the same ones.
// - **Who is in**: `status`, `kick <name>`, `kick all`, `kick allbots`, `clientkick <number>`;
//   `addbot` (rtcw_match_roster.hpp); `say <words>`.
// - **The match itself**: `map_restart [seconds]`, `start_match`, `reset_match`, `swap_teams`.
// - **Files**: `path`, `dir`, `fdir`, `whereis` over the server's own search path; `vminfo`.
//
// ge:summary Return to Castle Wolfenstein's multiplayer match behind the server core: maps, what
// ge:summary comes next, settings, kicks and bots on its console
// ge:keywords rtcw match dedicated server-game sesv map-change nextmap sv_maprotation kick status
// ge:keywords clientkick addbot listen host-a-match rtcw_match_game
// ge:skill net shooter
// ge:test tests/rtcw_match_dedicated_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "console/manual.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace shooters_edge::net {

const ge::server::ServerGame& rtcw_match_game();
// The served match behind a game `rtcw_match_game().create` made (a test's and a lab's look).
RtcwMpServe& rtcw_match_serve(void* game);
// The matches as `sesv --scale` serves them (rtcw_scale.cpp).
ge::server::ScaleEntry rtcw_scale();
// The settings a match's server has, made with no match, as the manual's entries in `layer`.
std::vector<ge::console::ManualEntry> rtcw_match_manual(std::string_view layer);

}  // namespace shooters_edge::net
