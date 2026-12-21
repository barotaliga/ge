// QUAKE III ARENA'S PREDICTION: our own player run ahead of the server. A snapshot shows the
// player as the server left it after the last move it ran, which is a round trip old by the
// time it is drawn. The client end (q3_net_client.hpp) still holds every move it sent, so the
// player is run on from the newest snapshot through the moves the server has not answered, on
// the very move the server runs (games/shooters_edge/q3/defs/q3_move.hpp) over the same world. With
// both sides on the same floats the answer, when it comes, is the one already drawn.
//
// WHEN THE ANSWER DIFFERS (a MISS: something the client could not know moved the player, a hit,
// another player in the way) the new prediction is taken at once and the jump is drawn away
// over a few frames (`Smoothing`, shooter/predict.hpp): the view glides to where it now belongs.
//
// WHAT IS IN THE WAY: the level alone, or with `solids` set the level and every entity the
// snapshot marks solid (q3_predict_solids.hpp). A lift stood on carries the guess; its answer
// is taken as it comes with nothing glided, since the server moves a lift once a frame of its
// own and the player's moves between them.
//
// PICKUPS RUN AHEAD (`items`, the game's own switch): an item the run ahead touches and may take
// is taken at once: its pickup event raised on the player as the server raises it (so it is
// heard once and never again when the answer comes), the item left out of the drawn frame
// (`taken`) until the snapshots say, and a weapon put in hand with a round so it can be switched
// to. Each item once a frame; one's own team's flag is never run ahead.
//
// WHAT IS NOT PREDICTED: a player the snapshot says is following another, at an intermission or
// with no usable snapshot is drawn as the server sent it (`predicted` false). More unanswered
// moves than the end holds means the oldest are gone: the snapshot is drawn as it is.
//
// EVENTS. The move raises events on the player (a jump, a footstep, a landing). A move is run
// again every frame until it is answered, so each event is handed out the first time its
// sequence number is reached and never again; a miss that takes events back does not replay
// the ones already heard.
//
// ge:summary Quake III Arena's own player predicted from the newest snapshot through unanswered
// ge:summary moves, misses smoothed, the move's events handed out once
// ge:keywords q3 prediction predict replay unanswered-moves miss smoothing correction events
// ge:keywords q3_predict_step cl_nopredict follow intermission command-time
// ge:keywords cg_predictitems item-pickup pickup-run-ahead taken
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooter/predict.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/q3/net/q3_net_client.hpp"
#include "shooters_edge/q3/net/q3_predict_solids.hpp"

namespace shooters_edge::net {

struct Q3PredictedEvent {
  int32_t event = 0, parm = 0;
};

struct Q3Predict {
  ge::classic::Q3World world;  // what the move traces against: the level, as the server has it
  // Set: `world` is its, and it is filled off each new snapshot with the doors, lifts and other
  // players in the way (q3_predict_solids.hpp); a lift stood on carries the guess with it.
  Q3SolidWorld* solids = nullptr;
  bool off = false;           // draw the server's state (the game's own "no prediction" switch)
  bool items = true;          // pickups run ahead too (the game's own switch)
  int32_t game_type = 0;      // the server's game type, for whose flag may be taken
  int32_t fixed_msec = 0;     // the server's fixed step when it has one (its system info)
  bool no_footsteps = false;  // the server's setting
  // The clocks of another game's weapons in the slots (the server's `sv_wear`, its system info;
  // q3/server/q3_worn_arms.hpp), null: the game's own.
  const ge::classic::Q3WornClock* worn = nullptr;
  // Another game's armour, health and ammunition in the items' places, so a pickup runs ahead by
  // its rule (q3/defs/q3_worn_items.hpp); null: the game's own.
  const ge::classic::Q3WornItems* worn_items = nullptr;
  // Another game's physics under the body (the server's `sv_physics`, its system info): its
  // ground, air and water and its collision set (null: the game's own).
  ge::classic::Q3Feel feel{};
  const ge::shooter::CollisionSet* collision = nullptr;
  // Another game's boxes for the body (the server's `sv_body`, its system info), so the guess
  // stands, crouches and fits where the server's move does; null: the game's own.
  const ge::shooter::BodyBoxes* body = nullptr;
  // A miss is glided away over `error_decay_ms` of drawing (the game's own setting; 0: none, the
  // answer drawn at once): the error drawn shrinks in a straight line from all of it at the miss
  // to none, and a miss inside the glide adds to what is left of the last. `smooth.correction`
  // holds the part drawn this frame; `clock_ms` is the drawing's own clock.
  ge::shooter::Smoothing smooth;
  int32_t error_decay_ms = 100;
  ge::shooter::Vec3f error;
  double error_ms = 0, clock_ms = 0;

  ge::classic::Q3PlayerState state =
      {};                     // the newest prediction (the snapshot's when not predicted)
  bool predicted = false;     // the last step ran moves on from the snapshot
  int replayed = 0;           // how many
  int32_t base_message = -1;  // the snapshot the last step started from
  std::vector<Q3PredictedEvent> events;  // raised by the last step, each handed out once
  std::vector<int32_t> taken;            // the item entities the last step's run ahead picked up
  int32_t events_heard = 0;              // the event sequence handed out so far

  // Where each move's prediction ended, by the move's time, to hold the server's answer against.
  struct Guess {
    int32_t server_time = 0;
    ge::shooter::Vec3f origin;
  };
  std::array<Guess, kQ3MovesHeld> guesses = {};
  int64_t answers = 0;   // snapshots whose player could be held against a guess
  int64_t misses = 0;    // of those, how many differed
  float miss_units = 0;  // the last miss's size
  float worst_miss = 0;
  // The server put the player somewhere at once (a teleporter, a fresh start): its state's mark
  // flipped. Such an answer is no miss and nothing is glided: the view is there at once.
  int32_t put_mark = -1;  // the mark in the last snapshot (-1: none seen)
  int64_t puts = 0;       // how many times it flipped
};

// One drawn frame, `dt` seconds after the last: `p.state` is the player to draw and `drawn` its
// origin with the correction still being smoothed away. False while there is no snapshot to
// draw at all.
bool q3_predict_step(Q3Predict& p, const Q3ClientEnd& end, double dt, ge::shooter::Vec3f& drawn);

}  // namespace shooters_edge::net
