// What a goal gives against how long it takes (goal_weigh.hpp).
//
// ge:summary Goals weighed by worth over way, openers by the goal behind their bar, goals left
// ge:keywords bot-goals goal-weight opener barred best-unreachable leave-goal goal_weigher
// ge:skill shooterbots bots
// ge:test tests/shooterbots_goal_weigh_test.cpp
#include "shooterbots/goal_weigh.hpp"

#include <algorithm>

namespace ge::shooterbots {

void GoalWeigher::leave(std::vector<Left>& list, int32_t id, float until) const {
  for (Left& l : list)
    if (l.id == id) {
      l.until = until;
      return;
    }
  if (rules_.most_left > 0 && static_cast<int32_t>(list.size()) >= rules_.most_left)
    list.erase(list.begin());
  list.push_back({id, until});
}

bool GoalWeigher::left(const std::vector<Left>& list, int32_t id, float now) {
  return std::any_of(list.begin(), list.end(),
                     [&](const Left& l) { return l.id == id && l.until > now; });
}

float GoalWeigher::weight(float worth, float seconds) const {
  if (worth <= 0) return 0;
  const float way = std::max(seconds, 0.0f);
  if (rules_.form == GoalForm::less_way)
    return std::max(worth - way * rules_.per_second, rules_.least);
  return worth / (way + rules_.settle);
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
    if (w > 0 && goal == held_.goal && opener == held_.opener)
      w = rules_.form == GoalForm::less_way ? w + rules_.hold : w * (1 + rules_.hold);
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
    } else {
      best.missed_worth = std::max(best.missed_worth, o.worth);
      if (w <= best.missed_weight) continue;
      best.missed = o.id;
      best.missed_weight = w;
    }
  }
  for (const GoalOpener& d : openers_) {
    if (opener_left(d.id, now)) continue;
    const float there = d.seconds + d.work;
    if (d.bar < 0) {
      take(-1, d.id, weight(std::max(d.worth, 0.0f) + d.share * best.missed_worth, there));
      continue;
    }
    take(-1, d.id, weight(d.worth, there));
    for (const GoalOffer& o : offers_)
      if (o.bar == d.bar && !goal_left(o.id, now))
        take(o.id, d.id, weight(d.share * o.worth + std::max(d.worth, 0.0f), there + o.past));
  }
  held_ = best;
  return best;
}

}  // namespace ge::shooterbots
