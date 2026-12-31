// THE PACE OF WHAT MOVES IN A RECORDING, EVENED OUT. A recording's frames say where everything
// stood, but not always when: a player's place moves on when his own commands reach the server
// (none, one or three between two frames of a client's recording), and a rocket's by the server's
// clock while the frame is stamped by the client's. Drawn straight between such frames
// (demo_lerp.hpp) he races and stands by turns, though every place is right.
//
// ALONG THE WAY HE WENT: the way over the plan stays the one the frames give, corner for corner;
// only how far along it a picture stands is evened out. The distance gone by a moment is the mean
// of the distances gone round it, the nearest counting most (a triangle, `reach` seconds each way),
// so an even run stays where it was, and nobody is led off a ledge or through a wall. The height (a
// lift, a fall, stairs) and the turn are evened over the same reach by themselves.
//
// AS MUCH AS IS NEEDED, NEVER ACROSS A BREAK. The reach follows how uneven the frames round the
// moment are (each frame's distance from the line through its neighbours, as time at the pace he
// goes): a recording that already moves evenly has none and is drawn as it is. It never passes
// `kPaceMost`, nor the ends of the thing's unbroken stretch: a spawn, a death, a teleport, a
// rocket's launch and its hit are exactly where and when they were.
//
// It takes the frames round the picture, `kPaceLook` seconds each way: the ones to come are read
// ahead (timedemo.hpp's `demo_peek`); where there are none (a broadcast's newest frame) the reach
// shrinks to what is there.
//
// ge:summary A recording's uneven movement evened out: each thing's pace along the way it went
// ge:keywords demo_lerp pace even uneven smooth stutter judder jitter qwd client-recording rocket
// ge:keywords pace_shift pace_push arc-length kernel read-ahead window reach
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_pace_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

inline constexpr double kPaceMost = 0.06;      // the furthest a moment is evened over, s each way
inline constexpr double kPaceLook = 0.1;       // the frames that say how uneven it is, s each way
inline constexpr double kPaceEven = 0.0005;    // frames this far off an even pace are even, s
inline constexpr double kPaceGain = 30;        // the reach a second of unevenness past that asks
inline constexpr double kPaceLeastSpeed = 40;  // a thing slower than this counts as this fast, u/s

// One thing in one frame.
struct PaceSpot {
  sh::Vec3f at, angles;  // units, degrees
  uint32_t moves = 0;    // the frames of its stretch so far it moved or turned in
  bool here = false;
  bool joined = false;  // moved here from the frame before (false: its stretch starts here)
};

struct PaceFrame {
  double time = 0;  // on the playback's clock, s
  std::vector<PaceSpot> spots;
};

// The frames round the picture, oldest first, their times never running back.
struct DemoPace {
  std::deque<PaceFrame> frames;
  std::vector<PaceFrame> spare;  // let go, their vectors used again
  // Frames this far apart or more on the mean are not evened (they are drawn on the curve, and
  // the unevenness of so few frames is mostly the player's own), s.
  double sparse = 0.02;
};

void pace_clear(DemoPace& p);
// The frames later than `time` let go (they are not what came).
void pace_drop_after(DemoPace& p, double time);
// The frames no picture from `time` on needs let go.
void pace_trim(DemoPace& p, double time);
// A new newest frame of `spots` spots, none of them here: the caller fills them (`pace_put`).
void pace_push(DemoPace& p, double time, size_t spots);
// Spot `n` of the newest frame; `joined` when it moved there from the frame before.
void pace_put(DemoPace& p, size_t n, const sh::Vec3f& at, const sh::Vec3f& angles, bool joined);

// How far from the straight line between its two frames spot `n` stands at `time`, evened out.
struct PaceShift {
  sh::Vec3f at, angles;
  double reach = 0;  // s each way (0: left as it is)
};
PaceShift pace_shift(const DemoPace& p, size_t n, double time);

}  // namespace shooters_edge::client
