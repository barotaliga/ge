// WAYS THAT DO NOT WORK, remembered by a match's bots together (held_up.hpp watches one bot): a
// bot map promises a way over a rim, a leap to a ledge, that no bot of this game brings off.
//
// - **The places** (`BadWays`): the next place on the way of a bot held up too long is noted. Noted
//   once it may be the bot's own bad luck; noted `times` times it is to be barred for all, for as
//   long as `keep`. The game shuts and opens the ground, and says so when that leaves a bot no way
//   at all (`spare`): a bad way is better than none.
// - **A leap missed** (`LeapWatch`): a bot that leaps, falls and climbs back up is never held up,
// it
//   is on the move all the time. On its feet with a leap next it is remembered where from, where to
//   and how far it had left; on its feet somewhere else, with further to go than then, it missed.
//
// Places are the game's own numbers: a bot map's areas, a nav's nodes.
//
// ge:summary Ways bots fail at: noted by all, barred the second time, leaps missed told
// ge:keywords bad-way barred-place noted-area missed-leap jump-failed going-in-rounds
// ge:keywords bot-stuck shared-memory bad_ways leap-watch
// ge:skill shooterbots
// ge:test tests/shooterbots_bad_ways_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

struct BadWayRules {
  int32_t times = 2;  // noted so often a place is barred
  float keep = 90;    // seconds after it was last noted it is forgotten
};

class BadWays {
 public:
  explicit BadWays(const BadWayRules& rules = {}) : rules_(rules) {}

  // Notes `place`; true when it is to be barred from now on. One barred already stays as it is.
  bool note(int32_t place, float now);
  // Not barred after all: it was the only way. It counts as noted once.
  void spare(int32_t place);
  // The barred places whose time is up, for the game to open again; all that are due are forgotten.
  std::vector<int32_t> due(float now);
  [[nodiscard]] bool barred(int32_t place) const;
  // Every place forgotten; those that were barred are returned.
  std::vector<int32_t> forget();

 private:
  struct Place {
    int32_t place = 0, times = 0;
    float at = 0;
    bool barred = false;
  };
  Place* find(int32_t place);

  BadWayRules rules_;
  std::vector<Place> places_;
};

struct LeapSeen {
  bool on_feet = false;
  int32_t place = 0;    // where the bot is
  int32_t leap_to = 0;  // the next way is a leap to there (0: it is none)
  float left = -1;      // seconds of way left to the goal (below 0: not known)
  int32_t goal = 0;
};

class LeapWatch {
 public:
  explicit LeapWatch(float worse = 1) : worse_(worse) {}
  // Told each time the bot thinks; the place the leap it just missed was to, or 0.
  int32_t see(const LeapSeen& now);
  void forget() { to_ = 0; }

 private:
  float worse_;  // seconds further to go than before the leap
  int32_t from_ = 0, to_ = 0, goal_ = 0;
  float left_ = 0;
};

}  // namespace ge::shooterbots
