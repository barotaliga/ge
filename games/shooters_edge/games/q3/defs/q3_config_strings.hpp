// QUAKE III ARENA'S CONFIG STRINGS: the numbered texts every client keeps (the server's and the
// system's info, the scores, the votes, the model, sound, player and location lists), by number.
// The rules fill them (games/q3/server/q3_game.hpp, `Q3Game::config`); a client of a Quake III
// Arena server (the standalone bots, bot/q3) reads them by the same numbers without the server.
//
// ge:summary Quake III Arena's config string numbers: info, scores, votes, the lists
// ge:keywords q3 config-strings configstring cs-players cs-server-info cs-system-info cs-models
// ge:keywords cs-sounds cs-locations
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

// The numbered texts every client keeps (`Q3Game::config`).
inline constexpr int kQ3CsServerInfo = 0, kQ3CsSystemInfo = 1, kQ3CsMusic = 2, kQ3CsMessage = 3,
                     kQ3CsMotd = 4, kQ3CsWarmup = 5, kQ3CsScores1 = 6, kQ3CsScores2 = 7,
                     kQ3CsVoteTime = 8, kQ3CsVoteString = 9, kQ3CsVoteYes = 10, kQ3CsVoteNo = 11,
                     kQ3CsTeamVoteTime = 12, kQ3CsTeamVoteString = 14, kQ3CsTeamVoteYes = 16,
                     kQ3CsTeamVoteNo = 18, kQ3CsGameVersion = 20, kQ3CsLevelStartTime = 21,
                     kQ3CsIntermission = 22, kQ3CsFlagStatus = 23, kQ3CsShaderState = 24,
                     kQ3CsBotInfo = 25, kQ3CsItems = 27, kQ3CsModels = 32;
inline constexpr int kQ3MaxModels = 256, kQ3MaxSounds = 256, kQ3MaxLocations = 64;
inline constexpr int kQ3CsSounds = kQ3CsModels + kQ3MaxModels;
inline constexpr int kQ3CsPlayers = kQ3CsSounds + kQ3MaxSounds;
inline constexpr int kQ3CsLocations = kQ3CsPlayers + gc::kQ3MaxClients;
inline constexpr int kQ3CsCount = 1024;

}  // namespace shooters_edge::server
