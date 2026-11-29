// THE MATCH'S SETTINGS CHANGED BY THE PLAYERS BEFORE IT STARTS: words a player types while the
// server waits for a match (the warmup, the countdown, the intermission) that step one setting and
// tell everyone the new value, the same on every game's server.
//
// THE WORDS (`standby_command`):
// - `timeup`, `timedown`: the time limit up or down by five minutes, except that 0, 1, 3 and 5
//   step to each other (0 -> 1 -> 3 -> 5 -> 10 up, 5 -> 3 -> 1 -> 0 down); `timeup1`, `timedown1`
//   by one minute; `time5`, `time10`, `time15`, `time20`, `time25`, `time30` that many minutes.
//   Held between 0 and the cap (`sv_timelimit_max`; 30 when it is 0, as there is no cap a vote
//   leaves alone but a step must stop somewhere).
// - `fragsup`, `fragsdown`: the frag limit up or down by ten, held between 1 and 100, except that
//   down from 1 is 0 (no frag limit).
// - A step that would leave no time limit and no frag limit is refused: a match must end.
// - `overtime`: what a tie at the time limit does, round the five (`sv_overtime` 0 off, 1 extra
//   time, 2 sudden death, 3 tie-break, 4 golden frag, back to 0); `overtimeup`: extra time's
//   length round 1 to 10 minutes (`sv_overtime_minutes`).
// - `silence`: whether the players hear the spectators during the match (`sv_spectalk`) turned
//   over. During a match only an admin (a referee) may, and it holds at once.
// - `prewar`: what players may do on the map before the match, round the three (`sv_prewar` 0
//   nobody fires, 1 everyone fires and jumps, 2 only the ready). Only an admin.
// Every other word is a match's own act and waits for the match to end ("in_match" refused).
//
// A CHANGE is a setting's name and its new value: the game makes it the way it makes a passed
// vote's (its rules' console, or its lobby's settings for `sv_prewar`). The settings are read
// through `StandbyRead`, so the engine never needs to know where a game keeps them.
//
// A pure function of the settings it reads and the word: no clock, no randomness.
//
// ge:summary The players' words that step a match's settings before it starts (timeup, overtime)
// ge:keywords standby standby_command timeup timedown timeup1 time5 time10 fragsup fragsdown
// ge:keywords overtime overtimeup silence prewar sv_spectalk sv_prewar sv_overtime timelimit
// ge:keywords fraglimit sv_timelimit_max match-settings ktx-commands pre-match
// ge:skill net
// ge:test tests/server_standby_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::server {

// The settings the words read, as a game holds them now.
struct StandbyRead {
  void* ctx = nullptr;
  // A setting's number by its name (`timelimit`, `fraglimit`, `sv_timelimit_max`, `sv_overtime`,
  // `sv_overtime_minutes`, `sv_spectalk`, `sv_prewar`); NaN for one the game does not have (the
  // word that steps it says so; `sv_timelimit_max` missing is no cap).
  double (*number)(void* ctx, std::string_view name) = nullptr;
};

struct StandbyCaller {
  bool admin = false;     // a referee or an admin: `silence` in a match, `prewar`
  bool in_match = false;  // the match counts down or is played: the words wait
};

struct StandbyChange {
  std::string name, value;
};

struct StandbyAnswer {
  std::vector<StandbyChange> changes;  // to make, in order
  std::string everyone;                // the line everyone sees ("" none)
  std::string caller;                  // the line the caller alone sees: a refusal ("" none)
};

// One of the words above; false when the line is not one of them (for the next reader).
bool standby_command(std::string_view line, const StandbyCaller& who, const StandbyRead& read,
                     StandbyAnswer& out);

// The time limit's next value for `timeup` (`up`) or `timedown` by five minutes: 0, 1, 3 and 5
// step to each other, then fives; held between 0 and `cap`.
int standby_time_step(int minutes, bool up, int cap);

}  // namespace ge::server
