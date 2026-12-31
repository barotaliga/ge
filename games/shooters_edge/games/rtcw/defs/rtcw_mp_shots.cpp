// Return to Castle Wolfenstein's multiplayer guns when they fire (rtcw_mp_shots.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer gun rows, the aim's shake, the head's box
// ge:keywords rtcw multiplayer shots damage spread stray headshot backstab
// ge:skill shooter classic
// ge:test tests/rtcw_mp_shots_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"

#include <algorithm>
#include <iterator>

#include "core/libm/libm.hpp"

namespace ge::classic {

using ge::shooter::Vec3f;

namespace {

constexpr RtcwGun kGuns[] = {
    {kRtcwMpWeaponKnife, 10, 0},      {kRtcwMpWeaponLuger, 18, 600},
    {kRtcwMpWeaponColt, 18, 800},     {kRtcwMpWeaponMp40, 14, 400},
    {kRtcwMpWeaponThompson, 18, 600}, {kRtcwMpWeaponSten, 14, 200},
    {kRtcwMpWeaponMauser, 80, 2000},  {kRtcwMpWeaponSniperrifle, 80, 700, true},
    {kRtcwMpWeaponVenom, 20, 600},
};

// A blast reaches as many units as it takes health in its middle.
constexpr RtcwCharge grenade(int32_t weapon) {
  return {.name = "grenade",
          .weapon = weapon,
          .blast = 250,
          .reach = 250,
          .speed = 900,
          .aside = 20,
          .burst_death = kRtcwDeathGrenadeSplash};
}

constexpr RtcwCharge kCharges[] = {
    grenade(kRtcwMpWeaponGrenadeLauncher),
    grenade(kRtcwMpWeaponGrenadePineapple),
    {.name = "dynamite",
     .weapon = kRtcwMpWeaponDynamite,
     .laid = true,
     .blast = 600,
     .reach = 600,
     .speed = 400,
     .aside = 20,
     .burst_death = kRtcwDeathDynamiteSplash},
    {.name = "rocket",
     .weapon = kRtcwMpWeaponPanzerfaust,
     .thrown = false,
     .blast = 400,
     .reach = 400,
     .speed = 2500,
     .aside = 10,
     .burst_death = kRtcwDeathRocketSplash,
     .strike_death = kRtcwDeathRocket},
    // Nobody holds one: a level lobs it (shooter_mortar).
    {.name = "mortar",
     .weapon = kRtcwMpWeaponMortar,
     .thrown = false,
     .blast = 250,
     .reach = 120,
     .burst_death = kRtcwDeathMortarSplash,
     .strike_death = kRtcwDeathMortar},
    // The lieutenant's marker: what it calls down is not its own burst.
    {.name = "smoke",
     .weapon = kRtcwMpWeaponSmokeGrenade,
     .blast = 140,
     .reach = 140,
     .speed = 900,
     .aside = 20},
};

}  // namespace

const RtcwCharge* rtcw_mp_charge(int32_t weapon) {
  for (const RtcwCharge& c : kCharges)
    if (c.weapon == weapon) return &c;
  return nullptr;
}

bool rtcw_mp_leaps(int32_t cause) {
  return rtcw_sp_leaps(cause) || cause == kRtcwDeathDynamite || cause == kRtcwDeathDynamiteSplash;
}

const RtcwGun* rtcw_mp_gun(int32_t weapon) {
  for (const RtcwGun& g : kGuns)
    if (g.weapon == weapon) return &g;
  return nullptr;
}

float rtcw_mp_shake(const RtcwGun& gun, int32_t aim_spread, bool in_air) {
  constexpr float kLeast = 0.15f, kJumping = 2;
  // The rifle without its scope is fired from the hip, however the player stands.
  if (gun.weapon == kRtcwMpWeaponMauser) return 1;
  if (in_air) return kJumping;
  return std::min(float(aim_spread) / 255.0f + kLeast, 1.0f);
}

bool rtcw_mp_finds_heads(int32_t cause) {
  static constexpr int32_t kFinders[] = {
      kRtcwMpWeaponLuger, kRtcwMpWeaponColt,   kRtcwMpWeaponMp40,       kRtcwMpWeaponThompson,
      kRtcwMpWeaponSten,  kRtcwMpWeaponMauser, kRtcwMpWeaponSniperrifle};
  return std::any_of(std::begin(kFinders), std::end(kFinders),
                     [&](int32_t w) { return rtcw_mp_weapon(w).death == cause; });
}

int32_t rtcw_mp_head_take(int32_t take) { return std::max(2 * take, 50); }

int32_t rtcw_mp_knife_damage(bool from_behind, int32_t luck) {
  return (from_behind ? 100 : 10) + luck;
}

Vec3f rtcw_mp_head_at(Vec3f view, float eye_height) {
  constexpr float kNods = 0.75f, kAhead = 5, kUp = 18;  // the head turns less than the eyes
  const float pitch = (view.x > 180 ? view.x - 360 : view.x) * kNods;
  const ge::shooter::ViewAxes held = ge::shooter::angle_vectors({pitch, view.y, view.z});
  return held.forward * kAhead + held.up * kUp + Vec3f{0, 0, eye_height / 2};
}

Vec3f rtcw_mp_recoil_step(float aside, int32_t since, float up_dice, float side_dice) {
  // Up at once, easing off and sinking back at the end; aside by thirds.
  constexpr double kEase = 2.5;
  constexpr float kClimb = 2, kJolt = 0.25f, kAside = 0.5f;
  const int32_t third = since / (kRtcwRecoilMs / 3);
  const auto climb = float(ge::core::libm::cos(kEase * since / kRtcwRecoilMs));
  const auto drift = float(ge::core::libm::cos(1.0 - third));
  return {-(kClimb * climb + kJolt * up_dice), kAside * (aside * drift + side_dice), 0};
}

}  // namespace ge::classic
