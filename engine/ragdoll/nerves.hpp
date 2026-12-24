// THE DYING NERVES: what the muscles of a body do from the blow until they are only meat. They
// only ever HOLD: a muscle is a brake on its joint, strong at the blow and gone soon after. It
// never pulls, so it never puts energy in, and nothing twitches, jerks or springs back.
//
// - HOW HE GOES (`Manner`) is only which joints give first and how long the rest hold: `drop`, all
//   off within a tenth of a second and the body down where it stood; `topple`, stiff all through,
//   over like a plank; `fold`, the waist and hips first, then the knees; `buckle`, one leg gone
//   and the body down over it; `reel`, driven back over legs that still hold; `thrown`, tumbling
//   and nearly slack; `sag`, strength running out slowly with no blow at all.
// - LETTING GO. Each joint's `tone` runs out at its own time, the left and the right not together,
//   so no body is left balanced on its knees. Once the head or the trunk has landed whatever still
//   holds lets go too: nobody lies propped up on his muscles.
// - WHAT HE CARRIES drops as the hand opens, now and then only when he is down.
//
// Everything is drawn from the corpse's own seed: the same death twice is the same to the bit.
//
// ge:summary How a dying body's muscles let go: manners of death as brakes on the joints
// ge:keywords ragdoll nerves muscle tone manner death brake hold topple fold buckle reel slack
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

enum class Manner : uint8_t { none, drop, topple, fold, buckle, reel, thrown, sag };

// A brake on its joint, no more: it holds the angle it died with until the weight on it is too
// much, and lets go.
struct Muscle {
  double tone = 0;                  // 0 slack .. 1 as strong as it gets
  double from = 0;                  // the tone it starts from
  double hold_s = 0, fade_s = 0.1;  // let go after `hold_s`, over `fade_s`
};

struct Nerves {
  Manner manner = Manner::none;
  double died = 0;       // the corpse's time at the blow
  double landed = -1;    // and when its head or trunk came down, below 0 not yet
  bool holding = false;  // some muscle, or a hand round what it carries, still holds
  std::array<Muscle, kMostParts> muscle;
};

struct Corpse;
struct Blow;

// Decides how `c` dies of `blow` on `part` and sets every muscle going. `manner` other than none
// is taken as it is.
void begin_dying(Corpse& c, const Blow& blow, int32_t part, Manner manner = Manner::none);

// Every muscle's tone at the corpse's time.
void run_nerves(Corpse& c);

// A limb just torn off at `part`: its muscles are slack.
void torn_nerves(Corpse& c, int32_t part);

const char* manner_name(Manner manner);

}  // namespace ge::ragdoll
