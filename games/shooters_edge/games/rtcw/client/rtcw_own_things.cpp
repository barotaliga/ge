// The tables of our own things in Return to Castle Wolfenstein's places (rtcw_own_things.hpp).
//
// ge:summary The tables: the game's model files and weapon numbers, and the thing of ours for each
// ge:keywords rtcw own-things model-path weapon-number cr_items held-place
// ge:skill classic render
// ge:test tests/rtcw_own_things_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_own_things.hpp"

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

// A figure's hands hold it as made; on the floor it is longer by as much as this game's own are
// there, one that fits a hand by less.
constexpr float kLongGun = 1.5f, kHandGun = 1.2f;
// Boxes and gifts were made for floors as wide as an arena's: here they share a shelf and a table.
constexpr float kBox = 0.65f, kGift = 0.75f;

constexpr RtcwOwnThing gun(std::string_view file, std::string_view ours,
                           std::string_view flies = {}, float size = kLongGun) {
  return {.file = file, .lies = ours, .flies = flies, .size = size, .gun = true};
}

constexpr RtcwOwnThing kThings[] = {
    gun("models/weapons2/knife/knife.md3", "axe"),
    gun("models/weapons2/knife/pu_knife.md3", "axe"),
    gun("models/weapons2/knife2/knife2.md3", "axe"),
    gun("models/multiplayer/knife/knife.md3", "axe"),
    gun("models/weapons2/luger/luger.md3", "pistol", {}, kHandGun),
    gun("models/weapons2/luger/pu_luger.md3", "pistol", {}, kHandGun),
    gun("models/weapons2/silencer/silencer.md3", "pistol", {}, kHandGun),
    gun("models/weapons2/silencer/pu_silencer.md3", "pistol", {}, kHandGun),
    gun("models/weapons2/colt/colt.md3", "heavy_pistol", {}, kHandGun),
    gun("models/weapons2/colt/pu_colt.md3", "heavy_pistol", {}, kHandGun),
    gun("models/weapons2/colt2/colt2.md3", "heavy_pistol", {}, kHandGun),
    gun("models/weapons2/colt2/pu_colt2.md3", "heavy_pistol", {}, kHandGun),
    gun("models/weapons2/mp40/mp40.md3", "machine_gun"),
    gun("models/weapons2/mp40/pu_mp40.md3", "machine_gun"),
    gun("models/weapons2/thompson/thompson.md3", "submachine_gun"),
    gun("models/weapons2/thompson/pu_thompson.md3", "submachine_gun"),
    gun("models/weapons2/sten/sten.md3", "silent_gun"),
    gun("models/weapons2/sten/pu_sten.md3", "silent_gun"),
    gun("models/weapons2/fg42/fg42.md3", "automatic_rifle"),
    gun("models/weapons2/fg42/pu_fg42.md3", "automatic_rifle"),
    gun("models/weapons2/mauser/mauser.md3", "scoped_rifle"),
    gun("models/weapons2/mauser/pu_mauser.md3", "scoped_rifle"),
    gun("models/weapons2/mauser/pu_mauser_scope.md3", "scoped_rifle"),
    gun("models/multiplayer/mauser/mauser_pickup.md3", "scoped_rifle"),
    gun("models/weapons2/garand/garand.md3", "night_rifle"),
    gun("models/weapons2/garand/pu_garand.md3", "night_rifle"),
    gun("models/weapons2/panzerfaust/pf.md3", "rocket_launcher"),
    gun("models/weapons2/panzerfaust/pu_pf.md3", "rocket_launcher"),
    gun("models/weapons2/venom/venom.md3", "minigun"),
    gun("models/weapons2/venom/pu_venom.md3", "minigun"),
    gun("models/weapons2/flamethrower/flamethrower.md3", "flamethrower"),
    gun("models/weapons2/flamethrower/pu_flamethrower.md3", "flamethrower"),
    gun("models/weapons2/tesla/tesla.md3", "lightning_gun"),
    gun("models/weapons2/tesla/pu_tesla.md3", "lightning_gun"),
    gun("models/weapons2/grenade/grenade.md3", "hand_grenade", {}, 1),
    gun("models/weapons2/grenade/pu_grenade.md3", "hand_grenade", {}, 1),
    gun("models/weapons2/grenade/pineapple.md3", "iron_grenade", "shot_iron", 1),
    gun("models/weapons2/grenade/pu_pineapple.md3", "iron_grenade", {}, 1),
    gun("models/weapons2/dynamite/dynamite.md3", "planted_charge", {}, 1),
    gun("models/weapons2/dynamite/pu_dynamite.md3", "planted_charge", {}, 1),
    gun("models/multiplayer/dynamite/dynamite_3rd.md3", "planted_charge", {}, 1),

    // A match's planted charge, and the box of them on its floors.
    {.file = "models/multiplayer/dynamite/dynamite.md3",
     .lies = "charges_small",
     .flies = "shot_charge",
     .size = kBox},
    {.file = "models/ammo/dynamite.md3", .flies = "shot_charge"},
    {.file = "models/ammo/grenade1.md3", .flies = "shot_grenade"},
    {.file = "models/ammo/rocket/rocket.md3", .flies = "shot_rocket"},
#if SE_BUILT_Q2
    {.file = gc::kQ2HookFiles.hook, .flies = "shot_hook"},  // a match's grapple's (cr_grapple)
#endif

    {.file = "models/powerups/ammo/am9mm_s.md3", .lies = "bullets_small", .size = kBox},
    {.file = "models/powerups/ammo/am9mm_m.md3", .lies = "bullets_large", .size = kBox},
    {.file = "models/powerups/ammo/am9mm_l.md3", .lies = "bullets_large", .size = kBox},
    {.file = "models/powerups/ammo/am45cal_s.md3", .lies = "heavy_small", .size = kBox},
    {.file = "models/powerups/ammo/am45cal_m.md3", .lies = "heavy_large", .size = kBox},
    {.file = "models/powerups/ammo/am45cal_l.md3", .lies = "heavy_large", .size = kBox},
    {.file = "models/powerups/ammo/am792mm_s.md3", .lies = "rifle_small", .size = kBox},
    {.file = "models/powerups/ammo/am792mm_m.md3", .lies = "rifle_large", .size = kBox},
    {.file = "models/powerups/ammo/am792mm_l.md3", .lies = "rifle_large", .size = kBox},
    {.file = "models/powerups/ammo/am30cal_s.md3", .lies = "slugs_small", .size = kBox},
    {.file = "models/powerups/ammo/am30cal_m.md3", .lies = "slugs_large", .size = kBox},
    {.file = "models/powerups/ammo/am30cal_l.md3", .lies = "slugs_large", .size = kBox},
    {.file = "models/powerups/ammo/am127mm.md3", .lies = "belts_small", .size = kBox},
    {.file = "models/powerups/ammo/amcell.md3", .lies = "cells_small", .size = kBox},
    {.file = "models/powerups/ammo/amfuel.md3", .lies = "fuel_small", .size = kBox},
    {.file = "models/powerups/ammo/ampf.md3", .lies = "rockets_small", .size = kBox},
    {.file = "models/powerups/ammo/amgren_bag.md3", .lies = "bombs_small", .size = kBox},
    {.file = "models/powerups/ammo/amgrenus_bag.md3", .lies = "bombs_large", .size = kBox},
    {.file = "models/powerups/ammo/dynamite.md3", .lies = "charges_small", .size = kBox},

    {.file = "models/powerups/health/health_s.md3", .lies = "health_shard", .size = kGift},
    {.file = "models/powerups/health/health_m.md3", .lies = "health_medium", .size = kGift},
    {.file = "models/multiplayer/medpack/medpack_pickup.md3",
     .lies = "health_medium",
     .size = kGift},
    {.file = "models/powerups/health/health_l.md3", .lies = "health_large", .size = kGift},
    {.file = "models/powerups/health/health_b3.md3", .lies = "heal_bread", .size = kGift},
    {.file = "models/powerups/health/health_b2.md3", .lies = "heal_bread", .size = kGift * 0.8f},
    {.file = "models/powerups/health/health_b1.md3", .lies = "heal_bread", .size = kGift * 0.6f},
    {.file = "models/powerups/health/health_t3.md3", .lies = "heal_roast", .size = kGift},
    {.file = "models/powerups/health/health_t2.md3", .lies = "heal_roast", .size = kGift * 0.8f},
    {.file = "models/powerups/health/health_t1.md3", .lies = "heal_roast", .size = kGift * 0.6f},
    {.file = "models/powerups/armor/armor_body1.md3", .lies = "armour_medium"},
    {.file = "models/powerups/armor/armor_body2.md3", .lies = "armour_heavy"},
    {.file = "models/powerups/armor/armor_head1.md3", .lies = "guard_helm", .size = kGift},
};

