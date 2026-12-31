// RETURN TO CASTLE WOLFENSTEIN'S TWO RELEASES: the game ships as a single player program and a
// multiplayer program over one folder of packs, and the two differ on the wire, in their packs and
// in the game types they run. These are the numbers both halves of the module (the server and the
// client, the readers and the recordings) must agree on, and none may be renumbered: each is what a
// recorded demo, a map file or a server's answer carries.
//
//  - the protocol number each release speaks, and the extension of the demos it records;
//  - the map family's version its maps are written in (the arena family's layout, one version up);
//  - which packs of the shared folder each release loads;
//  - the multiplayer game types, and the one a server falls back to when asked for another.
//
// ge:summary Return to Castle Wolfenstein's releases: protocols, demo extensions, map version,
// ge:summary packs, game types
// ge:keywords rtcw wolfenstein release single-player multiplayer protocol demo-extension
// ge:keywords map-version
// ge:keywords packs load game-types objective stopwatch checkpoint capture-and-hold
// ge:skill classic
// ge:test tests/rtcw_release_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <string_view>

namespace ge::classic {

// The two programs the game ships. Each has its own protocol, packs and game types.
enum class RtcwRelease : uint8_t {
  kSingle,  // the campaign: one player and the cast of enemies the map scripts run
  kMulti,   // Axis against Allies by class, on the multiplayer maps
};

// The protocol number a release speaks; a client and a server of different numbers refuse each
// other, so a single player demo never plays in the multiplayer program.
constexpr int32_t rtcw_protocol(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? 49 : 60;
}

// The extension of a recorded demo: "dm_" and the protocol number.
constexpr std::string_view rtcw_demo_extension(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? "dm_49" : "dm_60";
}

// The version in every map's header ("IBSP" then 47): the arena family's lumps, one version up.
constexpr int32_t kRtcwMapVersion = 47;

// The folder both releases read their packs from, under the install.
constexpr std::string_view kRtcwBaseFolder = "main";

// Whether a release loads a pack of the shared folder, by its file name (lower case, with its
// extension). Both load the base pack and anything that is no release's own; the single player
// program never loads a multiplayer pack ("mp_..."), and the multiplayer program never loads a
// single player one ("sp_...").
constexpr bool rtcw_release_loads(RtcwRelease release, std::string_view pack) {
  const bool multi_pack = pack.starts_with("mp_");
  const bool single_pack = pack.starts_with("sp_");
  return release == RtcwRelease::kSingle ? !multi_pack : !single_pack;
}

// The game types (g_gametype). The single player release runs only its own; the multiplayer
// release runs the four team games and refuses the rest.
enum RtcwGameType : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwGameSingle = 2,         // the campaign
  kRtcwGameObjective =
      5,  // the map's script names the winner; time running out wins it for the defence
  kRtcwGameStopwatch =
      6,  // two rounds, sides swapped; the first round's time is the second's limit
  kRtcwGameCheckpoint = 7,   // the team holding every checkpoint flag wins the round
  kRtcwGameCaptureHold = 8,  // checkpoint flags held over time score for their team
};

// The game type a multiplayer server plays when asked for `asked`: the four team games as they are,
// anything else as the objective game (the server says so in its console).
constexpr int32_t rtcw_multi_game_type(int32_t asked) {
  return asked >= kRtcwGameObjective && asked <= kRtcwGameCaptureHold ? asked : kRtcwGameObjective;
}

}  // namespace ge::classic
