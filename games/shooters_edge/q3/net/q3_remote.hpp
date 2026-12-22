// THE WINDOW JOINED TO A SERVER OF QUAKE III ARENA: the `shooters_edge` window, with Quake III
// Arena loaded, playing on a server of its protocol (`connect <host>[:port]`, port 27960 when
// none): a stock server of the game, or ours (`sesv +set fs_basegame q3`), in another process or
// in the window's own.
//
// HOW IT IS MADE: the client end (q3_net_client.hpp, behind q3_host.hpp's join, so a server of
// ours carries it inside the engine's link when it offers) records what it plays from the join's
// first game state, and the window's drawn recording (`Remote::demo`) reads those blocks as they
// come (q3/client/q3_demo_play.hpp). So the window draws a game it plays exactly as it draws a
// recording it watches: one reader, one state, nothing the game's screen or the map's drawing
// must know of the difference.
//
// THE HANDS: a move a window frame (at most 125 a second) with the window's view angles, the
// movement keys scaled to the game's -127..127, jump and crouch as its up move, fire as its
// attack button, and the weapon wanted (a weapon key's number until another is pressed; before
// any, the one in hand). The server adds the turn it holds for the player to the angles sent, so
// the drawn view is the hands' plus that turn, never a snapshot behind.
//
// A SERVER THAT CHECKS FILES is told the window's packs (`Remote::packs_from`, the game's mounted
// search path) at each game state; without them such a server lets nobody in.
//
// THE PLAYER RUN AHEAD: once the window has loaded the level (`q3_remote_world`), the player's
// own moves the server has not answered are run here on the game's move over the level's
// brushes (q3_predict.hpp), so the eye drawn answers the keys at once and every window frame
// moves it; a guess the server corrects is glided away. The level's brushes are all it runs
// through: a door, a lift or another player in the way is a correction. A new level leaves the
// player as the server sent it until the window hands the new level over.
//
// A PACK THE WINDOW LACKS (a level's system info names one not among `Remote::packs_from`) is
// fetched down the game's own connection, one at a time, handed to `Remote::keep_pack` (the
// game's folder and the search path), and the level is asked for again with the packs then
// held. Until then nothing of the level is read, so the window loads it once, with its files.
// A pack the server will not send, or one that cannot be kept, ends the join in words.
//
// THE MENU'S STAND: on a server of ours on this machine (the link taken, the address this
// machine's), the menu going up or down is told to the server (`menupause 1|0`), which stands
// while nobody else is in (q3_serve.hpp). The window then stands with it as a game of one's own
// does: no move sent, the clock it times moves by held, the server's silence not counted
// (`Remote::own_server`, `Remote::standing`).
//
// THE SINGLE-PLAYER REPORT a server of ours sends the player on its own machine (`postgame ...`)
// is run on the window's console as the player's own line, which shows the screen after an arena.
//
// ge:summary The window joined to a server of Quake III Arena: its client end driven by the
// ge:summary hands, drawn through the recording reader
// ge:keywords remote-client connect join-server q3 protocol-68 q3-join q3_remote_start
// ge:keywords q3_remote_step q3remote hands usercmd weapon-key packs pure growing-recording
// ge:keywords q3_remote_world prediction run-ahead postgame-report menupause menu-stand
// ge:keywords map-pack q3_window_packs q3_kept_pack_name
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/map_repo.hpp"
#include "shooters_edge/net/joined_end.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/q3/defs/q3_hand.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"
#include "shooters_edge/q3/net/q3_predict.hpp"

namespace ge::brush {
class BrushTracer;
struct Map;
}  // namespace ge::brush

namespace ge::gen3 {
struct Pack;  // gen3/packs.hpp
}  // namespace ge::gen3

