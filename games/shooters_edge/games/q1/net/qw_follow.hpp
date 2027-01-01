// A SPECTATOR FOLLOWING THE PLAY (docs/tv.md § The watcher): the camera a scripted QuakeWorld
// client (qw_client.hpp) rides when it watches a match for a broadcast, so its recording plays back
// as one player's view rather than a spectator standing at the start.
//
// WHOM: the top fragger among the players in the game (named in their user info and not
// spectators, whether in sight or not; a tie goes to the lowest slot). The tracked player is kept
// for at least `dwell_s` and while he leads; once he has been dead `deathwait_s` (the death shown
// first), left, or turned spectator, the camera moves to the top fragger at once. A player with
// strictly more frags takes it after the dwell.
//
// HOW: the server is told (`ptrack <slot>` on the reliable stream, a bare `ptrack` with nobody to
// follow), so it sends the tracked player's stats, his weapon frame and his record wherever he is;
// each move the client sends no movement, the tracked player's own view angles, and a teleport
// (`tmove`) to his origin whenever he has moved, so what the server sends it is what he sees. A
// recording of it is a first-person recording of him (demo.hpp's tracking spectator).
//
//   QwFollow f;   cfg.brain = [&] { return follow_command(f, client); };
//   every tick, before client_tick: follow_tick(f, client)
//
// BY HAND (`follow_by_hand`): a window joined as a spectator picks for itself, unless
// `cam_hightrack` is on (QwHandFollow::high: the top fragger, as above). The first press of
// attack while free follows a player (the one after the last followed, slot order upward and
// wrapping), the next press lets go and flies free again; while following, jump moves to the
// next player, and jump with move down held to the one before. Nobody to follow says "No target
// found ..."; one who leaves or turns spectator hands the camera to the next. The server is told
// and the moves are made as above, the view taking the followed player's angles. A window that
// has just joined follows by itself (`QwHandFollow::first`): the top fragger, or the first player
// to come in; a press of its own or a move before that leaves the camera free.
//
// THE EYE (`follow_seen`): the window draws the followed player's own eyes, his place run forward
// as every other player's is, not the spectator's body, which the server moves to him a round trip
// late. A player followed whose records do not come (the server took the `ptrack` before he was in
// the game, or lost him since) is told to the server again once a second, and once more when the
// first comes: standing in the camera's sight he is sent though the server refused to track him.
//
// ge:summary A spectator following the play: the top fragger tracked by ptrack, tmove and his view
// ge:keywords follow spectator ptrack tmove track camera watcher top-fragger dwell deathwait
// follow-by-hand spectate
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_follow_test.cpp
#pragma once

#include <string>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"

namespace shooters_edge::net {

struct QwFollow {
  double dwell_s = 4;      // least time on a player before a better one takes the camera
  double deathwait_s = 2;  // a dead player stays on screen this long
  int slot = -1;           // the player followed (-1: nobody)
  double since = 0;        // when the camera came to him, the network's time, s
  double died_at = -1;     // when he was last seen dead (-1: alive)
  int told = -1;           // the slot the server was last told (-1: none, -2: never told)
  sh::Vec3f moved_to;      // the last teleport sent
  bool moved = false;
  int switches = 0;          // times the camera moved to another player
  double told_at = 0;        // when the server was last told, the network's time, s
  bool told_unseen = false;  // told before a record of his came: the server may have refused him
};

// How long the followed player's records may stay away before the camera is the spectator's own
// again and the server is told once more, s.
inline constexpr double kFollowLostS = 1;

// Whether slot `k` is a player in the game, as the client last heard.
bool follow_candidate(const QwClientEnd& c, int k);
// Whether the followed player's records come: he has one since the camera chose him, not
// `kFollowLostS` old. Until then there is nothing to see through his eyes.
bool follow_seen(const QwFollow& f, const QwClientEnd& c);
// The camera's choice for this tick, and the server told when it changed. Does nothing until the
// client is active.
void follow_tick(QwFollow& f, QwClientEnd& c);
// The move to send: no movement, the followed player's view angles; and the teleport to his origin
// queued on the client when he has moved.
sh::MoveCmd follow_command(QwFollow& f, QwClientEnd& c);

// The next player to follow after slot `from` going by `step` (1 up, -1 down), wrapping, `from`
// itself last; -1 when nobody is in the game.
int follow_next(const QwClientEnd& c, int from, int step);

// THE EYE DRAWN: the followed player's records come at the network's pace and the picture at the
// display's, so his place and his turning, taken as they come, stand still one frame and jump the
// next. The eye is carried on by his velocity and drawn in on his place and view over the frames
// after; a jump past `kFollowSnapU` (a teleport, a new life, another player) is taken at once.
inline constexpr float kFollowSnapU = 64;
struct FollowEye {
  int slot = -1;  // whose eye it is (-1: nobody's yet)
  sh::Vec3f at;   // his origin as drawn
  sh::Vec3f angles;
};
// The eye `dt` seconds on: `slot`'s place, velocity and view as the client now has them.
void follow_eye(FollowEye& e, int slot, sh::Vec3f origin, sh::Vec3f velocity, sh::Vec3f angles,
                double dt);

// A window's spectator choosing by hand (BY HAND above).
struct QwHandFollow {
  QwFollow camera;                // the player followed (`camera.slot`, -1 flying free)
  int last = -1;                  // the last one followed: the next attack starts after him
  uint8_t buttons = 0;            // the last command's buttons (a press is a new bit)
  std::vector<std::string> said;  // the lines for the console, taken by the window
  // cam_hightrack 1 (the window's, every frame): the top fragger followed as a demo's view and a
  // broadcast's watcher are (follow_tick), the presses not taken; attack or jump pressed asks for
  // it off (`high_dropped`), the player's own pick, as demo_track turns it off in a demo.
  bool high = false;
  bool high_dropped = false;
  FollowEye eye;
  bool first = false;  // just joined: the first player there is to follow is followed
};
// One move of a spectator: the presses in `cmd` taken; while following, `cmd` made the followed
// player's (no movement, his angles, the teleport queued) and `view` turned to his, true. False
// (`cmd` left as it was) while flying free or until the client is active.
bool follow_by_hand(QwHandFollow& h, QwClientEnd& c, sh::MoveCmd& cmd, sh::Vec3f& view);

}  // namespace shooters_edge::net
