// The thrown and rocket charges of Return to Castle Wolfenstein (rtcw_charges.hpp).
//
// ge:summary Return to Castle Wolfenstein's grenades, dynamite and rockets: throws, fuses, blasts
// ge:keywords rtcw grenade pineapple dynamite panzerfaust rocket throw fuse blast bounce
// ge:skill shooter classic
// ge:test tests/rtcw_missiles_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"

#include <algorithm>
#include <array>

namespace ge::classic {

using ge::shooter::Vec3f;

namespace {

constexpr std::array<RtcwCharge, 5> kCharges = {{
    {.name = "grenade",
     .weapon = kRtcwWeaponGrenadeLauncher,
     .blast = 100,
     .reach = 150,
     .burst_death = kRtcwDeathGrenadeSplash},
    {.name = "grenade",
     .weapon = kRtcwWeaponGrenadePineapple,
     .blast = 80,
     .reach = 300,
     .burst_death = kRtcwDeathGrenadeSplash},
    {.name = "dynamite",
     .weapon = kRtcwWeaponDynamite,
     .laid = true,
     .blast = 400,
     .reach = 400,
     .burst_death = kRtcwDeathDynamiteSplash},
    {.name = "rocket",
     .weapon = kRtcwWeaponPanzerfaust,
     .thrown = false,
     .blast = 200,
     .reach = 200,
     .speed = 1300,
     .burst_death = kRtcwDeathRocketSplash,
     .strike_death = kRtcwDeathRocket},
    // Nobody holds one: a level lobs it (shooter_mortar).
    {.name = "mortar",
     .weapon = kRtcwWeaponMortar,
     .thrown = false,
     .blast = 100,
     .reach = 120,
     .burst_death = kRtcwDeathMortarSplash,
     .strike_death = kRtcwDeathMortar},
}};

// The rocket the characters fire.
constexpr RtcwLoad kCastRocket{.strike = 100, .blast = 120, .reach = 120, .speed = 1000};

}  // namespace

const RtcwCharge* rtcw_sp_charge(int32_t weapon) {
  for (const RtcwCharge& c : kCharges)
    if (c.weapon == weapon) return &c;
  return nullptr;
}

RtcwLoad rtcw_sp_load(const RtcwCharge& charge, bool by_cast) {
  if (!charge.thrown && by_cast) return kCastRocket;
  const int32_t blast = charge.thrown && !by_cast ? 2 * charge.blast : charge.blast;
  return {charge.thrown ? 0 : charge.blast, blast, charge.reach, charge.speed};
}

int32_t rtcw_sp_fuse(const RtcwCharge& charge, int32_t held_ms) {
  constexpr int32_t kRocketMs = 20000, kUnlitMs = 2500, kStepMs = 5000, kHeldWorth = 5;
  if (!charge.thrown) return kRocketMs;
  const bool stepped = charge.laid;
  if (held_ms == 0) return stepped ? kStepMs : kUnlitMs;
  return stepped ? (held_ms * kHeldWorth / kStepMs + 1) * kStepMs : held_ms;
}

int32_t rtcw_blast_at(int32_t blast, float reach, float away, float fades) {
  reach = std::max(reach, 1.0f);
  if (away >= reach) return 0;
  if (fades > 0) return std::max(int32_t(float(blast) - fades * away), 0);
  return int32_t(double(blast) * (1.0 - double(away / reach)));
}

bool rtcw_sp_leaps(int32_t cause) {
  return cause == kRtcwDeathGrenade || cause == kRtcwDeathGrenadeSplash ||
         cause == kRtcwDeathRocket || cause == kRtcwDeathRocketSplash;
}

int32_t rtcw_sp_eased(int32_t damage, int32_t cause, int32_t skill) {
  static constexpr std::array<double, 3> kShare = {0.25, 0.75, 0.9};
  if (!rtcw_sp_leaps(cause)) return damage;
  const auto row = size_t(std::clamp<int32_t>(skill, 0, int32_t(kShare.size()) - 1));
  return int32_t(damage * kShare[row]);
}

Vec3f rtcw_scorch_way(Vec3f flight, Vec3f normal) {
  constexpr float kFlatFloor = 0.8f, kMeets = 0.3f, kMeetsFloor = 0.7f;
  const float enough = normal.z > kFlatFloor ? kMeetsFloor : kMeets;
  const Vec3f face = ge::shooter::length(normal) < 1 ? Vec3f{0, 0, 1} : normal;
  Vec3f way = flight * -1.0f;
  ge::shooter::normalize(way);
  constexpr int kMostSteps = 16;  // straight at the surface by then, whatever the flight
  for (int i = 0; i < kMostSteps && ge::shooter::dot(way, face) < enough; ++i) {
    way = way + face * 0.5f;
    ge::shooter::normalize(way);
  }
  return way;
}

}  // namespace ge::classic
