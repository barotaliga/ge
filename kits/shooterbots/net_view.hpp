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
//   106    his height over the floor below (to `kNetFallReach`) over 512; 107 his depth in liquid
//          (0 dry, 1/3 feet, 2/3 waist, 1 eyes)
//   108..117 THE MATCH (`NetMatch`, 0 when not known): the mode one of four, his side's lead over
//          20 (+-2) and known, the time left over 1200 s and known, his own rank 0 (first) to 1
//          (last) and his frags less the best other player's over 20 (some play to be first)
//   118..131 HIS ARMS (`NetArms`, 0 when not known): known, the weapons he carries (slots 2..8,
//          the axe always), shells, nails, rockets, cells and his health and armour over 100
//   132..156 HIS TEAM'S WORDS (`NetTalk`, `net_hear`): a mate's last status, alarm (danger, enemy,
//          safe, coming), timer (an item's seconds left) and plan (take, camp, free), each by age
//   157..196 THE PLACES HIS TEAM NAMED (`NetTalk::spots`, newest first, `kNetSpots` of them): a
//          place a line names (its place word, else its item word: "lost ra" is the red armour's
//          place lost, "mega safe" the mega's place safe, "going to ra" a mate on his way there)
//          as the caller found it on the map; each: said and fresh (30 s), the place along his
//          yaw, to its left and up over 1024 (+-2), what was said of it (ours: safe, took, a
//          report from there; lost; enemy; help; coming) and its age
// THE GROUND is why the view carries to maps it was never trained on: no input is a map's
// coordinate, every one is the shape of the place round the player as he faces it.
// THE MATCH: people play each mode, ahead or behind, early or late, differently; one net
// conditions on it. The map is no input: rows are kept a folder a map (bots_train.hpp).
// THE GOALS: where the player is `kNetGoalNear` and `kNetGoalFar` units on (a person's real later
// place, a bot's route); by distance, never time (a time tells the net a speed, and standing reads
// as waiting). The net learns HOW to get somewhere; the bot's planning picks where.
// THE ANSWER (`kNetOutputs` floats, five heads of scores side by side): the move keys as ONE pick
// of nine (3 x (forward + 1) + (side + 1)), jump (no, yes), FIRE (0 hold, 1..8 fire with that
// weapon slot: an instant switch rides the same command; a label not known is `kNetPickUnknown`,
// which training skips), the yaw's turn rate (21 bins: 0 and +-7.5 x 2^k deg/s, k 0..9) and the
// pitch's (9 bins: 0 and +-15 x 2^k, k 0..3). `net_labels` makes a command the picks, `net_action`
// takes each head's best (a rate the mean of its best bin and its two neighbours), `net_draw` draws
// each by its odds. Pure, deterministic (floats, core's libm), allocation-free.
//
// ge:summary The trained bot's view and answer: 197 inputs from a place in a map, five output heads
// ge:keywords net-view net_view net_labels net_action features labels heads rays floor-drop goal
// ge:keywords hindsight yaw-rate bins bot-ml imitation behaviour-cloning training-row head-room
// ge:keywords match-mode duel 2on2 4on4 ffa score-difference time-left
// ge:keywords slope height-grid ledge liquid hazard map-independent fall-height liquid-depth rank
// ge:keywords fire weapon-choice arms ammo teamsay team-words net_hear
// ge:keywords said-place place-lost place-safe net_spot_of
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "core/prng.hpp"
#include "shooter/world.hpp"
#include "shooterbots/team_talk.hpp"

