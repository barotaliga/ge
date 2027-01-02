// THE NUMBERS THE GENERATION'S OWN RULES ARE WORKED OUT IN: its sine table, the angle from one
// place to another, its quick distance, its quotient and its one list of chance. All are whole
// numbers on engine/core/fixed_point.hpp. They are coarse, and a few are plainly off; the games'
// recordings play to their end only on these, so nothing here is made better.
//
// - `sine` and `cosine` know 8192 directions a turn, each worth the sine at its middle: no answer
//   is 0 or 1.
// - `quotient` gives up, and is the largest or the smallest number, as soon as the answer would
//   reach about 16384; core::div holds only what does not fit at all.
// - `angle_to` is an eighth of a turn for a place nearer than 1/128 of a unit, whichever way it
//   lies, and goes wrong when the shorter offset is 8192 units or more.
// - `Chance` walks one list of 256 numbers with two counters: one for what decides play, one for
//   looks and sounds, so that what is only heard or seen never changes a game.
//
// ge:summary Sine table, angle between places, quick distance, quotient and the list of chance
// ge:keywords sine cosine sine-table angle point-to-angle distance approximate quotient random
// ge:keywords chance two-counters angle_to rough_distance turn_step reset
// ge:skill gen1 determinism
// ge:test tests/gen1_numbers_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "core/fixed_point.hpp"

namespace ge::gen1 {

using core::Fixed;
using core::Turn;

inline constexpr uint32_t kTurnSteps = 8192;

Fixed sine_at(uint32_t step);  // step under kTurnSteps
// Which step of the table a direction falls in: never rounded up.
constexpr uint32_t turn_step(Turn a) { return a.raw >> 19; }
inline Fixed sine(Turn a) { return sine_at(turn_step(a)); }
Fixed cosine(Turn a);

// The two tables whole, for a check of their bits: 10240 sines (a turn and a quarter) and 2049
// angles for the slopes 0 to 1.
std::span<const int32_t> sine_table();
std::span<const uint32_t> slope_angles();

constexpr Fixed product(Fixed a, Fixed b) { return core::mul(a, b, core::Over::wrap); }
Fixed quotient(Fixed a, Fixed b);
constexpr Fixed size_of(Fixed a) { return a.raw < 0 ? -a : a; }

// The direction (dx, dy) points in; east is 0, north a quarter turn.
Turn angle_to(Fixed dx, Fixed dy);
// The longer offset and half the shorter: up to 12% more than the distance.
Fixed rough_distance(Fixed dx, Fixed dy);

class Chance {
 public:
  int play();  // 0 to 255, for what decides the game
  int look();  // 0 to 255, for what is only seen or heard
  int play_place() const { return play_; }
  void reset() { play_ = look_ = 0; }
  template <class Io>
  friend void describe(Io& io, Chance& v) {
    io(v.play_);
    io(v.look_);
  }

 private:
  uint8_t play_ = 0, look_ = 0;
};

}  // namespace ge::gen1
