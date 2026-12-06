// EVERY PLAYER'S OWN RECORDING (`sv_demo_pov`, docs/servers.md § Every match kept): with it on,
// the game keeps, for each player, the client recording his own program would have kept, written
// live from the packets the server sends him and the commands he sends (the game's format: a
// QuakeWorld `.qwd`, a Quake II `.dm2`, a Quake III Arena `.dm_68`). The core owns the one setting
// for every game and where the files go: the recordings folder's `pov` folder (`sv_demo_dir`,
// demo_folder.hpp). The game owns the writer behind `ServerGame::demo_pov`.
//
//   each frame:  if (const std::string said = pov_sync(server, sv_demo_pov, game_dir);
//   !said.empty()) ...
//
// The setting is read every frame, so turning it on starts each player's file at once and turning
// it off ends them; a server opened again (a map, a mod switch) turns the new game's writer on.
//
// ge:summary sv_demo_pov in the server core: each player's own recording, the game's writer on cue
// ge:keywords sv_demo_pov pov-recording own-recording per-player-demo pov_sync demo_pov
// ge:keywords pov-folder client-recording training-material
// ge:skill replay net
// ge:test tests/server_pov_record_test.cpp
#pragma once

#include <filesystem>
#include <string>

#include "server/server.hpp"

namespace ge::server {

// Where the players' own recordings go: `game_dir`/`sv_demo_dir`/pov. False with what to change in
// `said` when the folder setting leaves the game's folder.
bool pov_dir(const Server& s, const std::filesystem::path& game_dir, std::filesystem::path& out,
             std::string& said);

// The game's writer brought in line with `want` (`sv_demo_pov`, read each frame): on (its folder
// made) or off when it changed, nothing otherwise. Returns a line for the console ("" when nothing
// changed); a refusal or a bad folder is said once, and tried again only when the setting changes.
std::string pov_sync(Server& s, int want, const std::filesystem::path& game_dir);

}  // namespace ge::server