namespace ge::shooterbots {

inline constexpr uint32_t kNetViewVersion = 9;
inline constexpr int kNetRays = 24;
inline constexpr int kNetDrops = 8;
inline constexpr int kNetGridSide = 5;
inline constexpr float kNetGridStep = 64, kNetGridDepth = 192;
inline constexpr int kNetMatchInputs = 10;
inline constexpr int kNetArmsInputs = 14;
inline constexpr int kNetTalkInputs = 25;
inline constexpr int kNetSpots = 4;  // the places named kept (newest first)
inline constexpr int kNetSpotInputs = kNetSpots * 10;
inline constexpr int kNetInputs = 6 + kNetRays + 2 * kNetDrops + 6 + 4 +
                                  2 * kNetGridSide * kNetGridSide + 2 + kNetMatchInputs +
                                  kNetArmsInputs + kNetTalkInputs + kNetSpotInputs;
// How long a mate's words count, s: a status or an alarm, a plan, a timer.
inline constexpr double kNetTalkFreshS = 30, kNetPlanFreshS = 60, kNetTimerFreshS = 120;
inline constexpr float kNetFallReach = 2048;
inline constexpr float kNetRayReach = 768;
inline constexpr float kNetDropNear = 64, kNetDropFar = 192, kNetDropReach = 256;
// How far off the two goals are, units in a straight line.
inline constexpr float kNetGoalNear = 192, kNetGoalFar = 768;
// A training row's turn rates are read over this long, s (demo_rows.hpp).
inline constexpr double kNetTurnS = 0.1;

inline constexpr int kNetHeads = 5;
inline constexpr int kNetYawBins = 21, kNetPitchBins = 9;
inline constexpr int kNetWeaponSlots = 8;  // the classic number keys: 1 the axe .. 8 the arc
inline constexpr int kNetFirePicks = 1 + kNetWeaponSlots;
inline constexpr std::array<int, kNetHeads> kNetHeadSizes = {9, 2, kNetFirePicks, kNetYawBins,
                                                             kNetPitchBins};
inline constexpr int kNetOutputs = 9 + 2 + kNetFirePicks + kNetYawBins + kNetPitchBins;
// A label a recording does not tell (the weapon fired with, from a recording without stats).
inline constexpr int kNetPickUnknown = 255;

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

// What the player carries, as the view reads it.
struct NetArms {
  bool known = false;
  uint8_t owned = 0;  // bit k - 2 for weapon slot k (2..8); the axe (1) is always carried
  int shells = 0, nails = 0, rockets = 0, cells = 0, health = 0, armour = 0;
};

// What his team last said, as `net_hear` keeps it (times on the caller's clock; below 0 never).
struct NetTalk {
  enum class Alarm : uint8_t { none, danger, enemy, safe, coming };
  enum class Timed : uint8_t { other, quad, pent, armour, mega };
  double status_t = -1, alarm_t = -1, timer_t = -1, plan_t = -1;
  int health = -1, armour = -1, ammo = -1, secs = -1, enemies = -1;
  bool rl = false, lg = false, quad_on = false, power = false;
  Alarm alarm = Alarm::none;
  Timed timed = Timed::other;
  Plan plan = Plan::none;
  // A place a line named, found on the map by the caller, and what was said of it.
  enum class Spot : uint8_t { ours, lost, enemy, help, coming };
  struct Named {
    shooter::Vec3f at;
    double t = -1;  // when said (below 0: none)
    Spot spot = Spot::ours;
  };
  std::array<Named, kNetSpots> spots{};  // newest first
};

// What a line says of the place it names (`ours` for safe, took and a report from there; `lost`
// for a place lost to the enemy; ...), false when it says nothing of one (a status alone, a plan).
bool net_spot_of(const Said& said, NetTalk::Spot& out);

// A mate's line, read (`TeamWords::parse_say`), kept in `talk` as said at `t`. A status rides any
// line that carries one (a report, a call for help); the kinds that say nothing the view reads
// are let go. `at`: the place the line names, found on the map by the caller (its place word,
// else its item word); null when it names none or the map has no such place.
void net_hear(NetTalk& talk, const Said& said, double t, const shooter::Vec3f* at = nullptr);

struct NetSelf {
  shooter::Vec3f origin, velocity;  // units, units/s
  float yaw = 0, pitch = 0;         // the view, degrees
  shooter::Vec3f goal_near, goal_far;
  NetMatch match;
  NetArms arms;
  NetTalk talk;
  double now = 0;  // the clock `talk`'s times are on
};

// What hands do in one command.
struct NetAction {
  int forward = 0, side = 0;  // -1 back/left, 0, 1 ahead/right
  bool jump = false;
  int fire = 0;  // 0 holds fire, 1..8 fires with that weapon slot, -1 fires with one not known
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
