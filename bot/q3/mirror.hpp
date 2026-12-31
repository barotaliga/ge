// THE CLIENT'S WORLD ON QUAKE III ARENA: a fighter's world rebuilt from the snapshots a bot's
// Quake III Arena client end was sent (games/q3/net/q3_net_client.hpp), so a bot plays a server of
// Quake III Arena it cannot read, as it plays QuakeWorld's and Quake II's (bot/q1/mirror.hpp,
// bot/q2/mirror.hpp). The rows are the ones the game's own server fills for the shared bots it
// seats, so the fighter reads one world whichever side made it.
//
// WHAT IS FILLED, each update (one a client tick, before its move is asked for):
// - THE LISTS, once a level: no model, the map's inline models (`*1`..), each item's world model,
//   a player's, a rocket's and a grenade's; an item entity names its row of the game's item table,
//   so its model is that row's.
// - THE MAP traced as the game traces a shot (sh::Server's `world_trace`): the level's brushes and
//   curved patches by the game's trace rules, and every door and lift of the newest snapshot where
//   its path has it (games/q3/net/q3_predict_solids.hpp), never a player.
// - THE PLAYERS of the newest snapshot by slot (entity n is pool row n + 1): place, view, the
//   game's box; another player's health is not sent: 100, or 0 when his entity says dead.
// - THE CLIENT'S OWN PLAYER run ahead of the newest snapshot by the moves sent since (the game's
//   own move over the level and its solids, games/q3/net/q3_predict.hpp), with its velocity and
//   footing. `predict false` takes the snapshot's player as it is.
// - ITS NUMBERS off its player state, as the game's server fills them: health, armour, the weapon
//   in hand, the weapons carried, every ammunition, its score.
// - THE ENTITIES of the newest snapshot: items, shots (rockets and grenades by their models, the
//   plasma and the big gun's balls by their kind), doors and lifts; with `baselines` the level's
//   baselines stand for what the snapshot left out (the nav's world).
// - THE CLOCK: the snapshot's server time run on by the client's own clock since it came.
// - THE FRAGS: the client's own score off its state, everyone's from the scoreboard the client
//   asks for now and then (`Q3ClientMirror::scores`).
//
// - THE FLAGS in capture the flag (`SquadMirror::ctf`, bot/q3/ctf_q3.hpp).
//
// Not yet: sounds (the game sends events, not sounds), and another player's weapon.
//
// ge:summary A fighter's world rebuilt from what its Quake III Arena client was sent
// ge:keywords q3-mirror client-mirror client-world fighter-world q3 quake-iii-arena snapshot
// ge:keywords q3_predict q3_solids_from item-models brush-trace only-what-is-sent
// ge:skill bots net shooter
// ge:test tests/bot_q3_squad_test.cpp
#pragma once

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "bot/squad/squad_client.hpp"
#include "bsp/trace.hpp"
#include "shooter/world.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_predict.hpp"
#include "shooters_edge/games/q3/net/q3_predict_solids.hpp"

namespace shooters_edge::net {

// The squad's mirror (bot/squad/squad_client.hpp) of client end `c`, which must outlive it, as
// must the map it is started on.
struct Q3ClientMirror : SquadMirror {
  const Q3ClientEnd* c = nullptr;
  bool predict = true;
  // The server time now, by the client's own clock (the squad's client keeps it).
  const int32_t* server_time = nullptr;
  // Every slot's score as the scoreboard last said (0 before it says).
  const std::array<int32_t, 64>* scores = nullptr;

  int64_t updates = 0, predicted = 0;

  // Kept for the update.
  const ge::bsp::Map* map = nullptr;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  sh::Solid world_solid;  // the level's brushes, for the contents at a point
  Q3SolidWorld solids;
  ge::classic::Q3World world;
  Q3Predict ahead;
  std::vector<int> item_models;          // an item's row -> its model's index
  std::array<sh::Vec3f, 2> ctf_bases{};  // the flags' bases, red's and blue's (bot/q3/ctf_q3.hpp)
  bool have_ctf_bases = false;
  int player_model = 0, rocket_model = 0, grenade_model = 0;
  int32_t solids_of = -1;  // the snapshot `solids` was filled from
  double last_now = -1;
  int32_t blow_event = -1;  // the last blow his client was told of (-1: none yet)

  bool start(const SquadMap& map, std::string& error) override;
  void update() override;
};

}  // namespace shooters_edge::net
