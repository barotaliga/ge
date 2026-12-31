// A MATCH'S BOARD AS IT STANDS (`board_now`), on a server joined or in a demo watched: its map,
// mode, scores and teams. A recording's matches with their final boards are its metadata's
// (demo_metadata.hpp).
//
// WHAT EACH GAME ADDS (`ClientModule::demo_board`): the scores its shared state does not carry (a
// layout's rows, the teams' own scores) and its mode's name.
//
// WHEN IT WAS PLAYED: the recording's own word (`start` in ours, a match mod's `matchdate:` line,
// both spellings), else a date in the file's name (`2004-03-19`, `20040319-201500`, and the day
// first with a time, `190304-2015`), else nothing: the file's own time stands for it. A line or a
// name says the clock on the wall where it was played, so it reads back as the same day and hour.
//
// ge:summary A match's board as it stands: map, title, mode, scores, teams; a recording's day
// ge:keywords demo-board board_now scoreboard matchdate date players teams demo_day
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/menu/scoreboard.hpp"

namespace shooters_edge::client {

struct DemoTeamScore {
  std::string name;
  int score = 0;
};

struct DemoBoard {
  std::string map, title;
  std::string mode;                  // "1on1", "2on2", "4on4", "ffa", "ctf", "coop", "single"
  menu::Scoreboard board;            // as each game writes names, its coloured letters kept
  std::vector<DemoTeamScore> teams;  // the best first; empty without teams
};

// The board as it stands in `s` now (a server joined, a demo watched).
DemoBoard board_now(const DemoState& s);
// The same of a match whose rows are read already (this program's own, scores.hpp's `scores_of`).
DemoBoard board_of(const menu::Scoreboard& rows, std::string map);

// The day and hour in a match's `matchdate:` line, or in a file's name; unix s by this machine's
// zone, nothing when there is none.
std::optional<int64_t> demo_day_line(std::string_view line);
std::optional<int64_t> demo_day_name(std::string_view name);

}  // namespace shooters_edge::client
