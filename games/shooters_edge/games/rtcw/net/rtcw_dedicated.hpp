// THE CAMPAIGN'S SERVER GAME: single player served (rtcw_serve.hpp) as a game the server core runs
// (engine/server). The window plays the campaign on it, inside its own process
// (client/listen/host_local.hpp): it starts one on a level or a save and joins it as any client
// does, so a level played, one joined and a recording of either are drawn by the same code.
//
// - **A level**: `sv_map` (escape1 unset) is read out of the packs under `--root`'s main folder.
//   `spmap <map>` starts another afresh, the player with nothing; `spdevmap` the same with the
//   cheats on. `g_gameskill` (0 easiest to 3) counts from the next level on.
// - **From level to level**: when a level is left the next is read and served, with what the player
//   carries. When the game is over its client is told `endgame`, once.
// - **Saves** are files, `saves/<name>.save` under the main folder: `savegame <name>` writes one,
//   `loadgame <name>` plays on from one, and `sv_save` names the one the server starts from. The
//   level writes `current` and `autosave/<map>` of itself as it begins; a death and a failed
//   mission go back to the last by themselves.
//   In a folder that carries everything with it they are written in its `se/`, and one of that name
//   the player put in the main folder himself is read when `se/` has none.
// - One player, from this machine: the kit's single-player rule turns anyone else away.
//
// ge:summary Return to Castle Wolfenstein's campaign as the server core's game: levels by name,
// ge:summary the way from one to the next, saves kept as files, the difficulty
// ge:keywords rtcw campaign server-game sesv spmap spdevmap savegame loadgame saves-folder
// ge:keywords g_gameskill sv_save endgame next-level rtcw_campaign_game
// ge:skill net shooter save
// ge:test tests/rtcw_dedicated_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "server/server.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace shooters_edge::net {

inline constexpr uint16_t kPortRtcw = 27960;

// What a recording or a broadcast of ours calls the game in its opening, and whether one that says
// `game` is ours.
inline constexpr std::string_view kRtcwRecorded = "rtcw";
constexpr bool rtcw_names_recording(std::string_view game) { return game == kRtcwRecorded; }

const ge::server::ServerGame& rtcw_campaign_game();
// The served level behind a game `rtcw_campaign_game().create` made (a test's and a lab's look).
RtcwSpServe& rtcw_campaign_serve(void* game);
// This program serves a campaign now: a join on this machine is to that one.
bool rtcw_campaign_served_here();

// Where the save `slot` stands under the install `root` (content::kept_path says where it is
// written), or "" for a name that is no slot's:
// letters, digits, `_`, `-` and spaces, in one folder at most.
std::string rtcw_save_path(const std::string& root, std::string_view slot);

}  // namespace shooters_edge::net
