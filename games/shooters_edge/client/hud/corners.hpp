// THE TOP-RIGHT CORNER: the frame rate (`scr_showfps`, hud/frame_graph.hpp) and under it the
// engine's corner readouts (`scr_showspeed`, `scr_clock`, hud/corner_readouts.hpp) and, in a game
// joined on a server, the net graph or the poor connection's sign (`scr_netgraph`), read from the
// player's own game: his speed from his velocity, the game's time since he entered the map, the
// time of day from the computer's clock.
//
// ge:summary Shooter's Edge's top-right corner: the frame rate, the speed and the clock
// ge:keywords scr_showspeed scr_clock scr_showfps scr_netgraph corner-readouts corner_readings
// ge:keywords draw_corners connection-warning poor-connection net-sign connection-watch
// ge:skill ui
// ge:test tests/shooters_edge_connection_sign_test.cpp
#pragma once

#include <ctime>

#include "hud/corner_readouts.hpp"
#include "hud/net_graph.hpp"
#include "hud/net_sign.hpp"
#include "platform/pacing.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// What the readouts show now: from `l` when a game is hosted (its player's speed, the time on this
// map), else no speed and `fallback_s` as the game's time (a demo's clock); the time of day
// always.
ge::hud::Readings corner_readings(const Listen* l, double fallback_s = 0);

// What the poor connection's sign (`scr_netgraph 2`, hud/net_sign.hpp) knows of a game joined.
struct ConnectionWatch {
  ge::hud::NetWatch watch;
  int level = 0;      // the level it was begun on
  double play_s = 0;  // its clock, standing while the game does

  // Once a frame of `frame_s` seconds: the packets `net` took since the last. Begun afresh with no
  // server (nullptr) and on a new `level`; `standing`: the game waits, so a silence is no trouble.
  void follow(const ge::hud::NetHistory* net, int level_now, bool standing, double frame_s);
};

// The frame rate, then the readouts under it, then the net graph or the poor connection's sign
// when `net` is a server's packets (nullptr: no server, neither), in the top-right corner of a
// `w` x `h` screen.
void draw_corners(ge::ui::DrawList& dl, int w, int h, const ge::platform::Pacing& pacing,
                  const ge::hud::ReadoutSettings& s, const ge::hud::Readings& r,
                  const ge::hud::NetHistory* net = nullptr,
                  const ConnectionWatch* connection = nullptr);

// The local date and time now (the wall clock).
std::tm local_time();

}  // namespace shooters_edge::client
