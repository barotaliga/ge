// THE GUN RANGE: a player stands still, aims at a wall far off and holds the trigger; what each
// gun did is counted and laid beside what the game it comes from does. It measures the whole gun
// as its rules fire it (the hand's timing, the muzzle, the spread, the damage), which a test of one
// function cannot: a spread applied twice, or a muzzle an arm's length off, shows here.
//
// - **A game plugs in** (`RangeHost`) with three calls: arm a gun, step the game once with the
//   trigger held or not, and say what the step fired (`RangeRound`: where a line met the wall, or
//   where a missile left and which way) and what it took from a body standing in the way.
// - **What it measures** (`RangeRead`): the rounds in a hold of `kRangeHold`, the gaps between
//   shots, where the rounds centre on the wall, how far the farthest lies from that centre and how
//   far they lie on the whole (root mean square), and the damage a shot does.
//   Spread is in thousandths: units off for each 1000 forward, so it reads the same at any wall.
// - **What it is held to** (`RangeGun`): the same numbers of the game itself, each measured on the
//   game running or worked out from its rules (`from` says which). `range_faults` names every one
//   that is off by more than chance and the game's own step allow.
//
// Any game's rules can be driven: nothing here knows a game, a server or a map. The labs
// `gun-range-<game>` are its users (labs/gun_range_report.hpp writes their tables).
//
// ge:summary The gun range: a game's guns fired at a far wall; rounds, rate, spread, damage read
// ge:keywords gun-range weapon-range spread-cone rate-of-fire rounds-per-second damage-per-shot
// ge:keywords muzzle-offset recoil pellets hitscan missile range-host range-gun compare-original
// ge:skill shooter
// ge:test tests/shooter_gun_range_test.cpp
#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::brush {
struct Map;
}  // namespace ge::brush

namespace ge::shooter {

inline constexpr double kRangeHold = 4.5;  // seconds the trigger is held for the count

// A gun's numbers, of ours as read or of the game's own.
struct RangeNumbers {
  int rounds = 0;                     // bullets, pellets or missiles in the hold
  float per_shot = 1;                 // rounds a shot, on the whole
  float gap = 0;                      // seconds between shots, on the whole
  float right = 0, up = 0;            // where the rounds centre on the wall, units from the aim
  float wide_right = 0, wide_up = 0;  // the farthest round from that centre, thousandths
  float rms_right = 0, rms_up = 0;    // root mean square off that centre, thousandths
  float damage_least = 0, damage_most = 0;  // what a shot takes from a body with no armour
};

// One gun: its name, the game's own numbers, and where those come from.
struct RangeGun {
  std::string name;
  RangeNumbers original;
  std::string from;  // "measured", "rules": the game run, or worked out from its rules
};

// Rounds one step fired: `at` where the line met the wall (`way` zero), or where a missile left
// and `way` its velocity. `count` rounds share the mark (a game may tell a blast's pellets as one);
// a gun that does not reach the wall is counted with none (`marked` false).
struct RangeRound {
  Vec3f at, way;
  int count = 1;
  bool marked = true;
};

// What one step did. `time` is the game's own clock, s.
struct RangeStep {
  double time = 0;
  std::vector<RangeRound> rounds;
  float damage = 0;  // taken from the body in the way
};

struct RangeHost {
  // The gun in hand, stocked and ready, the player on his mark; the body far off the line, or
  // close in front of him when `body`. False when it cannot be.
  std::function<bool(int gun, bool body)> arm;
  // One step with the trigger held or not. Both bodies are put back on their marks and healed.
  std::function<void(bool held, RangeStep& out)> step;
  Vec3f eye;             // where the player's eye stands
  Vec3f angles;          // his aim: pitch (down), yaw, roll, degrees
  float wall = 0;        // units ahead the marks are read at
  double step_time = 0;  // the longest the game's own step may delay a shot, s
};

// What the range read of one gun. `right` and `up` hold every mark on the wall, units from the aim.
struct RangeRead {
  bool ok = false;
  RangeNumbers ours;
  int shots = 0;  // the shots the spread is taken over
  std::vector<double> right, up;
};

// Fires gun `gun`: the hold, then on till `marks` rounds have been read (or a minute), then at the
// body for ten shots. A gun that never fires reads not ok.
RangeRead range_fire(RangeHost& host, int gun, int marks = 400);

// What is off: a sentence each, empty when the gun agrees. `n` rounds were read, so a centre or a
// root mean square may be off by chance; three and a half standard errors are let by.
std::vector<std::string> range_faults(const RangeGun& gun, const RangeRead& read,
                                      const RangeHost& host);

// THE RANGE AS A MAP, for a game that plays on one: a ledge the player stands on and, `kRangeWall`
// ahead of him, a wall wider and taller than any spread, nothing else (a pellet thrown low must not
// meet a floor on its way). Origins, a player's standing height over the ledge's top at z 0.
struct RangeBox {
  Vec3f lo, hi;
};
inline constexpr float kRangeWall = 1900;
inline constexpr RangeBox kRangeBoxes[] = {{{-256, -64, -32}, {96, 64, 0}},
                                           {{kRangeWall, -900, -900}, {kRangeWall + 32, 900, 900}}};
inline constexpr Vec3f kRangeMark = {0, 0, 24.125f};
inline constexpr Vec3f kRangeBody = {48, 0, 24.125f};    // the body in the way
inline constexpr Vec3f kRangeAway = {-200, 0, 24.125f};  // and out of it, behind him
// Boxes as a read map (kits/brush) with a start at each of `starts`; null with the reason.
std::shared_ptr<const brush::Map> box_map(std::span<const RangeBox> boxes,
                                          std::span<const Vec3f> starts, std::string* error);
// The range's own, a start on the mark and one behind.
std::shared_ptr<const brush::Map> range_map(std::string* error);

}  // namespace ge::shooter
