// The level run's loop: a beat, how things stand, then an end, a return or a save.
//
// ge:summary The level run's definitions: the loop, the returns, the goal's clock, the reasons
// ge:keywords level run loop return stuck goal clock deaths spots reason
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#include "play/level_run.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <optional>
#include <tuple>
#include <utility>

#include "core/num_text.hpp"

namespace ge::play {

namespace {

// Beats the level's clock may stand still for (a pause, a slow start) before the run is given up.
constexpr int64_t kFrozenBeats = 20000;
// How wide a place is when deaths are gathered for a reason.
constexpr double kDeathCell = 128;

std::string place(const std::array<double, 3>& at) {
  return core::num::to_fixed(at[0], 0) + " " + core::num::to_fixed(at[1], 0) + " " +
         core::num::to_fixed(at[2], 0);
}

class Player {
 public:
  Player(LevelGame& game, const LevelRules& rules)
      : game_(game), rules_(rules), shelf_(rules.saves) {
    out_.whole = rules.whole && rules.start == nullptr;
  }

  LevelResult play() {
    if (rules_.start != nullptr) {
      std::string error;
      if (!game_.start_at(*rules_.start, error))
        return finish(LevelEnd::fault, "the run cannot begin there: " + error);
    }
    now_ = game_.standing();
    enter_goal();
    last_threat_s_ = now_.level_s - rules_.saves.quiet_s;
    if (auto done = judge()) return *std::move(done);
    for (;;) {
      const double before_s = now_.level_s;
      game_.beat();
      now_ = game_.standing();
      out_.beats++;
      game_.trail(trail_);
      const double dt = now_.level_s - before_s;
      out_.played_s += std::max(dt, 0.0);
      still_ = dt > 0 ? 0 : still_ + 1;
      if (now_.held) {
        goal_began_s_ += dt;
        gained_played_s_ += std::max(dt, 0.0);
      }
      if (auto done = judge()) return *std::move(done);
    }
  }

 private:
  // What the moment asks for: an end (returned), a way back, or a save.
  std::optional<LevelResult> judge() {
    if (now_.left) return finish(LevelEnd::left, "");
    if (!now_.fault.empty()) {
      return finish(LevelEnd::fault, now_.fault + "; next: correct entry " + named(now_.goal) +
                                         " of the list the bot works through");
    }
    if (still_ > kFrozenBeats) {
      return finish(LevelEnd::frozen, "the level's clock stood still at " +
                                          core::num::to_fixed(now_.level_s, 1) +
                                          " s; next: see what pauses the game under the run");
    }
    if (!now_.alive || now_.lost) {
      out_.deaths.push_back({now_.goal, now_.level_s, now_.at});
      return played_out() ? stuck() : go_back(shelf_.after_death());
    }
    if (now_.level_s > rules_.most_s) {
      return finish(LevelEnd::no_time, "still at goal " + named(now_.goal) + " after " +
                                           core::num::to_fixed(rules_.most_s, 0) +
                                           " s of the level; next: see which goals took long "
                                           "(the marks), or raise the limit for a long level");
    }
    if (now_.goal != goal_) {
      enter_goal();
    } else if (now_.progress > progress_) {
      progress_ = now_.progress;
      goal_began_s_ = now_.level_s;
    }
    if (goal_ == furthest_ && progress_ > gained_) gain();
    if (now_.level_s - goal_began_s_ > rules_.goal_s || played_out()) return stuck();
    consider_save();
    return std::nullopt;
  }

  // Further than the run has ever been.
  void gain() {
    gained_ = progress_;
    gained_played_s_ = out_.played_s;
  }

  bool played_out() const {
    return rules_.goal_played_s > 0 && out_.played_s - gained_played_s_ > rules_.goal_played_s;
  }

  // Back to before the goal began, or the end of the run.
  std::optional<LevelResult> stuck() {
    out_.stuck++;
    gained_played_s_ = out_.played_s;  // the next try has its own time
    if (out_.stuck <= rules_.most_stuck) return go_back(shelf_.before_goal(goal_entered_s_));
    out_.reach = game_.reach();
    std::string shut;
    for (const Barrier& b : barriers(out_.reach)) {
      shut += "; " + b.name + " shuts off " + std::to_string(b.places) +
              (b.opened_by.empty() ? ", opened by nothing in reach" : ", opened by " + b.opened_by);
    }
    return finish(LevelEnd::stuck,
                  "goal " + named(goal_) + " was never done, last from " + place(now_.at) +
                      worst() + shut +
                      "; next: put what opens the way before it in the plan, or watch the bot "
                      "there when nothing is shut");
  }

  void enter_goal() {
    goal_ = now_.goal;
    goal_began_s_ = goal_entered_s_ = now_.level_s;
    progress_ = now_.progress;
    if (goal_ <= furthest_) return;
    furthest_ = goal_;
    gain();
    out_.marks.push_back({goal_, now_.level_s, trail_.value()});
  }

