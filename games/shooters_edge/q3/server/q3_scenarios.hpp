// THE RECORDED MATCHES OF QUAKE III ARENA'S RULES: a hall of brushes with one of everything a
// map can hold (every weapon, ammo, armor, health, power and holdable, both flags, a pad, a
// teleporter, doors in a team, a lift, a button and what it sets off, triggers that hurt and
// fire, shooters, a laser, a train on its corners, turning, bobbing and swinging brushes, water,
// lava and slime, named places), and the scripted matches played in it: a free for all, a match
// to its frag limit and on to the next map, a duel with a warm-up and a line of waiting players,
// a team match to its time limit, a capture game, and a session of everything players type.
//
// - **A match is a list of what a server does** (`Q3HostAction`): start, connect, begin, a move
//   command, a typed line, a console line, a frame, disconnect, end. `Q3ScenarioRun` hands them
//   out one at a time, each already done to its own `Q3Game`, so anything else that claims to be
//   the same rules is given the same list and compared after every step.
// - **The players are scripted from the match itself**: each frame a scenario's plan reads the
//   game as it stands (who is alive, where, who carries a flag) and sets every player's held
//   command (turn to the nearest foe, close in, strafe, fire; carry a flag home), joins and
//   drops players and types lines at set frames. The plan draws from a generator of its own.
// - **The server's part is played too**: a restart the rules ask for (a warm-up's end, a vote),
//   the next map at a match's end and a kick are carried out as a server would: the match
//   ended, started again, three frames run, every player connected and begun again, one frame
//   more.
// - **A recording** is text: every `every`th frame of a scenario and its last write one line,
//   with a hash folded over EVERY step's whole outcome (each entity's wire state and server
//   part, each player's state, the numbered texts, what clients and the console were sent, the
//   log), so a difference at any step shows in the next line.
//
// ge:summary Quake III Arena's rules' recorded matches: the hall, the scripts, the run, the hash
// ge:keywords q3 q3-game q3-rules scenarios hall recording host-action scripted-players golden
// ge:keywords map-restart next-map warm-up duel capture-the-flag q3_game_recording
// ge:skill shooter classic testing
// ge:test tests/shooters_edge_q3_scenarios_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"

namespace shooters_edge::server {

// One thing a server does to a match.
struct Q3HostAction {
  enum Kind : uint8_t {
    start,       // `time`, `seed`; `flag`: a restart
    end,         // `flag`: for a restart
    connect,     // `client`, `text` its info; `flag`: its first time
    begin,       // `client`
    user_info,   // `client`, `text` its new info
    command,     // `client`, `cmd`
    typed,       // `client`, `text` the line
    console,     // `text` the line
    frame,       // `time`
    disconnect,  // `client`
  };
  Kind kind = frame;
  bool flag = false;
  int32_t client = 0;
  int32_t time = 0;
  uint32_t seed = 0;
  gc::Q3Command cmd{};
  std::string text;
};

struct Q3Stage;

struct Q3Scenario {
  const char* name = "";
  Q3Settings set;
  uint32_t seed = 1;
  int frames = 0;  // server frames of 50 ms, the restarts' own not counted
  void (*plan)(Q3Stage& stage) = nullptr;
};

// What a scenario's plan reads and sets, once a frame before the frame's commands.
struct Q3Stage {
  const Q3Game* game = nullptr;
  int frame = 0;     // 1 for the first
  int32_t time = 0;  // the level's clock this frame ends at
  gc::Q3Rand rng;    // the plan's own draws
  gc::Q3Command held[gc::kQ3MaxClients] = {};
  std::string info[gc::kQ3MaxClients];
  // Where a player is headed instead of fighting, while `frame` is under his `errand_until`.
  sh::Vec3f errand[gc::kQ3MaxClients];
  int errand_until[gc::kQ3MaxClients] = {};
  // What a player's hand is made to hold whatever his plan says, while `frame` is under his
  // `hold_until`: the weapon (0: his plan's) and the buttons (-1: his plan's).
  int hold_weapon[gc::kQ3MaxClients] = {};
  int hold_buttons[gc::kQ3MaxClients] = {};
  int hold_until[gc::kQ3MaxClients] = {};
  int peace_until = 0;  // nobody fires while `frame` is under it, unless a hold has him
  // What a plan has done that it does once: `once(bit)` is true the first time it is asked.
  uint32_t did = 0;
  bool once(uint32_t bit) { return !(std::exchange(did, did | bit) & bit); }
  // A player (-1: nobody) and a frame a plan keeps for itself: who walked out and when he asks
  // in again, who died where his flag now lies.
  int kept = -1, kept_frame = 0;
  std::deque<Q3HostAction>* queue = nullptr;

