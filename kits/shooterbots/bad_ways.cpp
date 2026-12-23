// Ways that do not work (bad_ways.hpp).
//
// ge:summary Ways bots fail at: the noted places and the leaps missed
// ge:keywords bad-way barred-place missed-leap going-in-rounds
// ge:skill shooterbots
// ge:test tests/shooterbots_bad_ways_test.cpp
#include "shooterbots/bad_ways.hpp"

#include <algorithm>

namespace ge::shooterbots {

BadWays::Place* BadWays::find(int32_t place) {
  const auto it = std::find_if(places_.begin(), places_.end(),
                               [&](const Place& p) { return p.place == place; });
  return it == places_.end() ? nullptr : &*it;
}

bool BadWays::note(int32_t place, float now) {
  Place* p = find(place);
  if (p == nullptr) {
    places_.push_back({place, 0, now, false});
    p = &places_.back();
  }
  if (p->barred) return false;
  ++p->times;
  p->at = now;
  p->barred = p->times >= rules_.times;
  return p->barred;
}

void BadWays::spare(int32_t place) {
  Place* p = find(place);
  if (p == nullptr) return;
  p->barred = false;
  p->times = 1;
}

std::vector<int32_t> BadWays::due(float now) {
  std::vector<int32_t> open;
  std::erase_if(places_, [&](const Place& p) {
    if (now - p.at < rules_.keep) return false;
    if (p.barred) open.push_back(p.place);
    return true;
  });
  return open;
}

bool BadWays::barred(int32_t place) const {
  return std::any_of(places_.begin(), places_.end(),
                     [&](const Place& p) { return p.place == place && p.barred; });
}

std::vector<int32_t> BadWays::forget() {
  std::vector<int32_t> open;
  for (const Place& p : places_)
    if (p.barred) open.push_back(p.place);
  places_.clear();
  return open;
}

int32_t LeapWatch::see(const LeapSeen& now) {
  if (!now.on_feet) return 0;
  int32_t missed = 0;
  if (to_ != 0) {
    if (now.place == from_ && now.leap_to == to_ && now.goal == goal_) return 0;  // not yet leapt
    if (now.place != from_ && now.place != to_ && now.goal == goal_ && now.left >= 0 &&
        now.left > left_ + worse_)
      missed = to_;
    if (now.place != from_) to_ = 0;
  }
  if (now.leap_to != 0 && now.left >= 0) {
    from_ = now.place;
    to_ = now.leap_to;
    goal_ = now.goal;
    left_ = now.left;
  }
  return missed;
}

}  // namespace ge::shooterbots