// The held set's order, the shared window's (own_arsenal.hpp), and the numbers each place is held
// under in the two releases (0: not in that one).
struct Held {
  std::string_view ours;
  int32_t single[3], multi[3];
};
constexpr Held kHeld[] = {
    {"axe", {gc::kRtcwWeaponKnife, 0, 0}, {gc::kRtcwMpWeaponKnife, gc::kRtcwMpWeaponKnife2, 0}},
    {"pistol",
     {gc::kRtcwWeaponLuger, gc::kRtcwWeaponSilencer, 0},
     {gc::kRtcwMpWeaponLuger, gc::kRtcwMpWeaponSilencer, 0}},
    {"machine_gun", {gc::kRtcwWeaponMp40, 0, 0}, {gc::kRtcwMpWeaponMp40, 0, 0}},
    {"scoped_rifle",
     {gc::kRtcwWeaponMauser, gc::kRtcwWeaponSniperrifle, 0},
     {gc::kRtcwMpWeaponMauser, gc::kRtcwMpWeaponSniperrifle, 0}},
    {"automatic_rifle",
     {gc::kRtcwWeaponFg42, gc::kRtcwWeaponFg42scope, 0},
     {gc::kRtcwMpWeaponFg42, gc::kRtcwMpWeaponFg42scope, 0}},
    {"hand_grenade",
     {gc::kRtcwWeaponGrenadeLauncher, 0, 0},
     {gc::kRtcwMpWeaponGrenadeLauncher, 0, 0}},
    {"rocket_launcher", {gc::kRtcwWeaponPanzerfaust, 0, 0}, {gc::kRtcwMpWeaponPanzerfaust, 0, 0}},
    {"minigun", {gc::kRtcwWeaponVenom, 0, 0}, {gc::kRtcwMpWeaponVenom, 0, 0}},
    {"flamethrower", {gc::kRtcwWeaponFlamethrower, 0, 0}, {gc::kRtcwMpWeaponFlamethrower, 0, 0}},
    {"lightning_gun", {gc::kRtcwWeaponTesla, 0, 0}, {gc::kRtcwMpWeaponTesla, 0, 0}},
    {"heavy_pistol",
     {gc::kRtcwWeaponColt, gc::kRtcwWeaponAkimbo, 0},
     {gc::kRtcwMpWeaponColt, gc::kRtcwMpWeaponAkimbo, 0}},
    {"submachine_gun", {gc::kRtcwWeaponThompson, 0, 0}, {gc::kRtcwMpWeaponThompson, 0, 0}},
    {"night_rifle",
     {gc::kRtcwWeaponGarand, gc::kRtcwWeaponSnooperscope, 0},
     {gc::kRtcwMpWeaponGarand, gc::kRtcwMpWeaponSnooperscope, 0}},
    {"iron_grenade",
     {gc::kRtcwWeaponGrenadePineapple, 0, 0},
     {gc::kRtcwMpWeaponGrenadePineapple, 0, 0}},
    {"silent_gun", {gc::kRtcwWeaponSten, 0, 0}, {gc::kRtcwMpWeaponSten, 0, 0}},
    {"planted_charge",
     {gc::kRtcwWeaponDynamite, 0, 0},
     {gc::kRtcwMpWeaponDynamite, gc::kRtcwMpWeaponDynamite2, 0}},
};

bool same(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, [](char x, char y) {
    return std::tolower(static_cast<unsigned char>(x)) ==
           std::tolower(static_cast<unsigned char>(y));
  });
}

}  // namespace

std::span<const RtcwOwnThing> rtcw_own_things() { return kThings; }

const RtcwOwnThing* rtcw_own_thing(std::string_view file) {
  const auto* row =
      std::ranges::find_if(kThings, [&](const auto& t) { return same(t.file, file); });
  return row != std::end(kThings) ? row : nullptr;
}

int32_t rtcw_own_held(gc::RtcwRelease release, int32_t weapon) {
  if (weapon <= 0) return -1;
  for (size_t place = 0; place < std::size(kHeld); ++place) {
    const auto& numbers =
        release == gc::RtcwRelease::kSingle ? kHeld[place].single : kHeld[place].multi;
    if (std::ranges::find(numbers, weapon) != std::end(numbers)) return static_cast<int32_t>(place);
  }
  return -1;
}

std::string_view rtcw_own_held_name(int32_t place) {
  return place >= 0 && static_cast<size_t>(place) < std::size(kHeld)
             ? kHeld[static_cast<size_t>(place)].ours
             : std::string_view{};
}

}  // namespace shooters_edge::client
