// THE DYING NERVES: what the muscles of a body do from the blow until they are only meat. A man
// who is shot does not turn to rope at once and does not wobble; what he does depends on where it
// hit him, and then the muscles let go one group after another.
//
// - HOW HE GOES (`Manner`): `drop`, every muscle off within a tenth of a second and the body down
//   where it stood; `topple`, stiff with the legs straight and the arms half raised, over like a
//   plank, slack a little after it lands; `fold`, bent round the wound with the knees giving way;
//   `buckle`, one leg gone and the body down over it; `reel`, driven back a step or two on legs
//   that still try to catch it; `thrown`, tumbling with the limbs half drawn in; `sag`, a slow
//   giving way with no blow at all.
// - LETTING GO. Each joint's `tone` runs out at its own time, knees and neck first, the left and
//   the right not together, so no body is ever left balanced on its knees.
// - TWITCHES. A second or so after, for a few seconds: short jerks (a tenth of a second) of one
//   muscle group here and another there, in uneven bursts, weaker and rarer until they stop. They
//   are pulls of a muscle on its joint, not a shake of the pose, so a hand flicks and falls back
//   under its own weight. A torn limb jerks once or twice as it flies.
// - A LAST BREATH: `breath` swells the chest a little and lets it go, for the skin to draw.
//
// Everything is drawn from the corpse's own seed: the same death twice is the same to the bit.
//
// ge:summary How a dying body's muscles let go: manners of death, tone, twitches, a last breath
// ge:keywords ragdoll nerves muscle tone manner death twitch myoclonus jerk fencing topple fold
// ge:keywords buckle reel slack breath agonal
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

enum class Manner : uint8_t { none, drop, topple, fold, buckle, reel, thrown, sag };

struct Muscle {
  double tone = 0;                // 0 slack .. 1 as strong as it gets
  double from = 0;                // the tone it starts from
  double hold_s = 0, fade_s = 0.1;  // let go after `hold_s`, over `fade_s`
  std::array<double, 3> want{};   // the angles it pulls to
  std::array<double, 3> now{};  // the angles it pulls to now, on their way to `want`
  double reach_s = 0.1;           // how long it takes to go to go to `want`
  double jerk = 0;                // a twitch now: share of the muscle's strength, signed (flex)
  double jerk_side = 0;
  double jerk_until = 0;
};

struct Nerves {
  Manner manner = Manner::none;
  double died = 0;             // the corpse's time at the blow
  double twitch_next = 0;      // when the next jerk comes
  double twitch_end = 0;       // and when they stop for good
  double twitch_force = 0;
  int32_t burst_left = 0;      // jerks left in this burst
  int32_t burst_part = -1;
  double breath_at = 0;        // when the last breath comes; 0 none
  double breath = 0;           // -1..1: the chest's swell now
  bool pulling = false;        // some muscle still does something
  std::array<Muscle, kMostParts> muscle;
};

struct Corpse;
struct Blow;

// Decides how `c` dies of `blow` on `part` and sets every muscle going. `manner` other than none
// is taken as it is.
void begin_dying(Corpse& c, const Blow& blow, int32_t part, Manner manner = Manner::none);

// Every muscle's tone, aim and twitch at the corpse's time, before a step of `dt`.
void run_nerves(Corpse& c, double dt);

// A limb just torn off at `part`: its muscles jerk.
void torn_nerves(Corpse& c, int32_t part);

const char* manner_name(Manner manner);

}  // namespace ge::ragdoll
