// ANOTHER GAME'S ITEMS IN QUAKE III ARENA'S PLACES (classic remix's `cr_items`, the server's
// `sv_wear`): what each of Quake III Arena's armours, health items, ammunition boxes and power-ups
// gives and how it looks when the rules wear Quake's or Quake II's things, so the rules, the
// client's prediction of a pickup and the window all read one table.
//
// - **Armour** takes the worn game's own rule (`Q3ArmourRule`). The armour a player wears is kept
//   by its tier in the player state's `kQ3StatArmourTier` (1 the weakest; 0: Quake III Arena's
//   own pooled armour, or none), so a blow takes that tier's share and the client can tell what a
//   pickup would do. Quake's: the yellow (150, 60%) in the combat armour's place and the red (200,
//   80%) in the heavy armour's; a better armour replaces the worn one outright, and a shard (Quake
//   has none, so it keeps its own look) adds its 5 at the worn armour's share up to that armour's
//   value. Quake II's: the combat armour and the body armour in their places and its shard in the
//   shard's, joined by Quake II's take rule (games/q2/defs/q2_body.hpp). Neither drains over time.
// - **Health** and **ammunition**: the worn game's points and rounds for the item in that place
//   (a box goes to the slot it fills, whatever weapon the slot now holds); `over` lets it pass the
//   player's most, as the small and mega health do.
// - **Ours** (`cr_items se`, classic/own_arsenal.hpp's numbers): the armour pools as Quake III
//   Arena's does, which is our own rule too, so its rows name no tier; a box of our rockets feeds
//   both launchers (`also`) and one of our cells all three guns that burn them; each kind of
//   ammunition is carried up to our own most, and a weapon of ours lies with our own rounds.
// - **A lender's** (classic/lent_things.hpp; games/q3/server/q3_lent_wear.hpp makes its table at
// run
//   time): every piece onto one count up to its own most, the best piece's share worn.
// - **Power-ups** and **weapons** of the other games keep their seconds and rounds; only their
// looks change.
//
// A place with no row keeps Quake III Arena's own item. `model` "-" keeps the item's own look.
//
// ge:summary Another game's armour, health, ammunition and looks in Quake III Arena's item places
// ge:keywords q3 remix cr_items sv_wear worn-items armour-tier armour-rule quake-armour
// ge:keywords own-arsenal kq3wornown quake2-armour health-amount ammo-amount
// ge:keywords item-looks q3_worn_item
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_worn_items_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/classic/own_arsenal.hpp"
#if defined(SE_BUILT_Q1) && SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_body.hpp"
#endif
#if defined(SE_BUILT_Q2) && SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_body.hpp"
#endif

