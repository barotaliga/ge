// WHAT THE SHOTS OF ANOTHER GAME'S WEAPONS DO TO THIS WORLD (rtcw_worn_shots.hpp): the lines they
// ask for, what a round leaves and breaks, the blows to a body and the flight of what is sent. Each
// game's shots (`games/q1/defs/q1_shots.hpp`, `games/q2/defs/q2_shots.hpp`,
// `games/q3/defs/q3_shots.hpp`) are fired over a host made of this (`rtcw_fire_quake`,
// `rtcw_fire_quake2`, `rtcw_fire_quake3`), so no shot is written here.
//
// - **A line** stops at the first thing it meets, in a match where the shooter saw it.
// - **A round lands** (`lands`): its mark, then a body takes the blow or what breaks is broken, and
//   the round that broke it goes on, as this game's own do. A guard's shield turns it away.
// - **The blows** of one shot to a body are gathered and dealt as one (`deal`).
//
// ge:summary Another game's shot in this game's world: lines, marks, breakage, blows and flights
// ge:keywords rtcw classic-remix worn-shots shot-host one-path lands deal cut launch
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "core/prng.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::server {

// What a line met, and the line.
struct RtcwWornMet {
  RtcwTrace met;
  ge::shooter::Vec3f from, to;
  bool body = false;
};

// One shot of `slot`'s, and the world as its host asks for it.
struct RtcwWornShot {
  using Vec = ge::shooter::Vec3f;
  using Met = RtcwWornMet;

  RtcwGameRules& r;
  const ge::classic::RtcwWornArm& arm;
  int32_t slot = 0;
  int32_t cause = 0;
  int32_t rounds = 1;  // of a held fire run's step
  Vec eye, view;       // the view in degrees
  ge::shooter::ViewAxes way;

  // The blows so far.
  struct Blow {
    int32_t entity = 0, damage = 0;
    Vec at;
  };
  std::array<Blow, 16> blows{};
  size_t bodies = 0;

  // A line past the entity `past`: the shooter himself unless he is out of it already.
  Met line(Vec from, Vec to, int32_t past) const;
  Met line(Vec from, Vec to) const { return line(from, to, slot); }
  static bool clear(const Met& m) { return m.met.fraction >= 1; }
  static Vec end(const Met& m) { return m.met.end; }

  float crandom() const { return float(ge::core::range(r.dice, -1, 1)); }
  float unit() const { return float(ge::core::range(r.dice, 0, 1)); }

  // The campaign's people hear a round pass.
  void heard(const Met& m) const;
  void mark(const Met& m) const;
  bool glances(const Met& m) const;  // off the shield of the one it met
  void add(int32_t body, int32_t damage, Vec at);
  // What it met is broken by `damage`: true when it gave way and the round goes on.
  bool breaks_through(const Met& m, int32_t damage) const;
  void lands(Met m, int32_t damage);
  // A rail's: struck and gone through, `past` and `from` moved for the next stretch.
  bool through(const Met& m, int32_t damage, int32_t& past, Vec& from);
  // A blade or a fist at what it met.
  void cut(const Met& m, int32_t damage) const;
  // The blows gathered, dealt.
  void deal();
  // The arm's missile from `start` at `speed` units a second, its own strike `strike`. Never out of
  // the far side of a wall the player stands against.
  void launch(Vec start, Vec speed, int32_t strike) const;
};

// The shot fired by its own game's code. A build without that game fires nothing.
void rtcw_fire_quake(RtcwWornShot& s);
void rtcw_fire_quake2(RtcwWornShot& s);
void rtcw_fire_quake3(RtcwWornShot& s);

}  // namespace shooters_edge::server
