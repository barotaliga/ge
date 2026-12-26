// WHAT A LEVEL RUN SAYS, for a lab and for the file its results are kept in.
//
// THE KEPT ROW (`LevelRow`, one line of words a run): the name, how it ended, the goals done, the
// beats, the trail, then `<goal>:<trail>` for each goal as it was first reached. Held against a
// new run it tells three things apart that one hash cannot (`hold_level`):
//   same       the same run, beat for beat
//   moved      another run, and it still gets through: the rules changed, the level is fine.
//              `parted` is the first goal whose mark differs: the change shows before it
//   broken     it got through before and does not now: a fault to look into
//   mended     it did not before and does now
// A game's lab fails on `broken`, and rewrites the row on `moved` in the change that moved it.
//
// THE TABLES (lab::LabTable), the same for every game: the runs, the places deaths gather, the
// goals by time, and what can be reached.
//
// ge:summary A level run as a kept row and as lab tables, and a new run held against the kept one
// ge:keywords level run report golden kept row moved broken mended table deaths goals reach
// ge:keywords level_report level_row hold_level runs_table deaths_table goals_table reach_table
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "lab/lab.hpp"
#include "play/level_run.hpp"

namespace ge::play {

struct LevelRow {
  std::string name;  // no blanks: "e1m1.2" for a level at a skill
  bool left = false;
  std::string end;
  int goals_done = 0;
  int64_t beats = 0;
  uint64_t trail = 0;
  std::vector<std::pair<int, uint64_t>> marks;
};

// Empty when the run is not whole: it must not be kept.
std::optional<LevelRow> level_row(std::string_view name, const LevelResult& run);
std::string to_text(const LevelRow& row);
// Empty when the line is not one.
std::optional<LevelRow> read_level_row(std::string_view line);

enum class Hold : uint8_t { same, moved, broken, mended };

struct Held {
  Hold hold = Hold::same;
  int parted = -1;   // the first goal reached by another way; -1 when none was
  std::string text;  // for a report: what happened and what to do
};
Held hold_level(const LevelRow& kept, const LevelRow& now);

// One row a run; `name` as above.
lab::LabTable runs_table(const std::vector<std::pair<std::string, LevelResult>>& runs);
lab::LabTable deaths_table(const LevelGame& game, const LevelResult& run, double cell,
                           size_t most = 10);
lab::LabTable goals_table(const LevelGame& game, const LevelResult& run);
lab::LabTable reach_table(const Reach& reach);

}  // namespace ge::play
