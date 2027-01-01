// A MATCH RECORDED ON ITS OWN, in every game and every mode a match is played: a server joined
// (net/match_record.hpp: any server that says its phase in every game's words, Standby,
// Countdown, In progress, End: QuakeWorld's and Quake III's server info `status`, Quake II's svc
// 114 under `*ge_ext` bit 65536) and a match hosted here (listen_record.hpp: our lobby's phases, or
// the phases the game's own rules keep, server/game_module.hpp's `match_phase`). One set of
// settings, one lifecycle; each mode gives the signals and its recording's calls.
//
// - **The match's start and end** (`match_auto_frame`): it starts when the game leaves its standby
//   (a QuakeWorld server's `status`, a hosted match's warmup and countdown) outside an
//   intermission, or at `match_forcestart`; the match's name is taken then (match_name.hpp).
//   Watching (`spectator 1`) records nothing unless `match_auto_spectating` is 1, and a recording
//   begun by hand is left alone. It goes to `<game folder>/temp/_match_.<ext>` and ends
//   `kMatchEndHoldS` into the intermission, so the scores are in it.
// - **Kept** (`match_auto_record`): 2 moves it to `<game folder>/<name>_NNN.<ext>` (the first
//   number free); 1 waits for `match_save`. A match cut short (standby again, a new level, leaving
//   the game) ends as one that ended when its hold was already running; else with 2 it is saved
//   only when it ran longer than `match_auto_minlength` seconds. A recording waiting is written
//   over by the next match.
//
// ge:summary A match recorded on its own in every mode: start, end, keep
// ge:keywords match_auto_record match_save match-lifecycle
// ge:keywords match_auto_minlength match_auto_spectating hosted-match auto-record
// ge:skill net replay
// ge:test tests/shooters_edge_match_auto_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/client/demos/match_name.hpp"

namespace shooters_edge::client {

inline constexpr double kMatchEndHoldS = 4;  // the recording's end after the intermission begins

// What a mode tells the match each frame.
struct MatchSignals {
  bool in_game = false;       // joined or hosting: a game a match can be played in
  int level = -1;             // the level now (a new one ends the match)
  bool standby = false;       // before the match: a server's standby, a hosted match's warmup
  bool intermission = false;  // the level's end, its scores shown
  bool spectating = false;
  bool recording_by_hand = false;  // `record` already writing: the match is not recorded on its own
};

// A mode's recording, as the match uses it.
struct MatchCalls {
  std::string extension;           // the recording's: "qwd", "geds"
  std::vector<std::string> taken;  // the extensions a saved name must be free in
  std::function<bool(const std::filesystem::path& file, std::string& error)> open;
  std::function<void()> close;                    // the file ended, nothing said
  std::function<std::filesystem::path()> folder;  // the game folder ("" none)
  std::function<std::string()> name;              // the match's name now
};

struct MatchAuto {
  bool standby = false;    // standby at the last frame
  bool running = false;    // a match followed now
  bool recording = false;  // its recording is being written
  bool waiting = false;    // a finished recording waits in the temporary file for match_save
  int mode = 0;            // match_auto_record when it began
  int level = -1;          // the level it watches
  double began_s = 0, end_at_s = -1;
  std::string name;           // the match's name, taken at its start
  std::filesystem::path dir;  // the game folder it began in
  std::string extension;      // its recording's
  std::vector<std::string> taken;
  std::filesystem::path saved;  // the last one saved, until somebody takes it
};

// Each frame at `now_s` (any clock in seconds): the match's start and end found and acted on.
void match_auto_frame(MatchAuto& m, ge::console::Console& con, const MatchSignals& s,
                      const MatchCalls& calls, double now_s);
// The match started now (its start found, or `match_forcestart`): a running one ended first.
void match_auto_start(MatchAuto& m, ge::console::Console& con, const MatchSignals& s,
                      const MatchCalls& calls, double now_s);
// The match ended as a match ends (`cut`: cut short, and saved by its length); nothing when none.
void match_auto_end(MatchAuto& m, ge::console::Console& con, const MatchCalls& calls, double now_s,
                    bool cut);
// `match_save`: the waiting recording written to its name; the lines said, none when
// nothing waits.
std::vector<std::string> match_auto_save(MatchAuto& m);
// The setting `name` as a whole number, `fallback` when it is not registered.
int match_setting(const ge::console::Console& con, const char* name, int fallback);

}  // namespace shooters_edge::client
