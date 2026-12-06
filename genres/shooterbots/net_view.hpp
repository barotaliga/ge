// WHAT A TRAINED BOT'S NET SEES AND WHAT IT ANSWERS (net.hpp the net, docs/goals/M82.md). One
// function makes the net's input from a player's place in a map, and it is the same function for
// a recorded person (a training row, read off his recording) and for a bot at run time, so the
// net is asked in play exactly what it was taught on.
//
// THE VIEW (`net_view`, `kNetInputs` floats, version `kNetViewVersion`; a change to any of it
// raises the version, and a net of another version is refused):
//   0..2   his velocity along his view's yaw, to its left and up, over 400 units/s
//   3      his speed across the floor over 400
//   4      1 on the ground (the player's box traced 2 units down meets a floor), else 0
//   5      his view's pitch over 90 (down positive)
//   6..29  the room: his box swept `kNetRayReach` units level along 24 headings, 15 degrees
//          apart counter-clockwise from his yaw; the share of the reach it went (1: nothing hit)
//   30..45 the floor ahead: at 8 headings (45 degrees apart from his yaw) and two distances
//          (`kNetDropNear`, `kNetDropFar`, no further than the room's ray that way went), his box
//          dropped `kNetDropReach` units; the share it fell (0: floor there, 1: a pit)
//   46..51 where he is going: the near goal and the far goal, each along his yaw, to its left and
//          up, over 512 units, held to +-2
//   52     the head room: his box traced 128 units up; the share it went (0: stuck)
//   53..54 the ground's slope: the floor's normal along his yaw and to its left (0 off the ground)
//   55     the liquid at his feet by its harm: none 0, water 1/3, slime 2/3, lava 1
//   56..105 the ground round him: a `kNetGridSide` square of cells `kNetGridStep` apart, rows from
//          one step behind him forward, columns from his left to his right; in each his box let
//          down from his head room (64 at most) `kNetGridDepth` below him, two floats: the floor's
//          height over his own, over 64 (a step 0.28, a ledge to jump 0.6, nothing within
//          reach -3; 1.5 a wall or a ledge out of reach) and the liquid there by its harm
//   106    his height over the floor below him (his box traced `kNetFallReach` down), over 512:
//          0 standing, 4 when no floor is that near (a long fall, a blast jump's top)
//   107    how deep he is in liquid: 0 dry, 1/3 to his feet, 2/3 to his waist, 1 over his eyes
//   108..117 THE MATCH (`NetMatch`; every value 0 when the recording does not say): the mode one
//          of four (duel, 2on2, 4on4 for three or more a side, ffa), his side's score less the
//          best other side's over 20 (held to +-2) and 1 when known, the time left over 1200 s
//          (held to 0..1) and 1 when known, then HIS OWN place among every player (some play to be
//          first whatever the team does): his rank from 0 (first) to 1 (last), and his frags less
//          the best other player's over 20 (held to +-2), both 0 unless the lead is known
// THE GROUND is why the view carries to maps it was never trained on: no input is a map's
// coordinate, every one is the shape of the place round the player as he faces it.
// THE MATCH is there because people play a duel, a 2on2, a 4on4 and a free-for-all differently,
// and a side that leads with a minute left differently from one that trails: one net conditions
// on it instead of one net a mode. The map is not an input: the rows are kept a folder a map
// (bots_train.hpp), so a trainer may learn a map's own habits from that.
// THE GOALS are where the player will be a little later: for a recorded person the place he
// really was once `kNetGoalNear` and `kNetGoalFar` units from here (hindsight); for a bot the
// points that far along its route. By distance, never by time: a goal a second ahead tells the net
// the person's speed, and a body standing still then reads "he waits here" and waits for ever. So
// the net learns HOW a person gets somewhere, and what picks the somewhere stays the bot's own
// planning.
//
// THE ANSWER (`kNetOutputs` floats, five heads of scores side by side, the highest score of a head
// is its pick): the move keys as ONE pick of nine (3 x (forward + 1) + (side + 1): two heads
// apart each settle on their commonest key and the pair is a combination nobody presses), jump (no,
// yes), attack (no, yes), the yaw's turn rate (21 bins: 0 and +-7.5 x 2^k degrees/s, k 0..9,
// counter-clockwise positive) and the pitch's (9 bins: 0 and +-15 x 2^k, k 0..3, down positive). A
// person's command becomes the five picks (`net_labels`: each rate's nearest bin); the net's scores
// become a command
// (`net_action`: each head's best, a rate read as the mean of its best bin and the two beside it
// by their shares, so a turn is smooth and never the mean of a left and a right; `net_draw`: each
// head's pick drawn by its odds).
//
// Pure, deterministic (floats, core's libm), allocation-free.
//
// ge:summary The trained bot's view and answer: 118 inputs from a place in a map, five output heads
// ge:keywords net-view net_view net_labels net_action features labels heads rays floor-drop goal
// ge:keywords hindsight yaw-rate bins bot-ml imitation behaviour-cloning training-row head-room
// ge:keywords slope height-grid ledge liquid hazard map-independent fall-height liquid-depth
// ge:keywords match-mode duel 2on2 4on4 ffa score-difference time-left rank
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "core/prng.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots {

