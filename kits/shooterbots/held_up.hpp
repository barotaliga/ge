// A BOT UNDER WAY, WATCHED: held up, it tries something else, each thing after the last has had
// its time; and a goal gone for too long is left.
//
// - **Getting on** is ground gained: `HeldRules::gained` units from where it last got on, or the
//   way left shorter than it has ever been by `nearer` seconds. Ground alone would call a bot that
//   walks in rounds a bot that gets on, so rounds are watched apart: the way left must grow
//   shorter within `rounds` seconds, whatever ground it covers.
// - **Held up** (`HeldDo`), in order: its FEET (a side step, a hop: `tries` times, a new side each
//   time, `HeldStep::side`), ANOTHER WAY (the first leg of this one barred for a while), ANOTHER
//   GOAL. Going in rounds starts at another way: its feet are not what is wrong.
// - **Pursued too long** (`longest`, or `stretch` times the way it was said to take when that is
// more):
//   another goal, however well its feet do. The caller leaves that goal alone for `leave` seconds
//   (GoalWeigher::leave_goal).
// - What must be waited for (a lift, a door on its way) is no hold-up: the caller says so
//   (`waits`) and the clocks stand, the last one but.
//
// ge:summary A bot under way watched: feet, another way, another goal; a goal gone for too long left
// ge:keywords bot-stuck held-up unstick going-in-rounds circles no-progress another-way another-goal
// ge:keywords goal-timeout give-up held_up
// ge:skill shooterbots bots
// ge:test tests/shooterbots_held_up_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

struct HeldRules {
  float gained = 48;    // units that count as ground gained
  float nearer = 0.5f;  // seconds the way left must shrink by to count (rounds)
  float held = 1;       // without ground gained this long: held up
  float each = 0.8f;    // each try of its feet has this long
  int32_t tries = 3;    // of its feet, before another way
  float another = 4;    // another way has this long to gain ground
  int32_t ways = 2;     // of them, before another goal
  float rounds = 12;    // without the way left growing shorter this long: it goes in rounds (0: not
                        // watched)
  float longest = 60;   // a goal pursued this long is left
  float stretch = 2;    // or this many times the way it was said to take, when that is more
  float give_up = 0;  // held up this long, whatever was tried: another way and another goal at once
  float leave = 30;   // seconds a goal given up is left alone
};

enum class HeldDo : uint8_t {
  go,            // on as it goes
  feet,          // a side step or a hop, while it says so
  another_way,   // once: bar this way for a while and ask again
  another_goal,  // once: leave this goal
};
const char* held_do_name(HeldDo d);

struct HeldStep {
  HeldDo what = HeldDo::go;
  int32_t side = 0;       // feet: -1 left, 1 right
  bool hop = false;       // feet: with a jump
  bool rounds = false;    // it went in rounds, not held up
  bool too_long = false;  // the goal was pursued too long
  bool bar_way = false;   // another goal: the way it was on is to be barred as well (`give_up`)
  float stood = 0;        // seconds since it last gained ground, for what a game tries sooner
};

class HeldUp {
 public:
  explicit HeldUp(HeldRules rules = {}) : rules_(rules) {}

  // One turn on the way to `goal` (the game's number; another than the last starts afresh) at
  // `at`, `left` seconds of way still to go (below 0: not known), `waits` while it stands for a
  // lift or a door.
  HeldStep see(float now, int32_t goal, Vec3f at, float left, bool waits = false);
  void let_go() { goal_ = -1; }  // no goal: the next `see` starts afresh

  [[nodiscard]] const HeldRules& rules() const { return rules_; }
  [[nodiscard]] float since() const { return began_; }  // when this goal was begun

 private:
  void begin(float now, int32_t goal, Vec3f at, float left);
  HeldStep other_way(float now, Vec3f at, bool rounds);

  HeldRules rules_;
  int32_t goal_ = -1;
  float seen_ = 0;      // the last turn
  float began_ = 0;     // on this goal
  float expected_ = 0;  // the way as it was said to be then
  Vec3f from_;          // where ground was last gained
  float gained_ = 0;    // when
  float least_ = -1;    // the shortest the way left has been, and when it last shrank
  float nearer_ = 0;
  float try_ = 0;                // when the last try began
  int32_t feet_ = 0, ways_ = 0;  // tries spent since the way last grew shorter
};

}  // namespace ge::shooterbots
