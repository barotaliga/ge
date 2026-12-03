// QUAKE III ARENA'S LAGOMETER AS A LIST: the small graph at the lower right of a game joined over
// a network, on the HUD's 640 by 480 field (q3_hud.hpp). Two rows of bars, the newest at the
// right, one bar a column of the screen:
//
// - **The upper row** is each frame drawn: how far the frame's time lay from the newest snapshot's.
//   Past it (the view is guessed ahead) the bar is yellow and stands up from the row's line;
//   short of it (the view is blended between two snapshots) blue, hanging down. 300 ms fills it.
// - **The lower row** is each snapshot: its ping in green, or yellow when the server held it
//   back for the player's rate, 900 ms filling the row; a snapshot lost is a full red bar.
//
// When the connection stops answering, the screen says so and a plug blinks at the lower right,
// with the graph or without it. The memory is two rings a client feeds as frames are drawn and
// snapshots come (or do not).
//
// ge:summary Quake III Arena's lagometer: frame and snapshot rings laid out as bars on the field
// ge:keywords q3 lagometer lag-graph ping dropped-snapshot rate-delayed interpolate extrapolate
// ge:keywords q3_lagometer_layout q3_lag_frame q3_lag_snapshot connection-interrupted
// ge:skill ui shooter net
// ge:test tests/shooters_edge_q3_lagometer_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/q3/hud/q3_hud.hpp"

namespace shooters_edge::hud {

inline constexpr int kQ3LagKept = 128;     // samples a ring holds
inline constexpr int kQ3LagFrameMs = 300;  // fills the upper row
inline constexpr int kQ3LagPingMs = 900;   // fills the lower row
inline constexpr int kQ3LagLost = -1;      // a snapshot that never came

struct Q3LagMemory {
  std::array<int32_t, kQ3LagKept> frames{};     // ms past the newest snapshot (negative: short)
  std::array<int32_t, kQ3LagKept> snapshots{};  // ping in ms, or kQ3LagLost
  std::array<bool, kQ3LagKept> held_back{};     // the snapshot was delayed for the rate
  uint32_t frame_count = 0, snapshot_count = 0;
};

// A frame drawn `ahead` ms past the newest snapshot's time.
void q3_lag_frame(Q3LagMemory& m, int ahead);
// A snapshot come with `ping` ms (held back for the rate or not), or `kQ3LagLost`.
void q3_lag_snapshot(Q3LagMemory& m, int ping, bool held_back = false);

struct Q3LagInput {
  int time = 0;                // ms: the plug blinks on it
  bool graph = true;           // the graph is asked for, and the server is another machine
  int columns = 48;            // screen columns the graph's 48 units cover
  bool no_prediction = false;  // the client waits for the server: "snc" over the graph
  bool interrupted = false;    // the newest commands sent have had no answer
};

// The lagometer added to `out` in drawing order.
void q3_lagometer_layout(const Q3LagMemory& m, const Q3LagInput& in, std::vector<Q3HudOp>& out);

}  // namespace shooters_edge::hud