namespace shooters_edge::client {
struct Q3DemoView;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

inline constexpr int kQ3MoveGapMs = 8;  // 125 moves a second at most

struct Q3Sweep;  // q3_remote_words.hpp

struct Q3Remote {
  // Servers looked for from the console (`localservers`, `ping`), kept across joins.
  std::shared_ptr<Q3Sweep> sweep;
  std::unique_ptr<Q3Join> join;  // joined to a server of Quake III Arena (null: not)
  JoinedEnd shared;              // what the shared remote reads of any module's end
  int64_t frames = 0;            // frames drawn from its stream
  // The eye as the last two snapshots had it: what a player not run ahead is drawn between.
  ge::shooter::Vec3f eye_old{}, eye_new{};
  // The game's own view (its scene of figures, items and missiles) of the last two snapshots,
  // and the one drawn between them.
  std::shared_ptr<const client::DemoModuleView> view_old, view_new;
  std::shared_ptr<client::DemoModuleView> view_drawn;
  std::shared_ptr<client::Q3DemoView> view_ahead;  // the drawn view with the run ahead's weapon
  int64_t heard_ahead = 0;  // the player's own events started before a snapshot told them
  int32_t snapshot_ms = 0;  // the join's clock when the newest snapshot came
  int32_t move_ms = 0;      // and when the last move was made
  int32_t move_time = 0;    // the last move's server time: the next is later
  bool in_level = false;    // the player has been in this game state's level
  uint64_t snapshots_seen = 0;
  // THE LAGOMETER'S FEED. Each snapshot that came is one packet of `shared.net`, with the ping
  // the server says the player has; the server's messages that never came before it are its lost
  // ones, and one whose base was no longer held is stale. Beside it: whether the newest snapshot
  // was held back for the player's rate (and how many were), and how far the frame drawn now is
  // from the newest snapshot, in ms of the join's clock (negative: none yet).
  int64_t net_sequence = 0, net_read = 0;  // the channel's sequence and messages read, then
  uint64_t thrown_seen = 0;
  bool rate_delayed = false;
  uint64_t rate_delayed_count = 0;
  int32_t snapshot_age_ms = -1;
  ge::classic::Q3WeaponHand hand;  // the weapon the moves ask for (q3/defs/q3_hand.hpp)
  std::string loading;             // the map named by the game state, for the loading screen's foot
  // Packs the level needs that the window lacks, the one being fetched first; and those asked
  // for since the join, so one the server's list still wants after it came is not asked again.
  std::vector<std::string> fetching, fetched;
  // Packs the server would not send, played without: never asked for again on this server.
  std::vector<std::string> unsent;
  // The level's map fetched from the server's map repositories (q3_repo_start), and the game
  // folder the server names (its `fs_game`), which what came is kept under.
  ge::shooter::MapRepoFetch repo;
  std::string repo_game;
  // The file coming down the connection as the connecting screen times it: its name and the
  // join's clock when it was first seen coming.
  std::string fetch_seen;
  int64_t fetch_since_us = 0;
  // The player run ahead of the server over the level the window loaded (null: as sent).
  std::shared_ptr<ge::brush::BrushTracer> tracer;
  std::shared_ptr<Q3SolidWorld> solids;  // the level and what stands in it, for the run ahead
  Q3Predict predict;
  std::string physics;  // the `sv_physics` the run ahead goes by, as the server last told it
  // The server runs moves on its own clock (its `g_synchronousClients`, in its system info): the
  // player is drawn as the server has them, never run ahead.
  bool synchronous = false;
  // The fetch as the window's settings last had it (`cl_downloadname` and its three beside).
  struct ToldFetch {
    std::string name;
    int32_t size = 0, count = 0;
  } told_fetch;
  // THE DRAWN CLOCK, in the server's ms: it runs at the wall clock's pace every frame and is eased
  // toward one snapshot behind the newest (its own pace kept when a snapshot comes early or late),
  // so what is drawn between two snapshots moves as smoothly as the frames are drawn and never
  // stands still while the next is on its way; -1 before the first. `drawn_wall_s` is the window's
  // clock when it was last moved.
  double drawn_ms = -1, drawn_wall_s = -1;
  // The view's motion (DemoState::kick) as last drawn, eased toward the run ahead's or, on a frame
  // not run ahead, the newest snapshot's (`kick_told`); `kick_wall_s` the window's clock then (-1:
  // none yet, drawn where it should be).
  ge::shooter::Vec3f kick_drawn{}, kick_told{};
  double kick_wall_s = -1;
  int32_t time_nudge_ms = 0;  // cl_timenudge: the drawn time moved against the server's
  bool told_menu = false;     // the server was last told the menu is up (`menupause 1`)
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

// The line at the console's foot while a server is joined: the pack coming down the connection
// with the share of it that has come (`progress` 0..1; -1 while its size is unknown), else the
// level being loaded; "" once the match plays.
std::string q3_remote_foot(const Q3Remote& q, double& progress);

// The way in as the game's connecting screen shows it (client/join_shown.hpp), the server named
// `server`, at the join's clock `now_us`: the step and its requests, the level once named, the
// file coming; false once the level's own picture takes over (or nothing is joined).
bool q3_join_shown(Q3Remote& q, const std::string& server, int64_t now_us,
                   client::JoinShown& shown);

// The user info a join sends: the player's name, rate, figure and password in the game's keys.
std::string q3_user_info(const JoinConfig& cfg);

// The console line that shows a single-player report (`postgame ...`, as the server sent it):
// `menu_own` with the report, then the level's `map` and each placed player's name, each in
// quotes (`name_of` a client's name), so the screen needs nothing else of the match
// (q3/menu/q3_postgame.hpp reads it back).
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
void q3_remote_world(Remote& r, const ge::brush::Map* level);
// Its goodbye sent at once, and the end let go.
void q3_remote_stop(Remote& r);

// A LEVEL PLAYED OUT OF ITS MAP PACK (q3_packs.hpp: the system info's `sv_mapPack`, the pack
// listed under its alias "<folder>/maps-<name>"): the packs the window holds for the level on
// `map` are its mounted ones and, when no mounted pack holds the map, the zip pack beside it that
// holds it (listed at the mount, or written since in a game folder mounted), so a pack it holds is
// never fetched again.
std::vector<ge::gen3::Pack> q3_window_packs(const Remote& r, std::string_view system_info,
                                            std::string_view map);
// The name a fetched pack is kept under (`Remote::keep_pack`): the level's map pack, fetched under
// its alias, as "<folder>/maps/<map>.pk3" beside the map, where it is opened with the map alone;
// any other as it was asked for.
std::string q3_kept_pack_name(std::string_view system_info, std::string_view map,
                              const std::string& fetched);

// A LEVEL WHOSE MAP THE WINDOW LACKS on a server that names its map repositories (the system info's
// `sv_mapRepo`, genres/shooter/map_repo.hpp): the window fetches the map from them itself
// (`cl_map_repo`, on unless 0) before it asks the server for any pack, so the server's link is
// spared the map. True when the fetch started.
bool q3_repo_start(Remote& r, Q3Remote& q, std::string_view system_info,
                   std::vector<std::string>& said);
// One step of that fetch; true once it is over, what came kept in the game folder
// (`Remote::keep_file`), or none and why said: the server's packs are asked for then.
bool q3_repo_step(Remote& r, Q3Remote& q, std::vector<std::string>& said);

}  // namespace shooters_edge::net
