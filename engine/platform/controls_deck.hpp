// YOUR CONTROLS RECORDED AND PLAYED BACK (docs/input.md § Your controls recorded): the console's
// commands and the one call a windowed game makes, over input/controls_tape.hpp. A player who sees
// something wrong types `controls_record`, does it again, types `controls_stop`, and the line says
// where the file is; whoever looks for the fault runs `controls_play <file>`: the same map, the
// same place, his settings and keys, and the game's own player does what he did.
//
//   controls_record [name]   start; again: stop
//                            (while one watches: the player being watched, not one's own hands)
//   +controls_record [name]  on a key: records while it is held
//   controls_stop            stop recording, or stop a play-back
//   controls_play <file> [words]   a file by name (in the folder), by path, or `last`
//       follow     steered back to the recorded way (input/controls_follow.hpp): a file whose head
//                  says `play: follow`, as one made of another player's does, is played so unless
//                  told `exact`
//       clock      by the wall clock, not frame by frame    fast   without waiting
//       nolook     this machine's own look (the r_ settings), as for a machine that draws in
//       software nosettings this machine's own settings and keys     quit   leave the game when it
//       ends report=<file>   what happened, as JSON
//       log   each line as it begins, and what happens to the player, in the console; log=<s>:
//       where he is every so often (0.25 s when not said, 0 never)
//   controls_play_here <file> [clock] [fast]   the controls alone, from where the player stands on
//                            the map he is on: no map loaded, nobody moved. To bind to a key. A
//                            way that is followed must be begun from near its start.
//   controls_at <seconds> <command>   run a command that far into the next or running play-back
//   controls_folder          the folder shown in the file manager
//
// The file may be a MOVEMENT SCRIPT instead (input/move_script.hpp): moves written from nothing,
// played by the same two commands with the same words.
//
// The file is text to read and to change (input/controls_file.hpp). Stopped, it loses its noise,
// and a game started from a terminal prints it there whole, to copy.
//
// A GAME makes one of these with its `ControlsHost`, and calls `frame` right after `poll_input`:
//     poll_input(window, in, devices, queue);
//     const uint64_t now = deck.frame(now_ns(), in, queue);
// and measures its frame by `now`, never by a clock of its own, or a play-back's frames are not the
// recorded ones. `close` before it saves its settings on the way out. All else is untouched.
//
// NOT A CHEAT: `refuses_play` says why not (joined to a server someone else runs, a competition
// ruleset); it is asked before a play-back and every frame of one. A host without it never plays.
//
// WHILE IT PLAYS the live devices are held off; the ESCAPE key gives the player their controls
// back. The settings, keys and aliases of the recording are in force and the player's own come back
// after it (console/settings_loan.hpp), so a recording does the same whatever they have changed
// since
// (`controls_play_here` leaves the look and the server's settings alone); a recording's settings
// are as trusted as a config of the same maker's.
//
// ge:summary Console commands and frame hook that record a player's controls and play them back
// ge:keywords controls_record controls_stop controls_play controls_at controls_folder controls-deck
// ge:keywords controls_play_here bind-recording macro-movement controls-host reproduce-bug
// ge:keywords movement-script play-log controls-sense follow play-a-way
// ge:keywords replay-input drive-player record-input playback report
// ge:skill input
// ge:test tests/platform_controls_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "console/settings_loan.hpp"
#include "input/controls_follow.hpp"
#include "input/controls_log.hpp"
#include "input/controls_tape.hpp"
#include "input/controls_watch.hpp"
#include "input/held_presses.hpp"
#include "input/move_script.hpp"
#include "input/state.hpp"
#include "platform/window.hpp"

namespace ge::platform {

struct ControlsHost {
  // The game's facts for a recording that starts now: `map` and whatever `load` needs to start
  // the same (the game, the skill, the seed of its random numbers, the program's version). The
  // place is asked by `place`.
  std::function<void(input::ControlsStart&)> describe;
  // The game as it stands (a save), when it can say: kept in a file beside the recording, which a
  // recording copied as text comes without.
  std::function<std::vector<uint8_t>()> state;
  // Why no recording may be played now, in a player's words; "" when it may.
  std::function<std::string()> refuses_play;
  // The map of a recording begun, and the state kept beside it (empty: none); false, with `why`,
  // when it cannot. It may take frames: `ready` says when the player stands in it and the first
  // picture was drawn, and then `put` stands him in the recorded place, still or at the speed he
  // had.
  std::function<bool(const input::ControlsStart&, const std::vector<uint8_t>& state,
                     std::string& why)>
      load;
  std::function<bool()> ready;
  std::function<void(const input::ControlsStart&)> put;
  // Where the player is; none with no map.
  std::function<std::optional<input::ControlsPlace>()> place;
  // How the player stands now, and what a mouse count turns his view by; none with no map. A
  // movement script needs it, and the log.
  std::function<std::optional<input::ControlsSense>()> sense = {};
  // THE PLAYER WATCHED in a demo, as a spectator or on a TV stream (input/controls_watch.hpp):
  // every moment of him since this was last asked, the present one last (so play-back at many times
  // the speed loses nothing), and only that one when time stands still. Empty: nobody is watched,
  // and `controls_record` records the devices. `describe` then says what `load` needs to play that
  // map oneself.
  std::function<std::vector<input::Watched>()> watched = {};
  std::function<input::WatchHands()> hands = {};
  // The game's movement, for a source without commands; without it such a one is refused.
  input::FitStep moves = {};
  // The console and the menus closed: a recording begins and is played with neither up.
  std::function<void()> to_game;
  // The game's folder: recordings go to `controls` in it.
  std::function<std::filesystem::path()> folder;
  // Whether the program prints to a terminal; empty: asked of the system.
  std::function<bool()> terminal;
};

class ControlsDeck {
 public:
  // Registers the commands. `console` outlives the deck.
  ControlsDeck(console::Console& console, ControlsHost host);