  bool in(int n) const { return game->clients[n].pers.connected == Q3Connected::yes; }
  bool alive(int n) const;
  sh::Vec3f at(int n) const { return gc::q3_vec(game->clients[n].ps.origin); }
  // A player asks in (and begins), changes his info, leaves; a line typed by him or at the
  // server's console.
  void join(int n, std::string_view name, std::string_view more = {}, bool local = false);
  void retell(int n, std::string_view info_text);
  void leave(int n);
  void type(int n, std::string_view line);
  void console(std::string_view line);
  // What a player holds this frame: `fight` turns to the nearest living foe, closes in, strafes
  // and fires (a dead one presses to come back, a watcher drifts); `walk_to` heads for a point,
  // firing at whoever `fight` would; `wander` holds something drawn at random a while.
  void fight(int n);
  void walk_to(int n, sh::Vec3f point);
  void wander(int n);
  // Turns `n`'s held view to look from his eye at `point`, `noise` degrees off at most.
  void look_at(int n, sh::Vec3f point, float noise);
  int nearest_foe(int n) const;  // -1: nobody to fight
};

// The hall, read back as a map and ready to trace.
struct Q3ScenarioHall {
  ge::brush::Map map;
  std::unique_ptr<ge::brush::BrushTracer> tracer;
};
std::unique_ptr<Q3ScenarioHall> q3_scenario_hall(std::string* error);
// The hall's entities, as a map's entity text.
std::string_view q3_scenario_entities();
// The hall and its entities as a map file of the game's own family, as a server reads a level.
bool q3_scenario_hall_file(std::vector<uint8_t>& out, std::string* error);
const std::vector<Q3Scenario>& q3_scenarios();

class Q3ScenarioRun {
 public:
  Q3ScenarioRun(const Q3Scenario& scenario, const Q3Collide& map);
  // Does the next thing to the match and says what it was; false once the scenario is over.
  bool next(Q3HostAction& done);
  Q3Game& game() { return *game_; }
  const Q3Stage& stage() const { return stage_; }
  // What the last `connect` was answered: empty when let in.
  const std::string& refusal() const { return refusal_; }

 private:
  void plan_frame();
  void apply(const Q3HostAction& a);
  void react();
  void queue_restart(bool restart);
  bool wanted(const Q3HostAction& a) const;

  const Q3Scenario& scenario_;
  Q3Collide map_;
  std::unique_ptr<Q3Game> game_;
  Q3Stage stage_;
  std::deque<Q3HostAction> queue_;
  size_t console_seen_ = 0;
  uint32_t starts_ = 0;
  std::string refusal_;
};

// `hash` folded over everything the match shows of itself now, what it sent since
// `seen` (which is brought up to date) included.
struct Q3Seen {
  size_t out = 0, console = 0, drops = 0, portals = 0, log = 0;
};
uint64_t q3_game_fold(uint64_t hash, const Q3Game& g, Q3Seen& seen);

// How a recorded scenario ended, for whoever checks that it did what it is there for: its
// log and fault, the starts it saw (a restart apart), the clients dropped, the sides' scores.
struct Q3Played {
  std::string log, fault;
  int starts = 0, restarts = 0, drops = 0;
  int32_t red = 0, blue = 0;
};

// Every scenario played by the rules, as lines; `played`, when asked for, gets one entry a
// scenario in `q3_scenarios`' order.
std::vector<std::string> q3_game_recording(const Q3Collide& map, int every = 20,
                                           std::vector<Q3Played>* played = nullptr);

}  // namespace shooters_edge::server
