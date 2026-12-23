// WHAT A GOAL GIVES AGAINST HOW LONG IT TAKES, and what opens a way weighed by what lies behind it.
//
// Each time a bot chooses, the game offers it everything it could go for (`GoalWeigher::offer`):
// what it is worth and how long the way takes, or that something bars the way. Then what it could
// do about the bars (`opener`): the wall it can clear, the lever that lifts the gate, the gun to
// take that holds the yard. `choose` says which to do.
//
// - **The weight** is the worth by the time: worth / (seconds + `settle`), `settle` keeping a thing
//   at the bot's feet from outweighing everything; or, for a game whose deeds have an order
//   (`GoalForm::less_way`), the worth less so many points a second of the way.
// - **The best there is no way to** (`GoalChoice::missed`) is remembered with each choice: the
//   heaviest barred goal, weighed as if it were open. An opener is worth what lies behind ITS bar
//   and no more: the behind goal's worth over the way to the opener, the work and the way on from
//   there. So a wall with nothing behind is left standing, and a goal further round but open wins
//   over a gate that takes too long. An opener whose bar the game cannot name (`bar` -1) is worth
//   a share of the worthiest barred goal, however long the way on from there.
// - **A goal held** keeps a share more (`hold`), so two goals about as good do not take turns.
// - **A goal left alone** (`leave_until`): one gone for too long, or found barred, is not chosen
//   until its time is up, nor does it lend its worth to an opener.
//
// Nothing here is a shooter's own but the kit it lives in: goals, bars and openers are the game's
// numbers.
//
// ge:summary What a goal gives against the time to it; what clears a wall is worth the goal behind it
// ge:keywords bot-goals goal-weight worth travel-time opener barred best-unreachable lever
// ge:keywords clear-wall mounted-gun leave-goal goal-hysteresis goal_weigher
// ge:skill shooterbots bots
// ge:test tests/shooterbots_goal_weigh_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

// How a goal's worth and the seconds to it make a weight.
enum class GoalForm : uint8_t {
  over_way,  // the worth by the time: a lesser thing close by wins
  less_way,  // the worth less the time: the order of worths holds unless the way is very long
};

struct GoalRules {
  GoalForm form = GoalForm::over_way;
  float settle = 3;       // seconds added to every way
  float hold = 0.25f;     // the share more the goal held weighs (less_way: so many points more)
  float per_second = 5;   // less_way: points a second of the way costs
  float least = 1;        // less_way: what a goal with a way weighs at the least
  int32_t most_left = 0;  // goals, and openers, left alone at once: the oldest makes room (0: any)
};

struct GoalOffer {
  int32_t id = 0;     // the game's number for it, 0 or more
  float worth = 0;    // 0 or less: not wanted
  float seconds = 0;  // the way there; barred: the way as if it were open
  int32_t bar = -1;   // what bars the way (the game's number), or -1: open
  float past = 0;     // barred: the part of the way that lies past the bar
};

struct GoalOpener {
  int32_t id = 0;     // the game's number for doing it, 0 or more
  int32_t bar = 0;    // the bar it takes away; -1: not known which, so the worthiest barred goal's
  float seconds = 0;  // the way to where it is done
  float work = 0;     // and how long the doing takes
  float worth = 0;    // of itself, whatever lies behind
  float share = 1;    // of the worth behind that it is given
};

struct GoalChoice {
  int32_t goal = -1;    // the goal to go for, or the one behind the opener; -1: nothing
  int32_t opener = -1;  // the opener to go for first, or -1
  float weight = 0;
  int32_t missed = -1;  // the best goal there is no way to, -1: none
  float missed_weight = 0;
  float missed_worth = 0;  // the greatest worth among those there is no way to
  explicit operator bool() const { return goal >= 0 || opener >= 0; }
};

class GoalWeigher {
 public:
  explicit GoalWeigher(GoalRules rules = {}) : rules_(rules) {}

  void begin();  // a new choice: the offers and openers of the last are gone
  void offer(const GoalOffer& o) { offers_.push_back(o); }
  void opener(const GoalOpener& o) { openers_.push_back(o); }
  // The heaviest at `now`, held as the last. An opener carries on only while its bar stands: the
  // goal behind it is then open and wins by itself.
  GoalChoice choose(float now);

  // Not chosen again until `until` (goals and openers each by their own numbers).
  void leave_goal(int32_t id, float until) { leave(left_goals_, id, until); }
  void leave_opener(int32_t id, float until) { leave(left_openers_, id, until); }
  [[nodiscard]] bool goal_left(int32_t id, float now) const { return left(left_goals_, id, now); }
  [[nodiscard]] bool opener_left(int32_t id, float now) const {
    return left(left_openers_, id, now);
  }

  [[nodiscard]] const GoalChoice& held() const { return held_; }
  void let_go() { held_ = {}; }
  void forget();  // all of it: a new life, a new map

 private:
  struct Left {
    int32_t id = 0;
    float until = 0;
  };
  void leave(std::vector<Left>& list, int32_t id, float until) const;
  static bool left(const std::vector<Left>& list, int32_t id, float now);
  [[nodiscard]] float weight(float worth, float seconds) const;

  GoalRules rules_;
  std::vector<GoalOffer> offers_;
  std::vector<GoalOpener> openers_;
  std::vector<Left> left_goals_, left_openers_;
  GoalChoice held_;
};

}  // namespace ge::shooterbots