  // One frame of input on its way to the game: `now` is `now_ns()`. Returns the game's clock, which
  // runs with `now` but for a play-back, and never goes back.
  uint64_t frame(uint64_t now, InputSnapshot& in, input::Queue& q);
  // Stops whatever runs, the player's own settings back. Before the game saves and quits.
  void close();

  bool recording() const { return file_.is_open() || watch_.has_value(); }
  bool playing() const { return phase_ != Phase::off; }

 private:
  enum class Phase : uint8_t { off, asked, loading, playing };
  // The longest frame of a play-back here, what the recording had there.
  struct Slowest {
    double at = 0, here = 0, recorded = 0;
  };

  void ask_record(std::string_view name);
  void ask_play(const console::Args& args, bool here);
  void begin_record(uint64_t clock, const InputSnapshot& in);
  void record_frame(const InputSnapshot& in, const input::Queue& q);
  void end_record();
  void begin_watch(const input::Watched& first);
  void watch_frame();
  void end_watch(const std::string& why);
  std::filesystem::path new_file(const input::ControlsStart& start) const;
  void print_whole(const std::string& text) const;
  void begin_play(uint64_t clock, const InputSnapshot& in);
  void end_play(std::string_view how, input::Queue* q);
  void play_script(uint64_t now, input::Queue& q);
  std::string no_way_from_here() const;
  void log_frame(const std::optional<input::ControlsSense>& sense);
  std::optional<input::ControlsSense> sense() const;
  double played_seconds() const { return script_ ? runner_.seconds() : player_.seconds(); }
  void play_frame(uint64_t now, InputSnapshot& in, input::Queue& q);
  bool borrows(const console::Cvar& v) const;
  void borrow_settings();
  void set_borrowed();
  std::string bound_to_nothing() const;
  void run_due();
  void log_tape(const input::ControlsFrame& f);
  void report(std::string_view how);
  void report_script(std::string_view how);
  std::filesystem::path folder() const;

  console::Console& console_;
  ControlsHost host_;
  console::SettingsLoan loan_;
  input::InputState live_, given_;  // the devices' own state, and what the game was given
#ifdef __APPLE__
  input::HeldPresses held_;  // elsewhere the events' times are not the device's own
#endif
  int64_t ahead_ = 0;   // the game's clock less the wall's
  uint64_t clock_ = 0;  // the game's clock last returned

  bool want_record_ = false, want_stop_ = false;
  bool held_record_ = false;  // begun by a key that is held
  std::string name_;
  std::ofstream file_;
  std::filesystem::path path_, last_;
  input::ControlsRecorder recorder_;
  std::optional<input::ControlsWatch> watch_;  // instead of the recorder, while one watches

  Phase phase_ = Phase::off;
  input::ControlsFile tape_;
  std::vector<uint8_t> state_;
  input::ControlsPlayer player_;
  std::optional<input::ControlsFollow> follow_;  // the player steered back to the recorded way
  std::optional<input::MoveScript> script_;      // instead of the tape, whose `start` is its head
  input::MoveRunner runner_;
  std::optional<input::ControlsLog> log_;
  std::string holding_;
  std::vector<std::string> held_names_;
  input::ControlsPace pace_ = input::ControlsPace::frames;
  bool settings_ = true, look_ = true, quit_ = false;
  bool here_ = false;  // from where the player stands: no map, no place, nothing of the server's
  std::filesystem::path report_;
  std::string record_as_;  // the run that is played, recorded under this name
  std::vector<std::pair<double, std::string>> at_;
  uint64_t asked_ns_ = 0, left_ns_ = 0;
  size_t played_ = 0;
  Slowest slowest_;
};

}  // namespace ge::platform
