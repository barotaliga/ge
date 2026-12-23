// THE LAVA HEARD (engine/water/lava_sound.hpp) in a world: each lake's rumble, glugging and hiss,
// its skin's crackle, and every bubble that bursts, plate that cracks and body that goes in, where
// it is seen to happen. The engine places and measures the sound off the lake that is drawn; what
// the map adds is a wall between (duller by its level), how far off a pool is heard at all, and a
// paused game's silence.
//
// ge:summary Lava's sound on a classic map: a bed a lake, a wall between, the far fade, a pause
// ge:keywords lava-ear hear_lava_world hush_lava lava sound rumble burst crack pool-distance
// ge:skill audio shooter water
// ge:test tests/shooters_edge_lava_ear_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "audio/synth.hpp"
#include "brush/map.hpp"
#include "shooters_edge/client/acid_things.hpp"
#include "water/lava_sound.hpp"

namespace shooters_edge::client {

struct LavaEars {
  std::vector<ge::water::LavaBed> beds;  // one a lake
  ge::audio::Synth* synth = nullptr;     // where they play (null: silent)
  double gain = 0;                       // what the map lets through now, 0..1
  double want = 0;                       // and what it goes to
  double probe_s = -1e300;               // when that was last found
  double now_s = -1e300;
  double still_s = 0;  // how long the frame's clock has stood
};

// A lake and where it lies this frame (render/liquid.hpp's `lava_places`).
struct LavaHeardLake {
  const ge::water::LavaLake* lake = nullptr;
  std::vector<ge::water::LavaPlace> places;
};

// What one frame's lava sounds of.
struct LavaHeard {
  const ge::brush::Map* map = nullptr;
  std::span<const AcidPool> pools;  // the lava bodies, for the walls between
  std::span<const LavaHeardLake> lakes;
  double eye[3] = {0, 0, 0};
  double heading = 0;
  double now_s = 0;  // the frame's clock
  double dt = 0;     // the frame's own length, s
  float level = 1;
};

// How much of the nearest lava's sound reaches `eye` on `map`: 1 near and in the open, less behind
// a wall, 0 out of hearing.
double lava_through(const ge::brush::Map& map, std::span<const AcidPool> pools,
                    const double eye[3]);

// One frame on `synth`.
void hear_lava_world(LavaEars& ears, ge::audio::Synth& synth, const LavaHeard& heard);
// The beds torn down (the switch off, the world gone); nothing when they were silent.
void hush_lava(LavaEars& ears);

}  // namespace shooters_edge::client
