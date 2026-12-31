// THE CLIENT'S WORLD ON QUAKE II: a fighter's world rebuilt from what a bot's Quake II client was
// sent (games/q2/net/q2_client.hpp, read into its own recording, `client::Demo`), so a bot plays a
// server of Quake II it cannot read, as it plays QuakeWorld's (bot/q1/mirror.hpp).
//
// WHAT IS FILLED, each update (one a client tick, before its move is asked for):
// - THE MAP traced as Quake II's server traces it (sh::Server's `brushes` and `world_trace`): the
//   map's brushes under Quake II's trace rules, and every brush entity of the newest frame (a door,
//   a plat) at its place, so the senses' lines and the fighter's leads stop where a player's shot
//   does. Every entity in the pool stands not solid, as on Quake II's own server for its bots.
// - THE PLAYERS of the newest frame by slot (entities 1 to the slots): place, angles, model;
//   another player's health is not sent: 100, or 0 when the frame packs him no box (dead).
// - THE CLIENT'S OWN PLAYER run ahead of the newest frame by the moves sent since (Quake II's own
//   move over the level's brushes and its movers, games/q2/net/q2_predict.hpp), with its velocity,
//   its footing and its depth in water; its view the server's (the client's view with the server's
//   turn of it). `predict false` takes the frame's place.
// - ITS NUMBERS: health, armour (its kind off the bar's armour picture), the weapon in hand off the
//   view model, and on our server (which tells it, `ask_arsenal`) the weapons carried and every
//   ammunition; on a stock server only the held weapon's own count is known.
// - THE ENTITIES of the newest frame, and with `baselines` every one the signon named that the
//   frame left out, at its baseline; an item stands in Quake II's item box (30 a side).
// - THE SOUNDS the payloads read since the last update started, where each was heard.
// - THE CLOCK: the network's time (`Q2ClientEnd::now`), the frags (every player's from our server,
//   which tells them, `ask_scores`; on a stock server only the client's own).
//
// ge:summary A fighter's world rebuilt from what its Quake II client was sent, for any server
// ge:keywords q2-mirror client-mirror client-world fighter-world q2 quake-ii brush-trace
// ge:keywords world_trace movers q2_predict arsenal-told scores-told only-what-is-sent
// ge:skill bots net shooter
// ge:test tests/bot_q2_squad_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/blow_look.hpp"
#include "bot/squad/squad_client.hpp"
#include "bsp/trace.hpp"
#include "shooter/world.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_predict.hpp"

namespace shooters_edge::net {

// How every entity but the client's own moves: the protocol sends no velocity, so it is worked out
// as an eye would from where the last two frames show it. A lift riding (he keeps to its middle,
// `way_hold_on_mover`), a player running (a shot is led by it). Out of sight for a few frames, or
// gone further than any run or fall carries (a teleporter, a slot another took), it starts from
// rest. What turns that is no one's body (a door, a lever tipping: `tipping_left`) the same.
struct Q2Moves {
  struct Seen {
    int32_t frame = -1;  // the last server frame it was sent in
    int modelindex = 0;
    sh::Vec3f origin, velocity, angles, avelocity;
  };
  std::vector<Seen> seen;  // by entity
  void clear(size_t entities) { seen.assign(entities, {}); }
  // The entities of `sv` as server frame `frame` left them, player `me` (from 0) left out: their
  // velocities filled in.
  void watch(sh::Server& sv, int32_t frame, int me);
};

// The squad's mirror (bot/squad/squad_client.hpp) of client `c` (read into `*c->cfg.into`), which
// must outlive it, as must the map it is started on.
struct Q2ClientMirror : SquadMirror {
  const Q2ClientEnd* c = nullptr;
  bool predict = true;

  int64_t updates = 0, predicted = 0;

  // Kept for the update.
  const ge::bsp::Map* map = nullptr;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  sh::Solid world_solid;
  std::vector<sh::Solid> movers;  // the brush entities of the newest frame, at their places
  std::vector<int> mover_ents;    // each one's entity number
  Q2Predict ahead;
  double last_now = -1;
  Q2Moves moves;
  std::array<sh::Vec3f, 2> ctf_bases{};  // capture the flag's bases, red's then blue's
  bool have_ctf_bases = false;
  ge::shooterbots::BlowKick blow;  // which side he is hit from, off his view's kick
  int32_t blow_frame = -1;         // the last server frame it was read off

  bool start(const SquadMap& map, std::string& error) override;
  void update() override;
};

// The row of Quake II's weapon table whose view model is `model` (-1: none).
int q2_row_of_view_model(const std::string& model);

}  // namespace shooters_edge::net
