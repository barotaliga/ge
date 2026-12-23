// WHAT IS TO BE DONE IN A LEVEL, AS TEXT: a line a step, in order, for what the level's own links
// do not tell the bot that plays it (solo_player.hpp). Many levels need no more than `leave`.
//
// clang-format off
//   touch <who>              into it with his body: a place that does something, a thing on the floor
//   work <who>               set it going himself: a lever, a door, a wall to be shot down
//   slay <who>               until it is dead
//   stand <x y z>            be there
//   ride <who> to <x y z>    onto it, and off it where that is
//   clear [<who>]            fight whoever is left, until that has opened (no name: every foe dead)
//   leave [<who>]            the end: go through that way out (no name: the best to get to)
//   calm | loud | rush       the mood from here on: lets sleeping foes be; fights those in his sight
//                            (the mood he begins in); hurries past them all
//
// after which may come, in any order:
//   near <x y z>             which of several of one name; where to be while it is not there yet
//   from <x y z>             work and slay: from that place
//   stay <seconds>           stand: so long
//   later                    the level has none of that name when it begins
//
// <who> is a thing's name, or what it sets off, or its class. `#` begins a remark. A wrong word is
// refused with its line, and `solo_plan_lacks` says which name a level does not have before
// anything is played.
//
// clang-format on
//
// ge:summary A single-player level's steps as lines of text: read, refused with the line at fault
// ge:keywords solo plan steps table level-plan touch work slay ride clear leave stand campaign
// ge:keywords solo_plan solo_step
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_plan_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooterbots/solo_level.hpp"

namespace ge::shooterbots {

enum class SoloDo : uint8_t { touch, work, slay, stand, ride, clear, leave, mood };
enum class SoloMood : uint8_t { loud, calm, rush };
const char* solo_do_name(SoloDo d);

struct SoloStep {
  SoloDo what = SoloDo::leave;
  std::string who;
  Vec3f spot;  // stand, ride: where; else the step's `near`
  Vec3f from;  // work, slay: the place it is done from
  bool has_spot = false, has_from = false;
  bool later = false;
  float stay = 0;  // s
  SoloMood mood = SoloMood::loud;
  int line = 0;

  // Whether the thing goes by the step's name.
  [[nodiscard]] bool means(const SoloThing& t) const {
    return !who.empty() && (t.name == who || t.target == who || t.sort == who ||
                            (t.kind == SoloKind::exit && t.also == who));
  }
};

struct SoloPlan {
  std::vector<SoloStep> steps;
};

// `text` read into `out`. False with `error`, which names the line. A plan that does not say
// `leave` ends with one all the same.
bool solo_plan(std::string_view text, SoloPlan* out, std::string* error);

// The names of a plan that nothing in the level goes by (those said to come `later` left out).
std::vector<std::string> solo_plan_lacks(const SoloPlan& plan, std::span<const SoloThing> things);

}  // namespace ge::shooterbots
