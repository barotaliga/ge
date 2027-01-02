// THE CAST OF A LEVEL: what kinds of thing there are, and the run of states each goes through. A
// state has a picture, a time in tics, an action done on entering it and the state after it. What a
// thing is doing IS its state; a state may last for ever, and one of no tics is passed through at
// once, its action done.
//
// An action may send its thing into another state. That one is entered whole, its action and all,
// before the first goes on, and the first then reads the clock it left.
//
// The lists of kinds and states are the game's, as are the actions past the kit's own
// (monster.hpp, missile.hpp). Every draw of `chance.play()` is part of the rules: recordings play
// to their end only when each is made, in its order.
//
// ge:summary Kinds and their runs of states, entered and counted down, and the making of a thing
// ge:keywords state states kind mobjinfo run action tic clock enter_state count_down make_body
// ge:keywords cast sound hook use_line random start thing
// ge:skill gen1
// ge:test tests/gen1_monster_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "gen1/level.hpp"
#include "gen1/noise.hpp"
#include "gen1/numbers.hpp"
#include "gen1/order.hpp"

namespace ge::gen1 {

struct Cast;
using Action = void (*)(Cast& cast, Body& body);

struct State {
  int picture = 0;  // the game's
  int ticks = kForEver;
  int next = kNone;  // none: the thing is gone when the time is up
  Action act = nullptr;
};

// Sounds are the game's numbers; 0 is none.
struct Kind {
  int health = 0;
  Fixed radius, height;
  uint32_t flags = 0;
  int speed = 0;  // units a step, for what walks
  int mass = 100;
  int pain = 0;      // chances in 256 that a hit hurts
  int reaction = 8;  // `Body::reaction` at the start
  // The first states of its runs; `first` is the one it is made in.
  int first = kNone, walk = kNone, strike = kNone, shoot = kNone;
  int hurt = kNone, die = kNone, torn = kNone;
  int wake_sound = 0, wake_sounds = 1;  // the first of several to draw from
  bool wakes_everywhere = false;        // heard as loud wherever it is
  int strike_sound = 0, idle_sound = 0, burst_sound = 0;
  // How far off its target counts as when it asks whether to shoot, from how far it is; `kNever`:
  // it does not. Null: as far as it is.
  int (*counts_as)(int distance) = nullptr;
};
inline constexpr int kNever = -1000000;

inline constexpr int kMostPlayers = 4;

struct Cast {
  Level* level = nullptr;
  Chance* chance = nullptr;
  Noise* noise = nullptr;
  std::vector<Actor>* turns = nullptr;  // what is made goes to its end
  std::span<const Kind> kinds;          // `Body::kind` is a place in it
  std::span<const State> states;
  std::array<int, kMostPlayers> players{kNone, kNone, kNone, kNone};  // their bodies
  bool no_wait = false;      // shoots without walking between
  bool no_reaction = false;  // what is made may shoot at once
  bool net_game = false;     // looks for a nearer player while it chases
  void* game = nullptr;
  void (*sound)(void* game, const Body& from, int sound, bool everywhere) = nullptr;
  // A walker met a line that has a kind: true when it took it, whether or not it opens.
  bool (*use_line)(void* game, int line, Body& by) = nullptr;

  const Kind& kind_of(const Body& b) const { return kinds[size_t(b.kind)]; }
  Body* target_of(const Body& b) const {
    return b.target == kNone ? nullptr : &level->bodies[size_t(b.target)];
  }
  void play(const Body& from, int number, bool everywhere = false) const {
    if (number != 0 && sound != nullptr) sound(game, from, number, everywhere);
  }
};

// Makes a thing in its kind's first state, whose action is not done. One draw. Its z is its
// floor's, for the caller to change.
Body& make_body(Cast& cast, int kind, Fixed x, Fixed y);

// False when the thing is gone: `state` was `kNone`, or the action removed it.
bool enter_state(Cast& cast, Body& body, int state);

// The end of a thing's turn: its clock, and the next state when it is up.
bool count_down(Cast& cast, Body& body);

// Takes 0 to 3 tics off a thing's clock, by a draw, so that things made together part.
void hurry(Cast& cast, Body& body);

}  // namespace ge::gen1
