// Goals weighed by worth and way (goal_weigh.hpp).
//
// ge:summary Goals weighed by worth over way, openers by the goal behind their bar, goals left
// ge:keywords bot-goals goal-weight opener barred best-unreachable leave-goal goal_weigher
// ge:skill shooterbots bots
// ge:test tests/shooterbots_goal_weigh_test.cpp
#include "shooterbots/goal_weigh.hpp"

#include <algorithm>

namespace ge::shooterbots {

void GoalWeigher::leave(std::vector<Left>& list, int32_t id, float until) {
  for (Left& l : list)
    if (l.id == id) {
      l.until = until;
      return;
    }
  list.push_back({id, until});
}

bool GoalWeigher::left(const std::vector<Left>& list, int32_t id, float now) {
  return std::any_of(list.begin(), list.end(),
                     [&](const Left& l) { return l.id == id && l.until > now; });
}

float GoalWeigher::weight(float worth, float seconds) const {
  return worth <= 0 ? 0 : worth / (std::max(seconds, 0.0f) + rules_.settle);
}

void GoalWeigher::begin() {
  offers_.clear();
  openers_.clear();
}

void GoalWeigher::forget() {
  begin();
  left_goals_.clear();
  left_openers_.clear();
  held_ = {};
}

GoalChoice GoalWeigher::choose(float now) {
  for (std::vector<Left>* list : {&left_goals_, &left_openers_})
    std::erase_if(*list, [&](const Left& l) { return l.until <= now; });
  GoalChoice best;
  const auto take = [&](int32_t goal, int32_t opener, float w) {
    if (w > 0 && goal == held_.goal && opener == held_.opener) w *= 1 + rules_.hold;
    if (w <= best.weight) return;
    best.goal = goal;
    best.opener = opener;
    best.weight = w;
  };
  for (const GoalOffer& o : offers_) {
    if (goal_left(o.id, now)) continue;
    const float w = weight(o.worth, o.seconds);
    if (o.bar < 0) {
      take(o.id, -1, w);
    } else if (w > best.missed_weight) {
      best.missed = o.id;
      best.missed_weight = w;
    }
  }
  for (const GoalOpener& d : openers_) {
    if (opener_left(d.id, now)) continue;
    const float there = d.seconds + d.work;
    take(-1, d.id, weight(d.worth, there));
    for (const GoalOffer& o : offers_)
      if (o.bar == d.bar && !goal_left(o.id, now))
        take(o.id, d.id, weight(o.worth + std::max(d.worth, 0.0f), there + o.past));
  }
  held_ = best;
  return best;
}

}  // namespace ge::shooterbots
