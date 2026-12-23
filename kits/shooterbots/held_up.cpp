// A bot under way, watched (held_up.hpp).
//
// ge:summary A bot held up: its feet tried, then another way, then another goal; rounds told
// ge:keywords bot-stuck held-up unstick going-in-rounds no-progress another-way goal-timeout held_up
// ge:skill shooterbots bots
// ge:test tests/shooterbots_held_up_test.cpp
#include "shooterbots/held_up.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::shooterbots {

const char* held_do_name(HeldDo d) {
  constexpr const char* kNames[] = {"goes on", "tries its feet", "tries another way",
                                    "tries another goal"};
  return kNames[static_cast<size_t>(d)];
}

void HeldUp::begin(float now, int32_t goal, Vec3f at, float left) {
  goal_ = goal;
  began_ = gained_ = nearer_ = now;
  expected_ = std::max(left, 0.0f);
  from_ = at;
  least_ = left;
  feet_ = ways_ = 0;
}

HeldStep HeldUp::other_way(float now, Vec3f at, bool rounds) {
  HeldStep step;
  step.rounds = rounds;
  if (ways_ >= rules_.ways) {
    step.what = HeldDo::another_goal;
    goal_ = -1;
    return step;
  }
  ++ways_;
  feet_ = 0;
  step.what = HeldDo::another_way;
  // The new way may be longer: it is measured from here, and has its own time to gain ground.
  from_ = at;
  least_ = -1;
  nearer_ = now;
  gained_ = now + rules_.another - rules_.held;
  return step;
}

HeldStep HeldUp::see(float now, int32_t goal, Vec3f at, float left, bool waits) {
  if (goal != goal_) {
    begin(now, goal, at, left);
    seen_ = now;
    return {};
  }
  if (waits) {  // these clocks stand; the goal's own runs on
    const float stood = now - seen_;
    gained_ += stood;
    nearer_ += stood;
  }
  seen_ = now;
  if (now - began_ > std::max(rules_.longest, rules_.stretch * expected_)) {
    HeldStep step;
    step.what = HeldDo::another_goal;
    step.too_long = true;
    goal_ = -1;
    return step;
  }
  if (left >= 0 && (least_ < 0 || left <= least_ - rules_.nearer)) {
    // The first word on a new way is no ground gained yet.
    if (least_ >= 0) ways_ = 0;
    least_ = left;
    nearer_ = now;
  }
  if (length(at - from_) >= rules_.gained) {
    from_ = at;
    gained_ = std::max(gained_, now);
    feet_ = 0;
  }
  if (waits) return {};
  if (rules_.give_up > 0 && now - gained_ >= rules_.give_up) {
    HeldStep step;
    step.what = HeldDo::another_goal;
    step.bar_way = true;
    step.stood = now - gained_;
    goal_ = -1;
    return step;
  }
  if (rules_.rounds > 0 && left >= 0 && now - nearer_ > rules_.rounds)
    return other_way(now, at, true);
  HeldStep step;
  step.stood = std::max(now - gained_, 0.0f);
  if (step.stood < rules_.held) return step;
  if (feet_ == 0 || now - try_ >= rules_.each) {
    if (feet_ >= rules_.tries) return other_way(now, at, false);
    ++feet_;
    try_ = now;
  }
  step.what = HeldDo::feet;
  step.side = feet_ % 2 != 0 ? 1 : -1;
  step.hop = feet_ > 1;
  return step;
}

}  // namespace ge::shooterbots
