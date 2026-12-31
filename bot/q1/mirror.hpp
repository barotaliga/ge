// THE CLIENT'S WORLD: a fighter's world rebuilt from what its QuakeWorld client was sent, so a bot
// plays on a server it cannot read (an existing server somewhere else) exactly as it plays on
// ours. The fighter (shooterbots/fighter.hpp) reads a match through `shooterbots::BotView`; the
// mirror's `ClientWorld` is the shooter kit's state a view is made of, filled only from the client
// (qw_client.hpp), so whatever the fighter reads is a fact the server sent this player and nothing
// more.
//
// WHAT IS FILLED, each `mirror_update` (one a client tick, before its move is asked for):
// - THE PLAYERS sent in the newest packet (the client's own always is): their places, their views
//   (another player's off the command sent with him), their models; a player the packet left out
//   (outside the client's visibility set) is absent, as he is from the client's screen. A
//   player's health is not sent: another player reads 100, or 0 under the protocol's dead flag.
// - THE CLIENT'S OWN PLAYER predicted to now (genres/shooter/predict.hpp): from the state the
//   server sent in reply to the newest acknowledged move, every move sent since run through the
//   same player move over the map, its movers where the newest frame put them and the other
//   players, as the window's remote client predicts it. So on the ground, in the water and the
//   velocity are the move's answers, not guesses. `predict false` takes the newest state as sent.
// - ITS STATS as the server sent them (health, armour and its kind off the item bits, the
//   ammunition, the item bits, the weapon in hand), and every player's frags.
// - THE ENTITIES of the newest valid frame: their places, angles, models, frames and effects; a
//   brush entity (a door, a plat, a button) linked with its model's bounds so the senses' traces
//   meet it; an item given the box the classic items stand in (its kind read off the model's
//   name). With `baselines` set, every entity the signon's baselines named and the frame left out
//   stands at its baseline: what a client that loaded the map knows before it has seen a thing,
//   so a fighter set up on it finds every item, not only those in view.
// - THE SOUNDS this tick's packets started, each where the packet put it.
// - THE CLOCK: the network's time, the client's own (`QwClientEnd::now`). Every bot timer is
//   a difference, so the server's own clock is never needed.
// - THE LISTS: the model and sound names, the map's name, the user infos (name, team, spectator).
//
// WHAT IS NOT: the program, its fields and globals, another player's health, armour or weapons,
// any entity the server did not send. A fighter that needs one has no field to read: it reads 0.
//
// THE MODELS: the brush models are the map file's (`MapSpec::models`, submodel k at k), laid out
// by the client's model list (`*k` at its index), so a modelindex the server sent finds its hulls.
//
// ge:summary A fighter's world rebuilt from what its QuakeWorld client was sent, for any server
// ge:keywords client-mirror mirror client-world fighter-world existing-server live-server
// ge:keywords mirror_start mirror_update predicted own-player baselines sounds frags stats
// ge:keywords only-what-is-sent bot-honesty remote-bots
// ge:skill bots net shooter
// ge:test tests/shooters_edge_qw_mirror_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bot/q1/ctf_q1.hpp"
#include "bot/squad/squad_client.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"

namespace shooters_edge::net {

namespace sh = ge::shooter;

// The squad's mirror (bot/squad/squad_client.hpp) of client `c`, which must outlive it: `s`, the
// fighter's world, holds only what the client was sent; `baselines` and `at_rest` as there.
struct ClientMirror : SquadMirror {
  const QwClientEnd* c = nullptr;
  bool predict = true;  // the client's own player run forward through the moves since acked

  // Counts.
  int64_t updates = 0;
  int64_t predicted = 0;  // updates whose own player came off the prediction
  int64_t players_sent = 0, entities_sent = 0, sounds_sent = 0;  // the newest update's

  // Kept for the update.
  std::vector<sh::BrushModel> map_models;  // the map's: [0] the world, [k] submodel *k
  std::vector<int> linked;                 // entities linked into the area tree last update
  std::vector<std::string> sound_names;    // the sound list the sounds' samples point into
  // A player a mod draws as an entity of its own (its bots' bodies): the last place each slot's
  // figure was seen, and when, for its speed.
  struct FigureSeen {
    double at = -1;
    sh::Vec3f origin;
  };
  std::vector<FigureSeen> figures;
  // The slot each figure's own entity number was last seen drawing (-1 none): a sound the mod
  // starts on that entity (his pickup, his spawn, his cry, his shot) is the slot's player's, so it
  // is heard as his even while his figure is out of sight.
  std::vector<int> figure_slot;

  Q1Ctf ctf_read;  // capture the flag's bases and the mod's words read so far (ctf_q1.hpp)

  bool start(const SquadMap& map, std::string& error) override;
  void update() override;
};

// Ready to mirror a client whose signon has named the map's lists (the model list read; the
// client active). `models` are the map file's brush models. False (and `error`, with the next
// step) when the lists do not fit the map: the map file is not the server's.
bool mirror_start(ClientMirror& m, const std::vector<sh::BrushModel>& models, const QwClientEnd& c,
                  std::string& error);

// The world as the client holds it now (see the header).
void mirror_update(ClientMirror& m, const QwClientEnd& c);

// Whether the rules a server's info names leave a taken weapon lying for the next player:
// deathmatch 2, 3 (duels and 2on2) and 5, and a cooperative game.
bool q1_weapons_stay(const std::string& serverinfo);

// The box a classic item stands in, off its model's name: the brush-model boxes (health,
// ammunition) from their corner, a powerup about its middle, anything else on its floor.
void item_box(const std::string& model, sh::Vec3f& mins, sh::Vec3f& maxs);

}  // namespace shooters_edge::net
