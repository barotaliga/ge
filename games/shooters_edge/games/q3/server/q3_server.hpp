// QUAKE III ARENA'S RULES AS A RUNNER (server/rules_runner.hpp): the match (`Q3Game`,
// q3_game.hpp) behind the table of calls every host runs a game's rules through, so the classic
// server, the labs and the tests host it as they host any other game's.
//
// - **A map** starts on the brushes it carries (`MapSpec::brushes`): the entity space traces
//   them through `q3_brush_collide`, the map's own entity text is read, and the match's first
//   three frames run at once, as a server settles a map before anyone is let in.
// - **The clock** is the level's, in whole milliseconds. The host's frames add its step
//   (`sv_mintic`); a rules frame runs whenever `1000 / sv_fps` ms have gone by (50 at the
//   default 20).
// - **A command** (`sh::MoveCmd`) becomes the game's own: the view's degrees as 16-bit turns,
//   the three axes as -127..127 (400 units a second is a full push), jump as a full push up,
//   attack and use as their buttons, and its time the player's own clock moved on by the
//   command's length, held within the window the rules allow around the level's.
// - **A view the rules turn** (a spawn, a teleporter, a turning floor) is added to a command's
//   view by the rules themselves (their delta angles). With `Q3ServerOptions::clients_take_view`
//   the turn is also told (`RulesCommon::turns`) for a client that makes it its own view: the
//   delta as of the last turn its packet says it has taken (`sh::Packet::turns_taken`; from a
//   sender that says nothing, once a command comes back looking where the rules turned him) counts
//   as spent and his commands' views are the views he gets, held here within the pitch the move
//   allows (ge::gen3::kSteepest), so the move never turns a view back by itself.
// - **The weapon a command names** is the player's hand's (`Q3Hand`), kept here as the game's
//   client keeps it (games/q3/defs/q3_hand.hpp): the one he spawned with, the one an impulse 1..9
//   picks when he carries it, the next and the one before (impulse 10 and 12, as in the series'
//   other games), a weapon just picked up (the machinegun apart; never when his info's
//   `cg_autoswitch` is 0), and the best one with rounds left once he pulls the trigger on an empty
//   one.
// - **What the rules send** is read after every call: a print, a centre print and chat become
//   the sink's events for every kind of client; every command is also kept as sent (`sent`) for
//   the game's own wire, which a host drains. A line the rules ask of the server's console is
//   run: a restart or the next map becomes the runner's pending map change, a kick a drop.
// - **The world** (`RulesCommon::world`) is filled after every call: entity `n` is row `n + 1`
//   (the players first), with its place, box, model and, for a shot in flight, its kind.
//
// ge:summary Quake III Arena's rules as a runner: the map started, commands taken, the world
// ge:keywords q3 q3-server q3-runner rules-runner runner-calls q3_runner q3_of make_q3_server
// ge:keywords q3_bind_settings move-command weapon-hand fill-world sv_fps level-clock pending-map
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_server_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/trace.hpp"
#include "shooters_edge/games/q3/defs/q3_hand.hpp"
#include "shooters_edge/games/q3/server/q3_arenas.hpp"
#include "shooters_edge/games/q3/server/q3_bot_roster.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace ge::console {
class Cvars;
}
namespace ge::bsp {
class BrushTracer;
struct Map;
}  // namespace ge::bsp

namespace shooters_edge::server {

struct Q3Brains;

struct Q3ServerOptions {
  uint32_t seed = 1;
  // The clients take the server's view as their own when it turns them (the header). False: the
  // game's own model, where a client keeps its angles and the rules' delta angles stay added.
  bool clients_take_view = false;
  // The game's files (false: no such file): the bots' list is read through it.
  std::function<bool(std::string_view path, std::string& bytes)> read = {};
  // The game's files in a folder by their ending (empty: none listed): the `.bot` and `.arena`
  // files beside the bots' and the arenas' lists.
  Q3FileList list = {};
  // The game's own folder on disk, where the bot maps built from map files are kept (empty: none
  // kept, games/q3/server/q3_botmap.hpp).
  std::string folder = {};
};

// What the game's client keeps of a player between commands, kept here for every client that
// sends the shared command.
struct Q3Hand {
  ge::classic::Q3WeaponHand choice;  // the weapon his commands name (games/q3/defs/q3_hand.hpp)
  bool autoswitch = true;            // his `cg_autoswitch`: a weapon picked up is taken in hand
  int32_t command_time = 0;          // ms: his own clock
  uint32_t last_sequence = 0;        // the newest packet run
  // His view, in 65536ths of a turn: the rules' delta angles as last looked at, the part of them
  // his client has made its own view (`clients_take_view`), and the view the rules turned him
  // to while his client has not sent it back.
  int32_t delta_seen[3] = {};
  int32_t spent[3] = {};
  bool forced = false;
  int32_t forced_angles[3] = {};
  int16_t delta[3] = {};  // the rules' delta angles as a seated bot takes them off
  int32_t buttons = 0;  // game buttons a seated bot's brain holds besides its move (talk, gesture)
};

struct Q3Server : RulesCommon {
  Q3Server();
  // Rules over a match another server runs (`q3_borrowed_server`): it owns the game.
  explicit Q3Server(Q3Game& borrowed);
  ~Q3Server();

