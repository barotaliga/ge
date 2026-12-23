// THE SLIME HEARD (engine/water/acid_sound.hpp) in a world: the pool simmering under the ear, what
// the acid is eating, each thing going in and each bubble bursting, on the synth the world's room
// is heard on (room_ear.hpp). The world draws it from what its slimes hold this frame, so a
// recording and TV are heard as a game is.
//
// ge:summary The acid's sound on a classic map: the pool's distance probed, the bed, the bursts
// ge:keywords acid-ear pool_sound hear_acid_world hush_acid slime
// ge:keywords sound simmer hiss burst pool-distance
// ge:skill audio shooter water
// ge:test tests/shooters_edge_acid_ear_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "audio/synth.hpp"
#include "brush/map.hpp"
#include "brush/survey.hpp"
#include "core/prng.hpp"
#include "shooters_edge/client/acid_things.hpp"
#include "water/acid_sound.hpp"
#include "water/contacts.hpp"

namespace shooters_edge::client {

struct AcidEars {
  ge::water::AcidBed bed;
  ge::core::Rng rng{1};
  ge::audio::Synth* synth = nullptr;  // where the bed plays (null: silent)
  double pool = 1e9;                  // m: how far the nearest slime sounds
  double probe_s = -1e300;            // when that was last found
  double now_s = -1e300;
  double still_s = 0;  // how long the frame's clock has stood (a paused game falls silent)
};

struct AcidBurst {
  double at[3] = {0, 0, 0};  // world m
  double radius = 0;         // m
};

// What one frame's slimes sound of.
struct AcidHeard {
  const ge::brush::Map* map = nullptr;
  std::span<const AcidPool> pools;
  std::span<const ge::water::Contact> contacts;  // those in a slime
  std::span<const AcidBurst> bursts;
  double eye[3] = {0, 0, 0};
  double heading = 0;
  double now_s = 0;  // the frame's clock
  double dt = 0;     // the frame's own length, s (it runs on while the clock stands)
  double acid = 1;   // the look's bite
  float level = 1;
};

// The nearest pool of `pools` (a frame's, holding the map's `cell`s: slime or lava) to `eye` (world
// m), looked for up to `reach_m`: how far (0 in it, 1e9 when none is in reach) and whether a wall
// is between.
struct PoolSound {
  double distance = 1e9;
  bool behind = false;
};
PoolSound pool_sound(const ge::brush::Map& map, std::span<const AcidPool> pools,
                     ge::brush::Cell cell, const double eye[3], double reach_m);
// The same for the slimes as they sound: farther by half behind a wall.
double slime_distance(const ge::brush::Map& map, std::span<const AcidPool> pools,
                      const double eye[3]);

// One frame on `synth`.
void hear_acid_world(AcidEars& ears, ge::audio::Synth& synth, const AcidHeard& heard);
// The bed torn down (the switch off, the world gone); nothing when it was silent.
void hush_acid(AcidEars& ears);

}  // namespace shooters_edge::client
