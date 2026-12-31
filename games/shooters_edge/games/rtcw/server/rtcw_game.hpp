// THE GAME'S STATE ON THE SERVER: what one level holds while it runs, in both releases.
//
// - **Clocks** (ms): the level's time this frame, the last frame's, and when the level began.
// - **Entities** by number (`ents`, RtcwEnt: what clients are told and what the server reads),
//   and the players' states (`clients`, one slot each; in single player the cast are clients too).
// - **Single player's half of each entity** (`sp`, RtcwSpEntity: its spawn keys, scripts, its
//   part in the campaign), by the same number; empty in multiplayer.
// - The **entity space** the server links them into (`space`), set once the server has one.
//
// A frame: the level's time advances, the campaign's step runs over the game (scripts, the
// cast's sight, the mission), then the entities think.
//
// ge:summary Return to Castle Wolfenstein's game state on the server: clocks, entities, players
// ge:keywords rtcw rtcw-game rtcwgame level-time entities clients sp-entity game-type skill
// ge:keywords rtcw_game_begin frame-order
// ge:skill shooter
// ge:test tests/rtcw_game_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_body_anims.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_body_joints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_mounted_gun.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_sight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

// Player slots a level keeps (both releases).
inline constexpr int kRtcwGameClients = 64;

struct RtcwGame {
  int32_t game_type = 0;  // RtcwGameType's numbers (single player: gc::kRtcwGameSingle)
  int32_t skill = 0;
  int32_t level_time = 0, previous_time = 0, start_time = 0;  // ms
  std::vector<RtcwEnt> ents;                                  // by entity number
  std::vector<gc::RtcwPlayerState> clients;                   // by slot
  std::vector<RtcwSpEntity> sp;                               // what the map said of each
  std::vector<RtcwGunPost> guns;                              // the mounted guns
  RtcwSpace* space = nullptr;                                 // null until the server links one
  RtcwSight sight;                                            // what is seen from where
  // What the clients' bodies play; the server hands in where its files are read from.
  RtcwBodyAnims anims;
  RtcwBodyJoints joints;  // where the characters' heads and limbs are

  bool single() const { return game_type == gc::kRtcwGameSingle; }
};

// `g` made ready for a new level of `game_type` at `skill`: every entity and slot empty, the
// clocks at zero.
inline void rtcw_game_begin(RtcwGame& g, int32_t game_type, int32_t skill) {
  g = RtcwGame{};
  g.game_type = game_type;
  g.skill = skill;
  g.anims.release = g.single() ? gc::RtcwRelease::kSingle : gc::RtcwRelease::kMulti;
  g.ents.assign(gc::kRtcwMaxEntities, RtcwEnt{});
  g.clients.assign(kRtcwGameClients, gc::RtcwPlayerState{});
  g.sp.assign(gc::kRtcwMaxEntities, RtcwSpEntity{});
}

}  // namespace shooters_edge::server
