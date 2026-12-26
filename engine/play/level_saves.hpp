// THE SAVES A LEVEL IS PLAYED WITH: which moments are kept, which one a run goes on from, and which
// are given up (level_run.hpp plays the level; it owns one of these).
//
// WHEN ONE IS KEPT (`due`): nothing has threatened him for `quiet_s`, he stands safely, and enough
// of the level's time has gone by since the last save or return, more of it when he is hurt. Below
// `low` health none is kept at all: a save made while dying only repeats the death.
//
// WHICH ONE IS GONE BACK TO (`after_death`): the newest, until it has been tried `tries` times.
// Then it is given up with the ones just before it, further back each time that happens, since a
// moment that cannot be survived was usually lost some while earlier. Getting further into the
// level than any save before forgives all of that. A goal that never gets done (`before_goal`)
// gives up every save made since it began.
//
// THE FIRST SAVE STAYS, whatever is given up, so there is always something to go on from.
//
// HOW MANY: at most `most`. Over that, the one whose neighbours lie closest together in the level's
// time goes, never the first nor one of the `latest`: a long level keeps a coarse row of old
// moments and a fine row of new ones.
//
// ge:summary The saves of a level played through: when to keep, which to return to, which to drop
// ge:keywords level save saves shelf policy quiet retry tries give-up return death stuck thin
// ge:keywords checkpoint level_saves save_shelf save_rules after_death before_goal due
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace ge::play {

struct SaveRules {
  double quiet_s = 1.5;  // no threat for this long
  double every_s = 10;   // since the last save or return
  double low = 0.3;      // health (a share of whole) below which none is kept
  double hurt = 0.5;     // below this, only every `hurt_every_s`
  double hurt_every_s = 60;
  int tries = 4;         // returns to one save before it is given up
  int back = 2;          // saves given up at once from the second time on (one the first time)
  int harder_every = 8;  // and one more for each this many times
  size_t most = 32;      // saves held at once
  size_t latest = 8;     // of which the newest this many are never thinned
};

// What a game hands over to be set back to later: its level, its players and whatever of its bot
// must go back with them. What the bot has learnt of the ground may stay outside.
struct Kept {
  virtual ~Kept() = default;
};

struct LevelSave {
  std::shared_ptr<const Kept> state;
  double at_s = 0;  // the level's clock when it was made
  int goal = 0;
  double goal_entered_s = 0;   // when the goal under way came up, on the same clock
  double goal_began_s = 0;     // since when it has had no progress
  double goal_progress = 0;    // the best progress towards it so far
  std::array<double, 3> at{};  // where he stood
  int tries = 0;               // times returned to
};

class SaveShelf {
 public:
  explicit SaveShelf(const SaveRules& rules) : rules_(rules) {}

  // Whether a save is due: `quiet_s` since the last threat, `since_s` since the last save or
  // return, `health` a share of whole. The first is always due.
  bool due(double quiet_s, double since_s, double health) const;
  void put(LevelSave save);

  // The save to go on from after a death, its `tries` raised; null when none is held.
  LevelSave* after_death();
  // The same after a goal that came up at `goal_entered_s` was never done.
  LevelSave* before_goal(double goal_entered_s);
  // The newest is unreadable: dropped (the first too). False when none is left.
  bool drop_newest();

  const std::vector<LevelSave>& held() const { return saves_; }
  int given_up() const { return given_up_; }

 private:
  LevelSave* newest();
  SaveRules rules_;
  std::vector<LevelSave> saves_;  // oldest first
  int furthest_goal_ = -1;        // of any save made
  int lost_moments_ = 0;          // times a save was given up since he last got further
  int given_up_ = 0;              // saves dropped by deaths and stuck goals
};

}  // namespace ge::play
