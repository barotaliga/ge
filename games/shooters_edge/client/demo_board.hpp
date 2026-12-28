// WHAT A RECORDING IS OF, for the list of recordings the main menu keeps
// (replay/recordings_page.hpp) and searches: the map, the mode, the server, the day it was played,
// how long it is, who played for whom and how it ended. The whole recording is read once, nothing
// drawn; it is read again only when the file changes, so the read is on a thread of its own beside
// the menu or a game.
//
// WHICH BOARD. A recording may hold several levels (a warm-up, the match, the map after it): the
// level played longest is the one listed. Its board is the one that stood when it ended:
// - the level's own ending (the intermission) holds the board: who leaves after it stays on it, and
//   scores a server sends only then (Quake III Arena's, Quake II's layout) still come in;
// - a recording stopped before that has the board of its last frame, and with it whoever left
//   earlier with a score to his name;
// - every score back at nothing with the players still there is the match beginning: who left
//   before it never played.
//
// WHAT EACH GAME ADDS (`ClientModule::demo_board`): the scores its shared state does not carry (a
// layout's rows, the teams' own scores) and its mode's name.
//
// WHEN IT WAS PLAYED: the recording's own word (`start` in ours, a match mod's `matchdate:` line,
// both spellings), else a date in the file's name (`2004-03-19`, `20040319-201500`, and the day
// first with a time, `190304-2015`), else nothing: the file's own time stands for it. A line or a
// name says the clock on the wall where it was played, so it reads back as the same day and hour.
//
// ge:summary A recording read once for its listing: map, mode, server, day, length, final board
// ge:keywords demo-board read_demo_board scoreboard final-score matchdate date players teams
// ge:keywords demo-index demo-library listing demo_day recordings search
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/menu/scoreboard.hpp"

namespace shooters_edge::client {

struct GameAdapter;

struct DemoTeamScore {
  std::string name;
  int score = 0;
};

struct DemoBoard {
  DemoFormat format = DemoFormat::single;
  std::string game;  // the module whose recording it is ("q2"); "" Quake's own formats
  std::string map, title;
  std::string mode;                  // "1on1", "2on2", "4on4", "ffa", "ctf", "coop", "single"
  std::string server;                // its name, plain letters
  std::string recorder;              // whose eyes a client's recording has ("" a server's)
  int64_t start_s = 0;               // when it was played, unix s; 0: it does not say
  double length_s = 0;               // the listed level's part of it
  menu::Scoreboard board;            // as each game writes names, its coloured letters kept
  std::vector<DemoTeamScore> teams;  // the best first; empty without teams
  bool other_game = false;           // refused only because it is another game's than asked for
};

// The board as it stands in `s` now (a server joined, a demo watched): its map, title, mode, rows
// and teams; the rest is a file's.
DemoBoard board_now(const DemoState& s);

// `opened` (a demo as `open_demo` left it) read to its end. A recording that breaks on the way is
// listed by what was read; false only when no level was met.
bool read_demo_board(const Demo& opened, DemoBoard& out);
// The file at `path`, any game's this build plays, packed or not, with the day out of its name when
// it has no other; with `game`, that game's own alone. False with why it is no demo. Any number of
// threads may read at once.
bool read_demo_board_file(const std::string& path, DemoBoard& out, std::string& why,
                          const GameAdapter* game = nullptr);
// The same of a recording's bytes, `name` its file's.
bool read_demo_board_bytes(std::vector<uint8_t> bytes, std::string_view name, DemoBoard& out,
                           std::string& why, const GameAdapter* game = nullptr);

// The day and hour in a match's `matchdate:` line, or in a file's name; unix s by this machine's
// zone, nothing when there is none.
std::optional<int64_t> demo_day_line(std::string_view line);
std::optional<int64_t> demo_day_name(std::string_view name);

}  // namespace shooters_edge::client