  Q3ServerOptions opt;
  std::unique_ptr<Q3Game> own;  // the rules' own match (null: a borrowed one)
  Q3Game& game;
  std::shared_ptr<const ge::bsp::Map> map;  // null until a map starts
  // The entity text the level started from: a remixed map's own, else the map file's (empty: the
  // map file's), which the bots' brains read the level's items from.
  std::string entities;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  int32_t time_ms = 0;     // the level's clock
  double host_ms = 0;      // the host's, which the level's follows a rules frame at a time
  int32_t fps = 20;        // sv_fps
  int32_t restart_at = 0;  // the level time a restart asked with a wait runs at (0: none)
  uint32_t starts = 0;
  bool paused = false;
  int next_userid = 1;
  Q3Hand hands[sh::kMaxClients];
  // Every command the rules sent clients, as sent, for the game's own wire; whoever sends them
  // empties it.
  std::vector<Q3ClientText> sent;
  size_t console_read = 0;  // the lines of `game.console` run so far
  // The model list's index of each item's world model (by item row), of the inline models'
  // first, of a player and of a rocket and a grenade in flight.
  std::vector<int> item_models;
  int player_model = 0, rocket_model = 0, grenade_model = 0;
  sh::Solid world_solid;        // the map's world model as the pool traces it (`sv.brushes`)
  int32_t bots_counted_at = 0;  // the level time `bot_minplayers` last counted the players
  // The bots still to be asked for: the single-player arena's (q3_arenas.hpp), each seated at
  // once on the next wish (its own delay in its words).
  std::vector<Q3ArenaBot> arena_bots;
  // A bot seated with a delay (`addbot`'s, the arena's): connected at once, so everyone's game
  // knows its name and figure as the level is read, it enters the world at this level time (0:
  // entered, or never held back). At most kQ3BeginQueue wait at once.
  int32_t begin_at[sh::kMaxClients] = {};
  // The last single-player report the rules asked the console to show (`postgame ...`), for the
  // menu that shows it; empty until a single-player match ends.
  std::string postgame;
  // Where the bots' settings are read (bot_enable, bot_minplayers, g_spSkill, g_botsFile): the
  // owner's console over a borrowed match, else null for the rules' own `cvars`.
  const ge::console::Cvars* settings = nullptr;
  // Over a borrowed match: each command a seated bot hands in goes to the owner, which runs it as
  // it runs its own players' and keeps it for its recordings (empty: straight to the match).
  std::function<void(int slot, const gc::Q3Command& cmd)> hand_over;
  // The game's own bots' brains (q3_brain.hpp): made with the first mind, kept across maps.
  std::shared_ptr<Q3Brains> brains;
};

inline const ge::console::Cvars& q3_settings_of(const Q3Server& s) {
  return s.settings != nullptr ? *s.settings : s.cvars;
}

// RULES OVER A MATCH ANOTHER SERVER RUNS (the dedicated server's, net/q3_serve.hpp): the shared
// bots read the loop's pool and seat their players through these as on the rules' own match, but
// the owner runs the frames, carries what the rules ask and owns the clock. `opt.read` reads the
// roster as on the rules' own, and the bots' settings are the owner's `settings` (bound to the
// match's own settings there: the rules register none of theirs over it). The owner's players are
// mirrored into the seats the pool shows, so the bots see them and seat themselves around them.
std::unique_ptr<Q3Server> q3_borrowed_server(Q3Game& game, const Q3ServerOptions& opt,
                                             const ge::console::Cvars& settings);
// A level the owner started on `map` (`name`; `restart`: the same level again): the lists the
// pool reads made again, every seated bot let in again, the pool filled, a single-player arena's
// limits and bots asked for (q3_ladder_start).
void q3_borrowed_level(Q3Server& s, std::shared_ptr<const ge::bsp::Map> map,
                       const std::string& name, bool restart);
// The seated players' commands handed to the match at the owner's clock `time_ms`, before the
// owner runs its frames.
void q3_borrowed_hand_in(Q3Server& s, int32_t time_ms, const sh::Packet* packets, int count);
// After the owner's frames: the owner's players mirrored, each seat's view noted, the pool filled
// again.
void q3_borrowed_after(Q3Server& s);

// The rules' settings, each one of the game's own names with its help, bound in `cvars` to the
// field of `set` the rules read: for any server that holds the rules (the runner's own are these
// and its frame rate and seats).
void q3_bind_settings(ge::console::Cvars& cvars, Q3Settings& set);
// Team Arena's own among them (q3_team_arena_settings.cpp).
void q3_bind_team_arena_settings(ge::console::Cvars& cvars, Q3Settings& set);
// The items a server keeps out of its maps, read as a map starts: every setting of the config's
// own named `disable_<item class>` that is not 0 (`set disable_weapon_bfg 1`); and whose weapons
// the slots fire (`sv_wear`, q3_worn_arms.hpp).
void q3_read_item_settings(const ge::console::Cvars& cvars, Q3Settings& set);
// Whose physics and boxes the players' bodies take (`sv_physics`, `sv_body`), read as a map
// starts by every server that holds the rules; the map is then traced by `q3_trace_rules`.
void q3_read_physics(const ge::console::Cvars& cvars, Q3Settings& set);
// `sv_physics` alone, read each frame too, since the bodies may move as another game's at any
// moment (the boxes wait for a map: a player standing where only his old box fits would be
// stuck). True when it changed: the map's trace takes `q3_trace_rules` again and the clients are
// told.
bool q3_read_feel(const ge::console::Cvars& cvars, Q3Settings& set);
// The trace's rules that go with the collision set the bodies wear, whatever family the map is.
ge::bsp::TraceRules q3_trace_rules(const Q3Settings& set);
// After the rules' frames: a setting the rules turned off once it did its work (the entity
// table's one listing) is set back to 0 where the console shows it.
void q3_settle_settings(ge::console::Cvars& cvars, const Q3Settings& set);

std::unique_ptr<Q3Server> make_q3_server(const Q3ServerOptions& opt);
// The rules as a runner, owning them.
RulesRunner q3_runner(std::unique_ptr<Q3Server> s);
// The rules behind a runner, or null when the runner runs another game's.
Q3Server* q3_of(const RulesRunner& r);

// The bots the server's files list (`g_botsFile`'s list, else the game's own), and whether the
// shared bots may be added (`bot_enable`; never under a mod's own rules, which seat their own).
std::vector<Q3BotInfo> q3_roster_of(const Q3Server& s);
bool q3_bots_enabled(const Q3Server& s);
// A bot seated in `slot` under `name`, joining with `info`'s pairs (its skill, handicap, model).
// With `begin_ms` over 0 it connects now and enters the world that much later (q3_begin_bots).
void q3_seat_bot(Q3Server& s, int slot, const std::string& name, const Q3InfoPairs& info,
                 int32_t begin_ms = 0);
// The bots held back whose time has come enter the world; in single player the announcer names
// each one as it enters.
void q3_begin_bots(Q3Server& s);
// How many bots may wait to enter at once; one more enters at once, and the console says so.
inline constexpr int kQ3BeginQueue = 16;
// How many bots wait to enter now.
int q3_bots_waiting(const Q3Server& s);
// One pair of a seated player's info changed, as if the player sent it (a bot's mind sets its
// sex from its character once it has settled in).
void q3_set_player_info(Q3Server& s, int slot, const std::string& key, const std::string& value);
// A slot for a bot a mod's own rules add (`Q3ModHost::seat_bot`): the first free one the host
// lets them take too, held as theirs (`ClientInfo::own_bot`); -1 when none is. And one given back.
int32_t q3_take_bot_slot(Q3Server& s);
void q3_give_back_bot_slot(Q3Server& s, int slot);

// The shared command as the game's own, for player `slot` (see the header).
// `turns_taken`: `sh::Packet::turns_taken`.
gc::Q3Command q3_command_of(Q3Server& s, int slot, const sh::MoveCmd& cmd,
                            int64_t turns_taken = -1);

}  // namespace shooters_edge::server
