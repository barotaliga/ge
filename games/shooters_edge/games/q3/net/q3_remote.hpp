// THE WINDOW JOINED TO A SERVER OF QUAKE III ARENA: the `shooters_edge` window, with Quake III
// Arena loaded, playing on a server of its protocol (`connect <host>[:port]`, port 27960 when
// none): a stock server of the game, or ours (`sesv +set fs_basegame q3`), in another process or
// in the window's own.
//
// The join itself (the clock, the packets counted, the packs fetched, the recording read, the
// menu's stand, what is drawn between snapshots) is every third-generation game's
// (net/gen3_remote.hpp); this is what the game hands in and its state.
//
// THE HANDS: a move a window frame (at most 125 a second) with the window's view angles, the
// movement keys scaled to the game's -127..127, jump and crouch as its up move, fire as its
// attack button, and the weapon wanted (a weapon key's number until another is pressed; before
// any, the one in hand). The server adds the turn it holds for the player to the angles sent, so
// the drawn view is the hands' plus that turn, never a snapshot behind.
//
// THE PLAYER RUN AHEAD: once the window has loaded the level (`q3_remote_world`), the player's
// own moves the server has not answered are run here on the game's move over the level's
// brushes (q3_predict.hpp), so the eye drawn answers the keys at once and every window frame
// moves it; a guess the server corrects is glided away. The level's brushes are all it runs
// through: a door, a lift or another player in the way is a correction. A new level leaves the
// player as the server sent it until the window hands the new level over.
//
// THE SINGLE-PLAYER REPORT a server of ours sends the player on its own machine (`postgame ...`)
// is run on the window's console as the player's own line, which shows the screen after an arena.
//
// ge:summary The window joined to a server of Quake III Arena: its client end driven by the
// ge:summary hands, drawn through the recording reader
// ge:keywords remote-client connect join-server q3 protocol-68 q3-join q3_remote_start
// ge:keywords q3_remote_step q3remote hands usercmd weapon-key gen3-remote
// ge:keywords q3_remote_world prediction run-ahead postgame-report q3_window_packs
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/defs/q3_hand.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_predict.hpp"
#include "shooters_edge/net/gen3_remote.hpp"
#include "shooters_edge/net/remote.hpp"

namespace ge::bsp {
class BrushTracer;
struct Map;
}  // namespace ge::bsp

namespace shooters_edge::client {
struct Q3DemoView;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct Q3Sweep;  // q3_remote_words.hpp

// A movement key held whole while running, in the hands' unit (`Controls::whole_key`): the
// command's 127, a walk's half of it its 64, and a key held for a part of the frame that part.
inline constexpr int kQ3WholeKey = 320;

// The join's state: what every game on the kit keeps (gen3_remote.hpp) and the game's own.
struct Q3Remote : Gen3Remote<Q3EndGame> {
  // Servers looked for from the console (`localservers`, `ping`), kept across joins.
  std::shared_ptr<Q3Sweep> sweep;
  std::shared_ptr<client::Q3DemoView> view_ahead;  // the drawn view with the run ahead's weapon
  int64_t heard_ahead = 0;         // the player's own events started before a snapshot told them
  ge::classic::Q3WeaponHand hand;  // the weapon the moves ask for (games/q3/defs/q3_hand.hpp)
  // The player run ahead of the server over the level the window loaded (null: as sent).
  std::shared_ptr<ge::bsp::BrushTracer> tracer;
  std::shared_ptr<Q3SolidWorld> solids;  // the level and what stands in it, for the run ahead
  Q3Predict predict;
  std::string physics;  // the `sv_physics` the run ahead goes by, as the server last told it
  // The server runs moves on its own clock (its `g_synchronousClients`, in its system info): the
  // player is drawn as the server has them, never run ahead.
  bool synchronous = false;
  // cg_timescaleFadeSpeed: the game speed this window last set on its own server, and the
  // window's clock when it did (-1: not yet).
  float timescale = 1;
  double timescale_told_s = -1;
};

// cg_timescaleFadeEnd and cg_timescaleFadeSpeed: the game speed `now` moved toward `end` by
// `speed` a second of game time over `game_s` of it, never past `end`.
float q3_timescale_fade(float now, float end, float speed, double game_s);

// The people in the game the server last told of (its players' texts), the server's own bots
// (those with a skill) not counted.
int q3_people_in(const Q3ClientEnd& end);

// Quake III Arena's state on `r`, made on the first ask.
Q3Remote& q3_remote(Remote& r);
const Q3Remote& q3_remote(const Remote& r);

// The user info a join sends: the player's name, rate, figure and password in the game's keys.
std::string q3_user_info(const JoinConfig& cfg);

// The console line that shows a single-player report (`postgame ...`, as the server sent it):
// `menu_own` with the report, then the level's `map` and each placed player's name, each in
// quotes (`name_of` a client's name), so the screen needs nothing else of the match
// (games/q3/menu/q3_postgame.hpp reads it back).
std::string q3_report_line(std::string_view report, std::string_view map,
                           const std::function<std::string(int client)>& name_of);
// The window's settings told to the server when one moved while joined: the name, the rate, the
// figure and the password read through `r.setting`, sent as the whole user info again. Returns
// whether anything was sent.
bool q3_remote_user_info(Remote& r);
// The game's client started over `r.transport` to `r.server` with the player's settings.
void q3_remote_start(Remote& r, const JoinConfig& cfg);
// One window frame of `wall_s` s (remote.hpp's `remote_step` for a server of the game).
RemoteStep q3_remote_step(Remote& r, double wall_s, std::vector<std::string>& said);
// The level the window loaded for the join's newest level, for the player run ahead (nullptr,
// or a map of another family: the player is drawn as the server sends it). The map outlives
// the level.
void q3_remote_world(Remote& r, const ge::bsp::Map* level);
// Its goodbye sent at once, and the end let go.
void q3_remote_stop(Remote& r);

// The shared packs of a level (gen3_remote_fetch.hpp) with the game's part.
inline std::vector<ge::gen3::Pack> q3_window_packs(const Remote& r, std::string_view system_info,
                                                   std::string_view map) {
  return gen3_window_packs(kQ3PackGame, r, system_info, map);
}

}  // namespace shooters_edge::net
