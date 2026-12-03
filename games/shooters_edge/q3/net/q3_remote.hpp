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
// NOT YET: the player's own moves run ahead of the server (q3_predict.hpp), entities drawn
// between snapshots, a pack the window lacks fetched and mounted.
//
// ge:summary The window joined to a server of Quake III Arena: its client end driven by the
// ge:summary hands, drawn through the recording reader
// ge:keywords remote-client connect join-server q3 protocol-68 q3-join q3_remote_start
// ge:keywords q3_remote_step q3remote hands usercmd weapon-key packs pure growing-recording
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "shooters_edge/net/joined_end.hpp"
#include "shooters_edge/net/qw_remote.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"

namespace shooters_edge::net {

inline constexpr int kQ3MoveGapMs = 8;  // 125 moves a second at most

struct Q3Remote {
  std::unique_ptr<Q3Join> join;  // joined to a server of Quake III Arena (null: not)
  JoinedEnd shared;              // what the shared remote reads of any module's end
  int64_t frames = 0;            // frames drawn from its stream
  int32_t snapshot_ms = 0;       // the join's clock when the newest snapshot came
  int32_t move_ms = 0;           // and when the last move was made
  uint64_t snapshots_seen = 0;
  int weapon = 0;       // the weapon a key asked for (0: none yet)
  std::string loading;  // the map named by the game state, for the loading screen's foot
};

// Quake III Arena's state on `r`, made on the first ask.
Q3Remote& q3_remote(Remote& r);
const Q3Remote& q3_remote(const Remote& r);

// The user info a join sends: the player's name, rate, figure and password in the game's keys.
std::string q3_user_info(const ClientConfig& cfg);
// The game's client started over `r.transport` to `r.server` with the player's settings.
void q3_remote_start(Remote& r, const ClientConfig& cfg);
// One window frame of `wall_s` s (qw_remote.hpp's `remote_step` for a server of the game).
RemoteStep q3_remote_step(Remote& r, double wall_s, std::vector<std::string>& said);
// Its goodbye sent at once, and the end let go.
void q3_remote_stop(Remote& r);

}  // namespace shooters_edge::net
