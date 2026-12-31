// HOW A GUEST MONSTER COMES APART (defs/rtcw_worn_casts.hpp): into its own game's pieces, thrown
// as that game throws them (games/q1/defs/q1_monster_deaths.hpp, games/q2/defs/q2_gib_rules.hpp).
//
// ge:summary The pieces, speeds and spins a guest monster's body flies apart into
// ge:keywords rtcw classic-remix cr_monsters guest gibs pieces head blown-apart
// ge:skill classic shooter
// ge:test tests/rtcw_guest_scene_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "core/prng.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::client {

struct RtcwGuestGib {
  int32_t piece = 0;                 // of the guest's `pieces`
  ge::shooter::Vec3f at, way, spin;  // units, units a second, degrees a second
  float lasts_s = 0;
};

// The pieces of `guest`, whose character stood at `origin`, by `hard`: the damage that did it, or
// for one of Quake's how far under no health it was left. Empty for one that is not in this build.
std::vector<RtcwGuestGib> rtcw_guest_gibs(int32_t guest, ge::shooter::Vec3f origin, int32_t hard,
                                          ge::core::Rng& dice);

}  // namespace shooters_edge::client
