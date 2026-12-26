// A LEVEL PLAYED TO ITS END, WITH SAVES, FOR ANY GAME. A bot that plays a whole level loses fights
// on the way, and which ones turns on the smallest change of a rule. A run that starts over at each
// death would say nothing about the level's second half; this one keeps saves in quiet moments
// (level_saves.hpp), goes on from one after a death, and ends at the exit.
// So a level is held to one question on every skill: can it still be played through?
//
// WHAT A GAME HANDS IN is a `LevelGame`: move everything by one fixed beat, bot included; say how
// things stand; keep its state and be set back to it. It need not be a `play::Run` (game.hpp): a
// server with a bot in one of its slots will do.
//
// GOALS. The bot works through a list of its own (a switch, a door, the exit). The run only wants
// to know which one is under way and whether it gets on: a goal that takes longer than
// `goal_s` of the level's time, with no `progress`, is stuck, and the run goes back to before it
// began. A save carries the time its goal had already taken, and a return restores it: deaths buy a
// goal no extra time. That clock goes back with him, so one who dies early at the same goal over
// and over never uses it up: `goal_played_s` limits what is PLAYED, every failed try counted, since
// the run last got further than it ever had. Past it the goal is stuck in the same way.
//
// THE SAME SAVE MUST NOT END THE SAME WAY: a run is deterministic, so going back and doing the same
// again dies again. `go_back` is told to let `wait_s` pass first, longer each time that save is
// used, and everything after falls out differently.
//
// THE TRAIL is a hash over what the game puts into it after each beat (`trail`: where the player
// is, as bits), failed tries included. Two builds with the same trail played the same run. The
// trail is also noted as each goal is first reached (`GoalMark`), so a trail that moved says by
// which goal it had. Held against a kept one by level_report.hpp. A run begun part of the way in,
// or one in which he cannot be hurt, is not `whole` and proves nothing.
//
// A RUN THAT DOES NOT END SAYS WHY (`LevelResult::why`): the goal, the place most deaths were, and
// what to do next.
//
// ge:summary A level played to its end by a game's own bot, going on from saves after each death
// ge:keywords level run playthrough campaign save death return stuck goal trail golden hash
// ge:keywords level_run level_game play_level level_result standing trail beat part-way start_at
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "play/level_reach.hpp"
#include "play/level_saves.hpp"

namespace ge::play {

class Trail {
 public:
  void add(uint64_t bits);
  void add(float v);
  void add(double v);
  uint64_t value() const { return hash_; }

 private:
  uint64_t hash_ = 0xcbf29ce484222325ull;  // FNV-1a over each word's bytes, lowest first
};

// How things stand after a beat.
struct Standing {
  double level_s = 0;  // the level's own clock: goes back with a save
  bool alive = true;
  bool left = false;        // out of the exit: the run is won
  bool lost = false;        // the level says it cannot be won any more (a rule was broken)
  bool held = false;        // a scene holds him: the goal's clock stands still
  bool threatened = false;  // an enemy is in view or after him
  bool safe = true;         // may be saved here: on his feet, not falling, no scene
  double health = 1;        // a share of whole
  int goal = 0;             // the one under way, 0 first; `goals` when all are done
  int goals = 0;
  double progress = 0;  // towards it, rising (harm done to whoever must fall); 0 when unknown
  std::array<double, 3> at{};  // where he stands
  std::string fault;           // the plan cannot be followed at all (it names what the level lacks)
};

// A run begun part of the way in.
struct LevelStart {
  int goal = 0;
  std::array<double, 3> at{};
};

class LevelGame {
 public:
  virtual ~LevelGame() = default;
  // One fixed beat: the bot decides, the level moves.
  virtual void beat() = 0;
  virtual Standing standing() const = 0;
  // What decides whether two runs are the same, as it stands after a beat.
  virtual void trail(Trail& trail) const = 0;
  // The state as it stands, or null when the game cannot be saved just now (asked again next beat).
  virtual std::shared_ptr<const Kept> keep() const = 0;
  // Set back to `kept`, which this game made; the bot then does nothing for `wait_s` of the
  // level's time. False when it cannot be.
  virtual bool go_back(const Kept& kept, double wait_s) = 0;
  // A goal's name as a report prints it.
  virtual std::string goal_name(int goal) const;
  // Put him at `start.at` with `start.goal` under way, before the first beat. What the goals
  // before it would have done to the level has not happened. False with `error` when it cannot.
  virtual bool start_at(const LevelStart& start, std::string& error);
  // The survey a stuck run ends with (level_reach.hpp); empty for a game without a way search.
  virtual Reach reach() const;
};

struct LevelRules {
  SaveRules saves;
  double wait_s = 0.9;       // of waiting for each time a save has been returned to
  double goal_s = 240;       // the longest at one goal without progress
  double goal_played_s = 0;  // the longest played, returns included, with nothing new; 0: no limit
  int most_stuck = 2;        // times it goes back for either; once more ends the run
  double most_s = 1800;      // the longest way through a level, on its own clock
  int most_returns = 600;
  bool whole = true;                  // false: the run proves nothing (he cannot be hurt)
  const LevelStart* start = nullptr;  // part of the way in (then the run is not whole either)
};

enum class LevelEnd : uint8_t {
  left,        // won
  no_time,     // `most_s` gone by
  no_returns,  // `most_returns` used
  stuck,       // a goal that is never done
  fault,       // the plan cannot be followed
  no_save,     // nothing left to go back to
  frozen,      // the level's clock no longer moves
};
const char* level_end_name(LevelEnd end);

struct LevelDeath {
  int goal = 0;
  double level_s = 0;
  std::array<double, 3> at{};
};

struct GoalMark {
  int goal = 0;
  double level_s = 0;  // when it was first reached
  uint64_t trail = 0;  // the trail then
};

struct LevelResult {
  LevelEnd end = LevelEnd::frozen;
  std::string why;  // empty when he left; else what stopped it and what to do
  bool whole = true;
  double level_s = 0;   // the way through, as the level's clock tells it
  double played_s = 0;  // with every failed try
  int64_t beats = 0;
  int saves = 0;
  int returns = 0;  // after deaths and stuck goals
  int stuck = 0;
  int given_up = 0;  // saves given up
  int goal = 0, goals = 0;
  double health = 0;
  uint64_t trail = 0;
  std::vector<GoalMark> marks;
  std::vector<LevelDeath> deaths;
  std::vector<std::array<double, 3>> saved_at;
  Reach reach;  // from where he stood when a goal was stuck for good
};

// Plays `game`, just opened, to its end.
LevelResult play_level(LevelGame& game, const LevelRules& rules);

// The places deaths gather: grouped by goal and by squares `cell` wide, the most first.
struct DeathSpot {
  int goal = 0;
  std::array<double, 3> at{};  // the mean of them
  int deaths = 0;
};
std::vector<DeathSpot> death_spots(const std::vector<LevelDeath>& deaths, double cell);

}  // namespace ge::play
