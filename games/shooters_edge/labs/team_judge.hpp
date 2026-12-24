// A CHANGE TO A BOT, JUDGED (`se-team --judge=+feature`, `make bot-judge`): the matches a change
// is decided by and one table that answers it. Four kinds of match on every seed and map: nobody
// with the change, everybody with it, red alone and blue alone. The first two say what the change
// does to the game (frags, deaths, the key items left lying, the hand against people's); the last
// two are the head to head. A change not yet a feature of its own is judged under `trial`.
//
// ge:summary The se-team lab's judge: one bot change before and after, and head to head, by map
// ge:keywords lab se-team judge before after head-to-head bot-judge change verdict standard-error
// ge:keywords compare feature trial frags deaths items humanness
// ge:skill bots labs
// ge:test tests/shooters_edge_team_judge_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "lab/lab.hpp"

namespace shooters_edge::labs::se_team {

inline constexpr double kSure = 2;  // standard errors past which an edge is no luck

// The head to head over the seeds: the frags a match the side with the change is ahead by, both
// colours counted (so a map that favours red cancels out), and the mean's standard error.
struct Edge {
  double mean = 0, error = 0;
};
// `red[k]` is red less blue on seed k with red alone changed, `blue[k]` with blue alone.
inline Edge edge_of(const std::vector<double>& red, const std::vector<double>& blue) {
  Edge e;
  const size_t n = std::min(red.size(), blue.size());
  if (n == 0) return e;
  std::vector<double> each(n);
  for (size_t k = 0; k < n; k++) {
    each[k] = (red[k] - blue[k]) / 2;
    e.mean += each[k] / static_cast<double>(n);
  }
  double off = 0;
  for (const double v : each) off += (v - e.mean) * (v - e.mean);
  if (n > 1) e.error = std::sqrt(off / static_cast<double>(n - 1) / static_cast<double>(n));
  return e;
}

// What an edge says: "better" or "worse" past two standard errors, "luck" within them.
inline const char* verdict_of(const Edge& e) {
  if (e.error <= 0 || std::fabs(e.mean) < kSure * e.error) return "luck";
  return e.mean > 0 ? "better" : "worse";
}

// Judges `--judge` over `--seeds` (1-6 when empty) on every map of `--map` (comma separated).
void run_judge(ge::lab::Lab& lab, void (*run)(ge::lab::Lab&));

}  // namespace shooters_edge::labs::se_team
