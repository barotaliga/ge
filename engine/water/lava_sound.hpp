// LAVA'S SOUND, off the lake that is drawn (lava_rafts.hpp): what is heard is what is seen. A game
// calls `lava_bed_update` once a frame with the pools of a lake round the ear:
//
//   the bed     a rumble felt more than heard, the melt's slow glugging, and a hiss of gas and
//               heat, each as loud as the pool is near and wide and as the lake glows there now;
//               inside the lava the rumble closes over the ear and the rest goes dull;
//   crackle     the skin's small ticks, more of them the nearer and the livelier it is;
//   the events  a bubble's burst (a plop, or a blast for the great ones), a raft cracking, a body
//               going in: the ones the lake noted since the last frame, each where it happened.
//
// ge:summary Lava's sound: the rumble and hiss of a pool, its crackle, bursts, cracks, a plunge
// ge:keywords lava sound audio bed rumble hiss crackle burst blast plunge sizzle lava_bed_update
// ge:keywords hear_lava lava_targets lava_places play_lava_event lava-bank
// ge:skill water audio
// ge:test tests/water_lava_sound_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "audio/rack.hpp"
#include "audio/sound.hpp"
#include "audio/synth.hpp"
#include "core/prng.hpp"
#include "water/lava_rafts.hpp"

namespace ge::water {

// A pool of a lake: its box on the plan, its level, where it lies on the lake's tile
// (tile = world + offset; render/liquid.hpp's `lava_places` gives a frame's).
struct LavaPlace {
  std::array<double, 4> box{};  // x0, z0, x1, z1 (m)
  double level = 0;             // m
  double floor = -1e9;          // m: the lowest its lava reaches
  std::array<double, 2> offset{};
};

struct LavaEar {
  double x = 0, y = 0, z = 0;  // m
  double heading = 0;          // rad: 0 = +z, clockwise from above
};

struct LavaHearing {
  float level = 0;     // 0..1.5: how loud the pools are at the ear
  float pan = 0;       // -1 left .. 1 right
  float distance = 0;  // m: to the loudest pool
  float under = 0;     // 0..1: the ear inside it
};

LavaHearing hear_lava(const LavaLake& lake, std::span<const LavaPlace> places, const LavaEar& ear);

enum LavaLayer : uint8_t { kLavaRumble, kLavaGlug, kLavaHiss, kLavaLayers };
std::array<audio::LayerTarget, kLavaLayers> lava_targets(const LavaHearing& heard, float gain);

struct LavaBed {
  audio::Rack rack;
  core::Rng rng{1};
  int64_t heard = 0;     // the lake's events played so far
  bool started = false;  // false: what the lake did before is not played
};
LavaBed make_lava_bed(int bus, uint32_t seed = 1);

// This frame's bed, crackle and events; `dt` s since the last frame, `gain` the game's own.
LavaHearing lava_bed_update(LavaBed& bed, audio::Synth& synth, const LavaLake& lake,
                            std::span<const LavaPlace> places, const LavaEar& ear, float dt,
                            float gain = 1);

// The one-shots: "burst", "blast", "crack", "plunge".
extern const std::span<const audio::SoundDef> kLavaBank;
// `event` heard `distance` m off to the `pan` side.
void play_lava_event(audio::Synth& synth, const LavaEvent& event, double distance, float pan,
                     float under = 0, float gain = 1, int bus = 0);

}  // namespace ge::water