inline constexpr uint32_t kNetViewVersion = 6;
inline constexpr int kNetRays = 24;
inline constexpr int kNetDrops = 8;
inline constexpr int kNetGridSide = 5;
inline constexpr float kNetGridStep = 64, kNetGridDepth = 192;
inline constexpr int kNetMatchInputs = 10;
inline constexpr int kNetInputs =
    6 + kNetRays + 2 * kNetDrops + 6 + 4 + 2 * kNetGridSide * kNetGridSide + 2 + kNetMatchInputs;
inline constexpr float kNetFallReach = 2048;
inline constexpr float kNetRayReach = 768;
inline constexpr float kNetDropNear = 64, kNetDropFar = 192, kNetDropReach = 256;
// How far off the two goals are, units in a straight line.
inline constexpr float kNetGoalNear = 192, kNetGoalFar = 768;
// A training row's turn rates are read over this long, s (demo_rows.hpp).
inline constexpr double kNetTurnS = 0.1;

inline constexpr int kNetHeads = 5;
inline constexpr int kNetYawBins = 21, kNetPitchBins = 9;
inline constexpr std::array<int, kNetHeads> kNetHeadSizes = {9, 2, 2, kNetYawBins, kNetPitchBins};
inline constexpr int kNetOutputs = 9 + 2 + 2 + kNetYawBins + kNetPitchBins;

// The match kinds the view tells apart: `unknown` when the recording does not say.
enum class NetMode : uint8_t { unknown, duel, two, four, ffa };

// The match round the player as the view reads it.
struct NetMatch {
  NetMode mode = NetMode::unknown;
  bool scored = false;  // `lead` is known
  int lead = 0;         // his side's score less the best other side's
  double left_s = -1;   // the time left, s (below 0: not known)
  int rank = 0;         // his own place by frags among every player, 0 first (with `scored`)
  int players = 0;      // how many play (with `scored`)
  int own_lead = 0;     // his frags less the best other player's (with `scored`)
};

// A mode's name (`duel`, `2on2`, `4on4`, `ffa`, `unknown`), and the mode named so (false: none).
const char* net_mode_name(NetMode mode);
bool net_mode_of(std::string_view name, NetMode& out);

struct NetSelf {
  shooter::Vec3f origin, velocity;  // units, units/s
  float yaw = 0, pitch = 0;         // the view, degrees
  shooter::Vec3f goal_near, goal_far;
  NetMatch match;
};

// What hands do in one command.
struct NetAction {
  int forward = 0, side = 0;  // -1 back/left, 0, 1 ahead/right
  bool jump = false, attack = false;
  float yaw_rate = 0, pitch_rate = 0;  // degrees/s
};

// A head's pick each, in the heads' order.
struct NetLabels {
  std::array<int, kNetHeads> pick{};
};

// The turn rate a yaw bin or a pitch bin stands for, degrees/s.
float net_yaw_bin(int bin);
float net_pitch_bin(int bin);

// `self` in `world` as the net's input: `out` holds `kNetInputs` floats.
void net_view(const shooter::MoveWorld& world, const NetSelf& self, std::span<float> out);
NetLabels net_labels(const NetAction& action);
// `scores` (`kNetOutputs` floats, a net's output) as a command's worth of hands: each head's best.
NetAction net_action(std::span<const float> scores);
// The same with each head's pick DRAWN by its odds (a softmax of its scores) from `rng`, the turn
// the drawn bin's rate. The best alone freezes a body the net is unsure about (no key is often the
// likeliest single pick, while some key is likelier than none); drawn, it moves as people do.
NetAction net_draw(std::span<const float> scores, core::Rng& rng);

}  // namespace ge::shooterbots
