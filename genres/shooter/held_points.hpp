// POINTS HELD BY PRESSING: a flag in the world a side takes by standing at it and pressing the use
// key, again and again. Each press that counts moves it on; another side's presses first undo what
// was begun, and once enough are in, the point is theirs. Left alone for a while, what was begun
// slips back and the point stays its holder's. The game says who may press, from where, and what
// holding it is worth; it draws the flag from `held_share`.
//
// Deterministic: the caller's clock in ms, whole numbers.
//
// ge:summary A flag taken by pressing: presses counted by side, undone by the other, slipping back
// ge:keywords held-point capture-point flag press use-key take-over checkpoint slip held_press
// ge:keywords held_frame held_share neutral control-point
// ge:skill shooter
// ge:test tests/shooter_held_points_test.cpp
#pragma once

#include <cstdint>

namespace ge::shooter {

struct HeldPointRule {
  int32_t presses = 10;      // how many take it
  int32_t gap_ms = 0;        // a press sooner after the last one that counted does not count
  int32_t slip_ms = 5000;    // unpressed this long, what was begun is gone (0: it stays)
  bool freed_first = false;  // a held point is nobody's first, then takes as many presses again
};

struct HeldPoint {
  int32_t side = 0;      // who holds it (0: nobody)
  int32_t by = 0;        // whose presses are counted (0: none)
  int32_t presses = 0;   // how many
  int64_t last_ms = -1;  // when the last one counted (-1: none has)
};

enum class HeldChange : uint8_t {
  none,     // nothing (its own side pressed, or too soon)
  pressed,  // a step nearer
  undone,   // a step of another side's taken back
  freed,    // nobody's now (`freed_first`)
  taken,    // `side` holds it now
  slipped,  // what was begun is gone
};

// `side` (above 0) presses at `now_ms`.
HeldChange held_press(HeldPoint& p, const HeldPointRule& rule, int32_t side, int64_t now_ms);
// Once a frame: what was begun slips back when nobody has pressed for the rule's time.
HeldChange held_frame(HeldPoint& p, const HeldPointRule& rule, int64_t now_ms);
// How far the presses begun are, 0 to 1 (a flag's height, a bar).
float held_share(const HeldPoint& p, const HeldPointRule& rule);

}  // namespace ge::shooter
