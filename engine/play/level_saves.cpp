// The shelf's definitions: due, the thinning, the return after a death and past a goal never done.
//
// ge:summary The level saves' definitions: when one is due, the thinning, the way back
// ge:keywords level save shelf due thin return give-up
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#include "play/level_saves.hpp"

#include <algorithm>
#include <utility>

namespace ge::play {

bool SaveShelf::due(double quiet_s, double since_s, double health) const {
  if (saves_.empty()) return true;
  if (health < rules_.low) return false;
  const double spacing = health < rules_.hurt ? rules_.hurt_every_s : rules_.every_s;
  return since_s >= spacing && quiet_s >= rules_.quiet_s;
}

void SaveShelf::put(LevelSave save) {
  if (save.goal > furthest_goal_) {
    furthest_goal_ = save.goal;
    lost_moments_ = 0;
  }
  saves_.push_back(std::move(save));
  if (saves_.size() <= std::max<size_t>(rules_.most, 2)) return;
  // One too many: the one that leaves the smallest hole, the oldest of equals.
  const size_t end = saves_.size() - std::clamp<size_t>(rules_.latest, 1, saves_.size() - 2);
  size_t gone = 1;
  double smallest = saves_[2].at_s - saves_[0].at_s;
  for (size_t i = 2; i < end; i++) {
    const double hole = saves_[i + 1].at_s - saves_[i - 1].at_s;
    if (hole < smallest) {
      smallest = hole;
      gone = i;
    }
  }
  saves_.erase(saves_.begin() + static_cast<std::ptrdiff_t>(gone));
}

LevelSave* SaveShelf::newest() {
  if (saves_.empty()) return nullptr;
  saves_.back().tries++;
  return &saves_.back();
}

LevelSave* SaveShelf::after_death() {
  size_t left = saves_.size();
  if (left > 1 && saves_.back().tries >= rules_.tries) {
    int drop = lost_moments_ == 0 ? 1 : rules_.back;
    if (rules_.harder_every > 0) drop += lost_moments_ / rules_.harder_every;
    lost_moments_++;
    // The moments asked for, then any before them that is itself used up.
    while (left > 1 && (drop > 0 || saves_[left - 1].tries >= rules_.tries)) {
      left--;
      drop--;
    }
  }
  given_up_ += static_cast<int>(saves_.size() - left);
  saves_.resize(left);
  return newest();
}

LevelSave* SaveShelf::before_goal(double goal_entered_s) {
  while (saves_.size() > 1 && saves_.back().at_s > goal_entered_s) {
    saves_.pop_back();
    given_up_++;
  }
  return newest();
}

bool SaveShelf::drop_newest() {
  if (!saves_.empty()) saves_.pop_back();
  return !saves_.empty();
}

}  // namespace ge::play
