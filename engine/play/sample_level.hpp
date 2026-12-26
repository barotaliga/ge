// A SMALL LEVEL ONE CAN DIE IN, drawn in letters: what the level run (level_run.hpp) is tried on
// without any game's data, and the shortest example of a `LevelGame`.
//
//   #  wall           .  floor          S  where he starts     E  the way out
//   a  a switch       A  the door it opens (any letter from a to d)
//   f  a flame vent, burning part of the time          g  a guard        m  a medkit
//
// A square is kSquare wide and the level moves in tenths of a second. The bot walks the shortest
// way to its goal, stops to shoot at a guard it sees, looks for a medkit when hurt, and sometimes
// runs over a vent without looking. Guards hit harder and more often with the skill. All of it is
// a pure function of the map, the plan, the skill and the seed. One die is thrown every beat
// whether it is needed or not, so waiting a moment changes how a fight falls out.
//
// ge:summary A small level in letters: switches, doors, vents, guards, and a bot that plays it
// ge:keywords sample level letters grid switch door vent guard medkit bot fixture level_game
// ge:keywords sample_level sample_level_map
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "play/level_run.hpp"

namespace ge::play {

// Three rooms of guards, two switches, a hall of vents.
const std::vector<std::string>& sample_level_map();

class SampleLevel final : public LevelGame {
 public:
  static constexpr double kSquare = 64;
  static constexpr double kBeat = 0.1;

  // `plan`: the switches to throw in order, by letter, then 'E'.
  SampleLevel(const std::vector<std::string>& map, std::string plan, int skill, uint32_t seed);

  void beat() override;
  Standing standing() const override;
  void trail(Trail& trail) const override;
  std::shared_ptr<const Kept> keep() const override;
  bool go_back(const Kept& kept, double wait_s) override;
  std::string goal_name(int goal) const override;
  bool start_at(const LevelStart& start, std::string& error) override;
  Reach reach() const override;

 private:
  struct Guard {
    int square = 0;
    double health = 1;
  };
  struct State : Kept {
    int beats = 0;
    int square = 0, towards = 0;  // the square he is on, and the one he walks to
    int stride = 0;               // beats into the walk between them; 0 when on `square`
    int idle = 0;                 // beats he still waits
    double health = 1;
    int goal = 0;
    unsigned open = 0;  // doors, a bit a letter
    std::vector<Guard> guards;
    std::vector<int> medkits;
    core::Rng dice{0};
  };

  char letter(int square) const { return cells_[static_cast<size_t>(square)]; }
  int find(char c) const;
  bool shut(int square) const;
  bool burning(int square) const;
  bool sees(int from, int to) const;
  int guard_in_sight() const;  // an index, or -1
  void walk();
  std::array<double, 3> place(int square) const;
  // Steps from `from` to every square, -1 where there is no way; with `doors`, through shut doors
  // too, as few as can be.
  struct Ways {
    std::vector<int> steps, before;
  };
  Ways ways(int from, bool doors) const;

  std::string cells_;
  int width_ = 0;
  std::string plan_;
  int skill_;
  State now_;
};

}  // namespace ge::play
