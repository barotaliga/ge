// ANOTHER PLAYER'S CONTROLS (docs/input.md § Another player's controls): while one watches (a demo,
// a match as a spectator, a TV stream), the player being watched is recorded as an ordinary
// recording of controls (controls_file.hpp), which then moves one's own player: a jump learnt from
// a match, or bound to a key.
//
// TWO KINDS OF SOURCE. One holds the player's real commands (our own recordings, TV and servers):
// each becomes a picture of the same length with the same keys and the same view (`exact`). The
// other holds only where he was and looked: the keys are worked out from that by the game's own
// movement (controls_fit.hpp), and the file says so, with how far they strayed as they were worked
// out.
//
// TIME IS THE MATCH'S: a pause adds nothing, and slow or fast play-back records the same. The
// recording ends by itself, and is kept, when it is no longer one player's one way: another player
// is watched, time is skipped, he dies, the map ends.
//
// THE KEYS ARE NOT HIS, WHATEVER THE DEMO HOLDS: no demo knows what he had bound. They are ours,
// bound in the file's own head (w, a, s, d, space, the left button...), with the mouse settings the
// game names, so the file plays the same for everyone.
//
// A TELEPORTER'S TURN IS THE MAP'S, and the map gives it again when the file plays. The first jump
// of the view at or soon after `at_once` is taken as that turn and no mouse counts are written for
// it: with them he would come out turned twice.
//
// ge:summary The player watched in a demo recorded as controls: his own commands, or worked out
// ge:keywords controls-watch demo watched-player record-from-demo usercmd commands-to-keys
// ge:keywords teleporter-turn view-set-by-the-map
// ge:keywords learn-jump controls-from-demo exact worked-out pause follow
// ge:skill input
// ge:test tests/input_controls_watch_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "input/controls_file.hpp"
#include "input/controls_fit.hpp"

namespace ge::input {

// The buttons held, a bit each; up and down are for swimming and flying.
constexpr uint32_t kWatchJump = 1, kWatchAttack = 2, kWatchCrouch = 4, kWatchWalk = 8,
                   kWatchUse = 16, kWatchUp = 32, kWatchDown = 64;

// One command of the player's as the demo holds it: what he asked for in `seconds` of time.
struct WatchedCommand {
  double seconds = 0;
  double pitch = 0, yaw = 0;     // degrees, where he looked in it
  double forward = 0, side = 0;  // the part of the full speed: -1 to 1, right positive
  uint32_t held = 0;             // `kWatchJump`...
  std::string also;              // a console command he gave with it ("impulse 7"), or empty
};

// The watched player at a moment of the demo.
struct Watched {
  int player = 0;  // his number, to know him from another
  std::string name;
  std::string from = "demo";  // what is watched, for a line: demo, server, stream
  double t = 0;               // the match's time, seconds
  ControlsPlace place;
  bool knows_speed = false;  // `place.velocity` is the demo's; false: taken from the way he went
  bool on_ground = false, dead = false;
  bool at_once = false;         // he came here by a teleporter since the last moment
  std::array<double, 8> own{};  // FitBody::own as he begins
  // The demo holds his commands: those since the last moment, which ended at `place`.
  bool has_commands = false;
  std::vector<WatchedCommand> commands;
  int lost = 0;  // how many before `commands` never arrived
  // Why he can't be recorded, in a player's words ("This server hides..."); "" when he can.
  std::string refused;
  // Without commands, what the demo tells of his buttons (he fires, he crouches) and his weapon.
  uint32_t held = 0;
  std::string also;
};

// What the keys of such a recording mean in this game, for its head.
struct WatchHands {
  std::vector<std::pair<std::string, std::string>> settings;  // the mouse's and the speeds'
  std::array<double, 2> degrees_a_count{};  // right and down, with those settings in force
  std::string forward = "+forward", back = "+back", left = "+moveleft", right = "+moveright",
              jump = "+jump", attack = "+attack", crouch = "+movedown", walk = "+speed",
              use = "+use", up = "+moveup", down = "+movedown";
  double picture = 0.014;  // a worked-out picture's length; whole milliseconds suit every game
};

class ControlsWatch {
 public:
  // `start` holds what the game says of the map; its settings, binds and place are set here.
  // `step` may be empty when `first.has_commands`.
  void begin(ControlsStart start, const WatchHands& hands, FitStep step, const Watched& first);
  // The next moment. False when the recording ended before it, and `ended` says why.
  bool add(const Watched& w);
  const std::string& ended() const { return ended_; }  // a player's words, "" while it runs

  double seconds() const { return static_cast<double>(us_) * 1e-6; }
  const std::string& name() const { return name_; }
  bool exact() const { return exact_; }
  int lost() const { return lost_; }             // of an exact one's commands
  double worst() const { return fit_.worst(); }  // of a worked-out one
  int moved() const { return fit_.moved(); }
  // The recording. Once, at the end.
  ControlsFile finish();

 private:
  // A picture to be: its keys come last when they are worked out.
  struct Picture {
    double seconds = 0, pitch = 0, yaw = 0, forward = 0, side = 0;
    uint32_t held = 0;
    std::string also;
    std::optional<ControlsPlace> place;  // where he was before it
    bool given = false;                  // the map turned him to this view, not his hand
  };
  void add_ways(const Watched& w);
  void picture(Picture p, const ControlsPlace* before);
  // Whether the view's step to this, over `seconds`, is the one a teleporter just used gives.
  bool turned_by_map(double pitch, double yaw, double seconds);

  ControlsStart start_;
  WatchHands hands_;
  FitStep step_;
  ControlsFit fit_;
  std::vector<Picture> pictures_;
  Watched last_;
  std::string name_, ended_;
  bool exact_ = false, fitting_ = false;
  int lost_ = 0;
  double tick_t_ = 0;  // the demo's time of the last worked-out picture
  ControlsPlace way_;  // where he was then
  uint64_t us_ = 0, next_place_us_ = 0;
  double pitch_ = 0, yaw_ = 0;  // the last picture's view
  uint64_t turn_until_us_ = 0;  // a teleporter's turn may still come before this
};

}  // namespace ge::input
