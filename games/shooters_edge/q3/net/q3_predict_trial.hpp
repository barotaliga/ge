// QUAKE III ARENA'S PREDICTION, MEASURED: one client on a host (q3_host.hpp) over engine/net's
// simulated network under a condition preset. The server runs the game's move for every move
// it is sent; the client runs, strafes, turns and jumps by a script and draws its own player
// through `q3_predict_step` every 8 ms. Part way the server shoves the player sideways, which
// the client cannot know: the one miss the script means.
//
// WHAT IS HELD: every answer but the shove's equals its guess (`misses` is the shove's few and
// no more), the drawn player never falls behind as the unpredicted one does, and the events the
// move raised reach the client once each.
//
// ge:summary One Quake III Arena client predicting on a host over the simulated network, measured
// ge:keywords q3 prediction trial miss shove lag drawn events run_q3_predict_trial se-q3-predict
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace shooters_edge::net {

struct Q3PredictTrialOptions {
  std::string preset = "broadband";  // engine/net's conditions by name
  double seconds = 10;
  uint32_t seed = 1;
  bool predict = true;      // false: the client draws what the server sends
  double shove_s = 6;       // when the server shoves the player (below 0: never)
  float shove_speed = 300;  // units a second, sideways
  bool smooth = true;       // a miss drawn away over a few frames (false: at once)
};

struct Q3PredictTrialReport {
  bool ok = false;
  std::string error;
  int64_t answers = 0, misses = 0;
  float worst_miss = 0;             // units
  int64_t misses_before_shove = 0;  // must be 0
  int replayed_mean_x100 = 0;       // moves run past the snapshot a frame, mean, times 100
  // How far the drawn player is from where the server will put it for the newest move sent
  // (units): the mean and the most over the frames after the first second, the shove's 0.5 s
  // left out.
  double behind_mean = 0, behind_most = 0;
  int32_t events_server = 0;  // the events the server's move raised on the player
  int32_t events_heard = 0;   // those the client's prediction handed out
  int32_t jumps_server = 0, jumps_heard = 0;
  // A sample a drawn frame.
  std::vector<double> s, drawn_x, drawn_y, server_x, truth_x, truth_y, behind, correction;
  uint64_t digest = 0;
};

Q3PredictTrialReport run_q3_predict_trial(const Q3PredictTrialOptions& options);

}  // namespace shooters_edge::net
