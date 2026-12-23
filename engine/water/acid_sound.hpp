// THE ACID'S SOUND: a slime heard, driven by the same list of contacts and the same bursting
// bubbles its picture is (contacts.hpp, render/slime.hpp), and played on the synth (`audio/`).
//
//   hear_acid   WHAT IS HEARD at the ear, a pure function: the pool simmering under it by how near
//               it is, and what the acid is eating by how hard it bites and how far off it is.
//   the bed     four noise layers steered from that (`acid_targets`): the simmer's low gurgle, the
//               hiss of the gas coming off what is eaten, the bright fizz of the froth over it,
//               and the boil round a body. Each falls with the bite: a leap into slime sears, and a
//               body lying in it sizzles on.
//   one-shots   the BITE a thing meets as it goes in (a sear over a thick, low splash), and a
//               dome's BURST: a wet lip torn open, its hollow's note at its own size (the bigger,
//               the deeper), the drops falling back.
//
// ge:summary The acid's sound: the pool's simmer, the hiss and fizz of what it eats, bubble bursts
// ge:keywords slime acid sound audio hiss sizzle fizz simmer gurgle burst bubble blup bite sear
// ge:keywords hear_acid acid_targets acid_bed_update play_acid_burst play_acid_bite acid_bank
// ge:skill water audio
// ge:test tests/water_acid_sound_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "audio/rack.hpp"
#include "audio/sound.hpp"
#include "audio/synth.hpp"
#include "core/prng.hpp"
#include "water/contacts.hpp"

namespace ge::water {

// The ear, facing `heading` (0 = +z, clockwise from above).
struct AcidEar {
  double x = 0, y = 0, z = 0;  // m
  double heading = 0;
  double pool = 1e9;  // m: how far the nearest slime is (a game's own liquid query; 0 in it)
  double under = 0;   // 0..1: how far under the surface the ear is
};

struct AcidHearing {
  float simmer = 0;  // 0..1: the pool by itself
  float bite = 0;    // 0..1.5: what it is eating
  float sear = 0;    // 0..1.5: the share of that in its first seconds
  float pan = 0;     // -1 left .. 1 right: where that comes from
  float under = 0;
};

// `acid`: the look's bite (SlimeLook::acid). Every contact is taken, whatever body it is in: hand
// it the ones in slime.
AcidHearing hear_acid(std::span<const Contact> contacts, const AcidEar& ear, double acid = 1);

enum AcidLayer : uint8_t { kSimmer, kHiss, kFizz, kBoil, kAcidLayers };
extern const std::array<audio::LayerSpec, kAcidLayers> kAcidSpecs;
extern const std::array<float, kAcidLayers> kAcidGlides;
std::array<audio::LayerTarget, kAcidLayers> acid_targets(const AcidHearing& heard, float level = 1);

struct AcidBed {
  audio::Rack rack;
  core::Rng rng{1};
};
AcidBed make_acid_bed(int bus, uint32_t seed = 1);

// This frame: the layers steered, a bite for each thing that went in, the crackle over what is
// eaten and the pool's own small bubbles. `dt` the frame's length, s.
AcidHearing acid_bed_update(AcidBed& bed, audio::Synth& synth, std::span<const Contact> contacts,
                            const AcidEar& ear, float dt, double acid = 1, float level = 1);

// THE ONE-SHOTS, at a place seen from the ear.
extern const std::span<const audio::SoundDef> kAcidBank;
// A dome of `radius` m bursting.
void play_acid_burst(audio::Synth& synth, core::Rng& rng, const AcidEar& ear, double x, double y,
                     double z, double radius, int bus = 0, float level = 1);
// A thing going in.
void play_acid_bite(audio::Synth& synth, const AcidEar& ear, const Contact& contact,
                    double acid = 1, int bus = 0, float level = 1);

}  // namespace ge::water