  void consider_save() {
    if (now_.threatened) last_threat_s_ = now_.level_s;
    if (!now_.safe) return;
    if (!shelf_.due(now_.level_s - last_threat_s_, now_.level_s - rested_s_, now_.health)) return;
    auto state = game_.keep();
    if (!state) return;
    LevelSave save;
    save.state = std::move(state);
    save.at_s = now_.level_s;
    save.goal = goal_;
    save.goal_began_s = goal_began_s_;
    save.goal_entered_s = goal_entered_s_;
    save.goal_progress = progress_;
    save.at = now_.at;
    shelf_.put(std::move(save));
    rested_s_ = now_.level_s;
    out_.saves++;
    out_.saved_at.push_back(now_.at);
  }

  std::optional<LevelResult> go_back(LevelSave* to) {
    if (out_.returns >= rules_.most_returns) {
      return finish(LevelEnd::no_returns, "went back " + std::to_string(out_.returns) +
                                              " times and did not get through" + worst() +
                                              "; next: watch the bot there, then change how it "
                                              "fights or how the plan has it arrive");
    }
    while (to != nullptr && !game_.go_back(*to->state, rules_.wait_s * to->tries))
      to = shelf_.drop_newest() ? shelf_.after_death() : nullptr;
    if (to == nullptr) {
      return finish(LevelEnd::no_save,
                    "nothing left to go back to" + worst() +
                        "; next: make sure the game can be kept at the level's start and that "
                        "what it keeps can be set back");
    }
    out_.returns++;
    now_ = game_.standing();
    goal_ = to->goal;
    goal_began_s_ =
        to->goal_began_s + rules_.wait_s * to->tries;  // the wait is not his to answer for
    goal_entered_s_ = to->goal_entered_s;
    progress_ = to->goal_progress;
    rested_s_ = last_threat_s_ = to->at_s;
    still_ = 0;
    return std::nullopt;
  }

  LevelResult finish(LevelEnd end, std::string why) {
    out_.end = end;
    out_.why = std::move(why);
    out_.level_s = now_.level_s;
    out_.goal = now_.goal;
    out_.goals = now_.goals;
    out_.health = now_.health;
    out_.trail = trail_.value();
    out_.given_up = shelf_.given_up();
    return std::move(out_);
  }

  std::string named(int goal) const {
    const std::string name = game_.goal_name(goal);
    return std::to_string(goal) + (name.empty() ? "" : " (" + name + ")");
  }

  std::string worst() const {
    const std::vector<DeathSpot> spots = death_spots(out_.deaths, kDeathCell);
    if (spots.empty()) return "";
    return ": " + std::to_string(spots[0].deaths) + " of " + std::to_string(out_.deaths.size()) +
           " deaths at goal " + named(spots[0].goal) + ", near " + place(spots[0].at);
  }

  LevelGame& game_;
  const LevelRules& rules_;
  SaveShelf shelf_;
  LevelResult out_;
  Trail trail_;
  Standing now_;
  int goal_ = 0;
  int furthest_ = -1;
  double goal_entered_s_ = 0;  // when it came under way
  double goal_began_s_ = 0;    // the start of its patience: later, after progress or a scene
  double progress_ = 0;
  double gained_ = 0;           // the most progress ever at the furthest goal
  double gained_played_s_ = 0;  // what had been played when that was gained
  double rested_s_ = 0;         // the last save or return
  double last_threat_s_ = 0;
  int64_t still_ = 0;  // beats since the level's clock last moved
};

}  // namespace

void Trail::add(uint64_t bits) {
  for (int shift = 0; shift < 64; shift += 8) {
    hash_ ^= (bits >> shift) & 0xffu;
    hash_ *= 0x100000001b3ull;
  }
}

void Trail::add(float v) { add(uint64_t{std::bit_cast<uint32_t>(v)}); }
void Trail::add(double v) { add(std::bit_cast<uint64_t>(v)); }

std::string LevelGame::goal_name(int) const { return {}; }

bool LevelGame::start_at(const LevelStart&, std::string& error) {
  error = "this game begins a level only at its start";
  return false;
}

Reach LevelGame::reach() const { return {}; }

const char* level_end_name(LevelEnd end) {
  switch (end) {
    case LevelEnd::left:
      return "left";
    case LevelEnd::no_time:
      return "no-time";
    case LevelEnd::no_returns:
      return "no-returns";
    case LevelEnd::stuck:
      return "stuck";
    case LevelEnd::fault:
      return "fault";
    case LevelEnd::no_save:
      return "no-save";
    case LevelEnd::frozen:
      return "frozen";
  }
  return "?";
}

LevelResult play_level(LevelGame& game, const LevelRules& rules) {
  return Player(game, rules).play();
}

std::vector<DeathSpot> death_spots(const std::vector<LevelDeath>& deaths, double cell) {
  std::map<std::tuple<int, double, double, double>, DeathSpot> squares;
  for (const LevelDeath& d : deaths) {
    DeathSpot& s = squares[{d.goal, std::floor(d.at[0] / cell), std::floor(d.at[1] / cell),
                            std::floor(d.at[2] / cell)}];
    s.goal = d.goal;
    s.deaths++;
    for (size_t k = 0; k < 3; k++) s.at[k] += d.at[k];
  }
  std::vector<DeathSpot> out;
  for (auto& [square, s] : squares) {
    for (double& v : s.at) v /= s.deaths;
    out.push_back(s);
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const DeathSpot& a, const DeathSpot& b) { return a.deaths > b.deaths; });
  return out;
}

}  // namespace ge::play