namespace ge::classic {

// How the armour adds up: the better one replacing the worn (Quake's), Quake II's take rule, or
// every piece onto one count (Quake III Arena's, and ours); a lender's (`lent`): onto one count
// too, at the lender's own share and most.
enum class Q3ArmourRule : uint8_t { quake, quake2, pooled, lent };

// One of Quake III Arena's item places as another game fills it.
struct Q3WornItem {
  std::string_view class_name;  // the place: the map entity's class
  int32_t amount = 0;           // points or rounds (0: the item's own)
  int32_t tier = -1;            // an armour's tier (0: a shard); -1 not an armour
  bool over = false;            // health past the player's most
  std::string_view model = "-";
  int32_t skin = 0;      // the model's picture
  int32_t lift = 0;      // how far its origin stands from where Quake III Arena's would, units
  int32_t most = 0;      // the rounds carried of what it gives (0: the game's own most)
  int16_t also[2] = {};  // the other weapons' rounds it fills by as many (0: none)
};

struct Q3WornItems {
  std::string_view id;  // the game whose things these are
  Q3ArmourRule armour = Q3ArmourRule::quake;
  std::span<const Q3WornItem> items;
  int32_t weapon_lift = 0;  // a weapon lying on the map, as a row's `lift`
  // The lender's rule: the share of a blow each tier takes, and the most armour worn.
  float takes[4] = {};
  int32_t armour_most = 0;
};

// The row filling `class_name`'s place, or null (the item's own).
constexpr const Q3WornItem* q3_worn_item(const Q3WornItems* worn, std::string_view class_name) {
  if (worn == nullptr) return nullptr;
  for (const Q3WornItem& it : worn->items)
    if (it.class_name == class_name) return &it;
  return nullptr;
}

// The share of a blow armour of `tier` takes under `worn`'s rule.
constexpr float q3_worn_armour_share(const Q3WornItems& worn, int32_t tier) {
  if (tier < 1 || tier > 3) return 0;
  if (worn.armour == Q3ArmourRule::lent) return worn.takes[tier];
#if defined(SE_BUILT_Q2) && SE_BUILT_Q2
  if (worn.armour == Q3ArmourRule::quake2) return kQ2Armours[tier].normal;
#endif
#if defined(SE_BUILT_Q1) && SE_BUILT_Q1
  if (worn.armour == Q3ArmourRule::quake) return kQ1Armours[tier].share;
#endif
  return 0;
}

// The armour worn after `it` (an armour row) is picked up over `tier` holding `count`.
struct Q3WornArmour {
  int32_t tier = 0, count = 0;
  bool taken = false;
};
constexpr Q3WornArmour q3_worn_armour_take(const Q3WornItems& worn, int32_t tier, int32_t count,
                                           const Q3WornItem& it) {
  if (worn.armour == Q3ArmourRule::lent) {
    if (count >= worn.armour_most) return {tier, count, false};
    const int32_t sum = count + it.amount;
    const int32_t at = it.tier > tier ? it.tier : tier;
    return {at > 0 ? at : 1, sum < worn.armour_most ? sum : worn.armour_most, true};
  }
#if defined(SE_BUILT_Q2) && SE_BUILT_Q2
  if (worn.armour == Q3ArmourRule::quake2) {
    const Q2Armour now = q2_take_armour(tier, count, it.tier);
    return {now.tier, now.count, now.taken};
  }
#endif
#if defined(SE_BUILT_Q1) && SE_BUILT_Q1
  if (worn.armour == Q3ArmourRule::quake) {
    if (it.tier == 0) {  // a shard: onto the worn armour, green's when none
      const int32_t at = tier > 0 ? tier : 1;
      if (count >= kQ1Armours[at].value) return {tier, count, false};
      const int32_t sum = count + it.amount;
      return {at, sum < kQ1Armours[at].value ? sum : kQ1Armours[at].value, true};
    }
    if (!q1_takes_armour(tier, count, it.tier)) return {tier, count, false};
    return {it.tier, kQ1Armours[it.tier].value, true};
  }
#endif
  return {tier, count, false};
}

#if defined(SE_BUILT_Q1) && SE_BUILT_Q1
// Quake's things: its health boxes and ammunition boxes are brush models, its armour one model
// with a picture a tier; they stand on the floor where Quake III Arena's float 15 over it, and the
// artifacts 24 over it.
inline constexpr int32_t kQ3AsQuakeLift = -15, kQ3AsQuakePowerLift = 9;
inline constexpr Q3WornItem kQ3WornQuakeItems[] = {
    {"item_armor_shard", 5, 0},
    {"item_armor_combat", 150, 2, false, "progs/armor.mdl", 1, kQ3AsQuakeLift},
    {"item_armor_body", 200, 3, false, "progs/armor.mdl", 2, kQ3AsQuakeLift},
    {"item_health_small", kQ1HealthSmall, -1, false, "maps/b_bh10.bsp", 0, kQ3AsQuakeLift},
    {"item_health", kQ1HealthPlain, -1, false, "maps/b_bh25.bsp", 0, kQ3AsQuakeLift},
    {"item_health_large", kQ1HealthPlain, -1, false, "maps/b_bh25.bsp", 0, kQ3AsQuakeLift},
    {"item_health_mega", kQ1HealthMega, -1, true, "maps/b_bh100.bsp", 0, kQ3AsQuakeLift},
    // By the slot each box fills: the shotgun's and the super shotgun's shells, the grenade and
    // rocket launchers' rockets, the lightning gun's cells, the nailguns' nails.
    {"ammo_bullets", 20, -1, false, "maps/b_shell0.bsp", 0, kQ3AsQuakeLift},
    {"ammo_shells", 20, -1, false, "maps/b_shell0.bsp", 0, kQ3AsQuakeLift},
    {"ammo_grenades", 5, -1, false, "maps/b_rock0.bsp", 0, kQ3AsQuakeLift},
    {"ammo_rockets", 5, -1, false, "maps/b_rock0.bsp", 0, kQ3AsQuakeLift},
    {"ammo_lightning", 6, -1, false, "maps/b_batt0.bsp", 0, kQ3AsQuakeLift},
    {"ammo_slugs", 25, -1, false, "maps/b_nail0.bsp", 0, kQ3AsQuakeLift},
    {"ammo_cells", 25, -1, false, "maps/b_nail0.bsp", 0, kQ3AsQuakeLift},
    {"item_quad", 0, -1, false, "progs/quaddama.mdl", 0, kQ3AsQuakePowerLift},
    {"item_enviro", 0, -1, false, "progs/suit.mdl", 0, kQ3AsQuakePowerLift},
    {"item_invis", 0, -1, false, "progs/invisibl.mdl", 0, kQ3AsQuakePowerLift},
};
inline constexpr Q3WornItems kQ3WornQuake{"q1", Q3ArmourRule::quake, kQ3WornQuakeItems,
                                          kQ3AsQuakeLift};
#endif

#if defined(SE_BUILT_Q2) && SE_BUILT_Q2
// Quake II's things stand as Quake III Arena's do, 15 over the floor.
inline constexpr Q3WornItem kQ3WornQuake2Items[] = {
    {"item_armor_shard", kQ2ArmourShard, 0, false, "models/items/armor/shard/tris.md2"},
    {"item_armor_combat", 50, 2, false, "models/items/armor/combat/tris.md2"},
    {"item_armor_body", 100, 3, false, "models/items/armor/body/tris.md2"},
    {"item_health_small", kQ2HealthStim, -1, true, "models/items/healing/stimpack/tris.md2"},
    {"item_health", kQ2HealthMedium, -1, false, "models/items/healing/medium/tris.md2"},
    {"item_health_large", kQ2HealthLarge, -1, false, "models/items/healing/large/tris.md2"},
    {"item_health_mega", kQ2HealthMega, -1, true, "models/items/mega_h/tris.md2"},
    // By the slot each box fills: the machinegun's and the chaingun's bullets, the super
    // shotgun's shells, the hyperblaster's cells; the BFG keeps the arena's box (its shot costs
    // one).
    {"ammo_bullets", kQ2AmmoBullets, -1, false, "models/items/ammo/bullets/medium/tris.md2"},
    {"ammo_shells", kQ2AmmoShells, -1, false, "models/items/ammo/shells/medium/tris.md2"},
    {"ammo_grenades", kQ2AmmoGrenades, -1, false, "models/items/ammo/grenades/medium/tris.md2"},
    {"ammo_rockets", kQ2AmmoRockets, -1, false, "models/items/ammo/rockets/medium/tris.md2"},
    {"ammo_lightning", kQ2AmmoBullets, -1, false, "models/items/ammo/bullets/medium/tris.md2"},
    {"ammo_slugs", kQ2AmmoSlugs, -1, false, "models/items/ammo/slugs/medium/tris.md2"},
    {"ammo_cells", kQ2AmmoCells, -1, false, "models/items/ammo/cells/medium/tris.md2"},
    {"item_quad", 0, -1, false, "models/items/quaddama/tris.md2"},
    {"item_enviro", 0, -1, false, "models/items/enviro/tris.md2"},
};
inline constexpr Q3WornItems kQ3WornQuake2{"q2", Q3ArmourRule::quake2, kQ3WornQuake2Items, 0};
#endif

// Ours, at the numbers they have in every game. `model` is ours by name (classic/own_items.hpp's
// and own_weapons.hpp's), no file of the game's; a weapon lies as the one in its slot.
namespace own_detail {
constexpr int16_t kBothLaunchers[2] = {4, 5};  // kQ3GrenadeLauncher, kQ3RocketLauncher
constexpr int16_t kCellGuns[3] = {6, 8, 9};    // kQ3LightningGun, kQ3PlasmaGun, kQ3Bfg
// `boxes`: a large one holds two.
consteval Q3WornItem own_box(std::string_view place, OwnAmmoKind kind, std::string_view name,
                             int32_t boxes = 1, int16_t also = 0, int16_t third = 0) {
  return {.class_name = place,
          .amount = own_ammo(kind)->box * boxes,
          .model = name,
          .most = own_ammo(kind)->most,
          .also = {also, third}};
}
consteval Q3WornItem own_found(std::string_view place, std::string_view name) {
  const OwnArm& a = *own_arm(name);
  return {.class_name = place, .amount = a.found_with, .most = own_ammo(a.ammo)->most};
}
consteval Q3WornItem own_healing(std::string_view place, std::string_view name) {
  const OwnHealthRow& h = *own_health(name);
  return {.class_name = place, .amount = h.points, .over = h.limit > kOwnHealthFull, .model = name};
}
// A power keeps the seconds this game gives it, and a pack's box its rounds.
consteval Q3WornItem own_power(std::string_view place, std::string_view name) {
  return {.class_name = place, .model = name};
}
consteval Q3WornItem own_plate(std::string_view place, std::string_view name) {
  return {.class_name = place, .amount = own_armour(name)->points, .model = name};
}
}  // namespace own_detail

inline constexpr Q3WornItem kQ3WornOwnItems[] = {
    own_detail::own_plate("item_armor_shard", "armour_shard"),
    own_detail::own_plate("item_armor_combat", "armour_light"),
    own_detail::own_plate("item_armor_body", "armour_medium"),
    own_detail::own_healing("item_health_small", "health_shard"),
    own_detail::own_healing("item_health", "health_medium"),
    own_detail::own_healing("item_health_large", "health_large"),
    own_detail::own_healing("item_health_mega", "health_mega"),
    own_detail::own_power("item_quad", "power_damage"),
    own_detail::own_power("item_enviro", "power_suit"),
    own_detail::own_power("item_haste", "power_haste"),
    own_detail::own_power("item_invis", "power_veil"),
    own_detail::own_power("item_regen", "power_regen"),
    own_detail::own_power("item_flight", "power_flight"),
    own_detail::own_power("holdable_teleporter", "carry_door"),
    own_detail::own_power("holdable_medkit", "carry_case"),
    // Team Arena's keep every number they have there.
    own_detail::own_power("holdable_kamikaze", "power_keg"),
    own_detail::own_power("holdable_portal", "carry_door"),
    own_detail::own_power("holdable_invulnerability", "power_ward"),
    own_detail::own_power("item_scout", "trait_scout"),
    own_detail::own_power("item_guard", "trait_guard"),
    own_detail::own_power("item_doubler", "power_double"),
    own_detail::own_power("item_ammoregen", "trait_feed"),
    own_detail::own_power("ammo_nails", "nails_small"),
    own_detail::own_power("ammo_mines", "mines_small"),
    own_detail::own_power("ammo_belt", "belts_small"),
    own_detail::own_box("ammo_bullets", OwnAmmoKind::bullets, "bullets_small"),
    own_detail::own_box("ammo_shells", OwnAmmoKind::shells, "shells_small"),
    own_detail::own_box("ammo_grenades", OwnAmmoKind::rockets, "rockets_small", 1,
                        own_detail::kBothLaunchers[1]),
    own_detail::own_box("ammo_rockets", OwnAmmoKind::rockets, "rockets_small", 1,
                        own_detail::kBothLaunchers[0]),
    own_detail::own_box("ammo_lightning", OwnAmmoKind::cells, "cells_small", 1,
                        own_detail::kCellGuns[1], own_detail::kCellGuns[2]),
    own_detail::own_box("ammo_slugs", OwnAmmoKind::slugs, "slugs_small"),
    own_detail::own_box("ammo_cells", OwnAmmoKind::cells, "cells_small", 1,
                        own_detail::kCellGuns[0], own_detail::kCellGuns[2]),
    own_detail::own_box("ammo_bfg", OwnAmmoKind::cells, "cells_large", 2, own_detail::kCellGuns[0],
                        own_detail::kCellGuns[1]),
    own_detail::own_found("weapon_machinegun", "machine_gun"),
    own_detail::own_found("weapon_shotgun", "double_shotgun"),
    own_detail::own_found("weapon_grenadelauncher", "grenade_launcher"),
    own_detail::own_found("weapon_rocketlauncher", "rocket_launcher"),
    own_detail::own_found("weapon_lightning", "lightning_gun"),
    own_detail::own_found("weapon_railgun", "railgun"),
    own_detail::own_found("weapon_plasmagun", "plasma_rifle"),
    own_detail::own_found("weapon_bfg", "room_clearer"),
};
inline constexpr Q3WornItems kQ3WornOwn{kOwnThings, Q3ArmourRule::pooled, kQ3WornOwnItems, 0};

}  // namespace ge::classic
