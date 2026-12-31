// QUAKE II'S ITEM TABLE: every pickable thing on its maps (armour, power armour, weapons, ammo,
// health, powerups, keys, the packs' own) as one row of `kSqItems`, its kinds, the ammo kinds and
// the armours, and whose weapons a player holds (`SqArsenal`). Plain data, so the rules
// (games/q2/server/q2_items.hpp: the body, the pickup rule) and a client of a Quake II server (the
// standalone bots, bot/q2) read the same rows without the server.
//
// ge:summary Quake II's item table: kinds, ammo kinds, armours, every item's row, arsenals
// ge:keywords q2 items item-table sq_item sq-items ammo-kinds armour weapon powerup key
// ge:keywords carry-limit respawn arsenal
// ge:skill shooter
// ge:test tests/shooters_edge_q2_items_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/q2/defs/q2_body.hpp"
#include "shooters_edge/games/q2/defs/q2_pack.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

enum class SqKind : uint8_t {
  armour,
  power_armour,
  weapon,
  ammo,
  health,
  powerup,
  key,
  pack,
  flag,  // capture the flag's: `amount` the side whose it is (1 red, 2 blue)
  tech,  // capture the flag's lasting powers: `amount` which (q2_techs.hpp's `Q2Tech`)
};

// The ammo kinds, in the HUD's order; then each pack's (q2_pack.hpp): The Reckoning's mag slugs
// and traps, Ground Zero's flechettes, prox mines, teslas and the disruptor's rounds.
enum class SqAmmo : uint8_t {
  none,
  shells,
  bullets,
  grenades,
  rockets,
  cells,
  slugs,
  magslugs,
  traps,
  flechettes,
  prox,
  tesla,
  rounds
};
inline constexpr int kSqAmmoKinds = 13;  // `none` included, so an `SqAmmo` indexes an array

// The armours, worse to better (0 none).
enum class SqArmour : uint8_t { none, jacket, combat, body };

// The armours' counts and shares (games/shooters_edge/games/q2/defs/q2_body.hpp, which another
// game's rules wearing Quake II's armour read too).
using SqArmourRow = ge::classic::Q2ArmourRow;
inline constexpr const SqArmourRow (&kSqArmours)[4] = ge::classic::kQ2Armours;

struct SqItem {           // NOLINT(clang-analyzer-optin.performance.Padding): a table
  const char* classname;  // the map's name for it
  const char* pickup;     // the name a player reads
  const char* model;      // its world model
  const char* sound;      // the sound of taking it
  SqKind kind;
  int amount = 0;  // what it gives: armour's tier (SqArmour), ammo or health points, seconds
  SqAmmo ammo = SqAmmo::none;  // a weapon's or an ammo item's kind
  int respawn_s = 0;           // in deathmatch; 0 never
  // The rules it belongs to (q2_pack.hpp): the base game's rows first, then each pack's.
  gc::Q2Pack pack = gc::Q2Pack::base;
};

// Every item, by class name. A key's row is last: `sq_item` finds any of them.
inline constexpr SqItem kSqItems[] = {
    {"item_armor_body", "Body Armor", "models/items/armor/body/tris.md2", "misc/ar1_pkup.wav",
     SqKind::armour, int(SqArmour::body), SqAmmo::none, 20},
    {"item_armor_combat", "Combat Armor", "models/items/armor/combat/tris.md2", "misc/ar1_pkup.wav",
     SqKind::armour, int(SqArmour::combat), SqAmmo::none, 20},
    {"item_armor_jacket", "Jacket Armor", "models/items/armor/jacket/tris.md2", "misc/ar1_pkup.wav",
     SqKind::armour, int(SqArmour::jacket), SqAmmo::none, 20},
    {"item_armor_shard", "Armor Shard", "models/items/armor/shard/tris.md2", "misc/ar2_pkup.wav",
     SqKind::armour, 0, SqAmmo::none, 20},
    {"item_power_screen", "Power Screen", "models/items/armor/screen/tris.md2", "misc/ar3_pkup.wav",
     SqKind::power_armour, 1, SqAmmo::none, 60},
    {"item_power_shield", "Power Shield", "models/items/armor/shield/tris.md2", "misc/ar3_pkup.wav",
     SqKind::power_armour, 2, SqAmmo::none, 60},
    {"weapon_shotgun", "Shotgun", "models/weapons/g_shotg/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 10, SqAmmo::shells, 30},
    {"weapon_supershotgun", "Super Shotgun", "models/weapons/g_shotg2/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 10, SqAmmo::shells, 30},
    {"weapon_machinegun", "Machinegun", "models/weapons/g_machn/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 50, SqAmmo::bullets, 30},
    {"weapon_chaingun", "Chaingun", "models/weapons/g_chain/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 50, SqAmmo::bullets, 30},
    {"weapon_grenadelauncher", "Grenade Launcher", "models/weapons/g_launch/tris.md2",
     "misc/w_pkup.wav", SqKind::weapon, 5, SqAmmo::grenades, 30},
    {"weapon_rocketlauncher", "Rocket Launcher", "models/weapons/g_rocket/tris.md2",
     "misc/w_pkup.wav", SqKind::weapon, 5, SqAmmo::rockets, 30},
    {"weapon_hyperblaster", "HyperBlaster", "models/weapons/g_hyperb/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 50, SqAmmo::cells, 30},
    {"weapon_railgun", "Railgun", "models/weapons/g_rail/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 10, SqAmmo::slugs, 30},
    {"weapon_bfg", "BFG10K", "models/weapons/g_bfg/tris.md2", "misc/w_pkup.wav", SqKind::weapon, 50,
     SqAmmo::cells, 30},
    {"ammo_shells", "Shells", "models/items/ammo/shells/medium/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, ge::classic::kQ2AmmoShells, SqAmmo::shells, 30},
    {"ammo_bullets", "Bullets", "models/items/ammo/bullets/medium/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, ge::classic::kQ2AmmoBullets, SqAmmo::bullets, 30},
    {"ammo_cells", "Cells", "models/items/ammo/cells/medium/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, ge::classic::kQ2AmmoCells, SqAmmo::cells, 30},
    {"ammo_rockets", "Rockets", "models/items/ammo/rockets/medium/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, ge::classic::kQ2AmmoRockets, SqAmmo::rockets, 30},
    {"ammo_slugs", "Slugs", "models/items/ammo/slugs/medium/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, ge::classic::kQ2AmmoSlugs, SqAmmo::slugs, 30},
    {"ammo_grenades", "Grenades", "models/items/ammo/grenades/medium/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, ge::classic::kQ2AmmoGrenades, SqAmmo::grenades, 30},
    {"item_health_small", "Health", "models/items/healing/stimpack/tris.md2", "items/s_health.wav",
     SqKind::health, 2, SqAmmo::none, 30},
    {"item_health", "Health", "models/items/healing/medium/tris.md2", "items/n_health.wav",
     SqKind::health, 10, SqAmmo::none, 30},
    {"item_health_large", "Health", "models/items/healing/large/tris.md2", "items/l_health.wav",
     SqKind::health, 25, SqAmmo::none, 30},
    {"item_health_mega", "Health", "models/items/mega_h/tris.md2", "items/m_health.wav",
     SqKind::health, 100, SqAmmo::none, 0},
    {"item_quad", "Quad Damage", "models/items/quaddama/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 60},
    {"item_invulnerability", "Invulnerability", "models/items/invulner/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 300},
    {"item_silencer", "Silencer", "models/items/silencer/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 60},
    {"item_breather", "Rebreather", "models/items/breather/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 60},
    {"item_enviro", "Environment Suit", "models/items/enviro/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 60},
    {"item_adrenaline", "Adrenaline", "models/items/adrenal/tris.md2", "items/pkup.wav",
     SqKind::health, 0, SqAmmo::none, 60},
    {"item_ancient_head", "Ancient Head", "models/items/c_head/tris.md2", "items/pkup.wav",
     SqKind::health, 0, SqAmmo::none, 60},
    {"item_bandolier", "Bandolier", "models/items/band/tris.md2", "items/pkup.wav", SqKind::pack, 1,
     SqAmmo::none, 60},
    {"item_pack", "Ammo Pack", "models/items/pack/tris.md2", "items/pkup.wav", SqKind::pack, 2,
     SqAmmo::none, 180},
    {"key_blue_key", "Blue Key", "models/items/keys/key/tris.md2", "items/pkup.wav", SqKind::key},
    {"key_red_key", "Red Key", "models/items/keys/red_key/tris.md2", "items/pkup.wav", SqKind::key},
    {"key_data_cd", "Data CD", "models/items/keys/data_cd/tris.md2", "items/pkup.wav", SqKind::key},
    {"key_power_cube", "Power Cube", "models/items/keys/power/tris.md2", "items/pkup.wav",
     SqKind::key},
    {"key_pyramid", "Pyramid Key", "models/items/keys/pyramid/tris.md2", "items/pkup.wav",
     SqKind::key},
    {"key_data_spinner", "Data Spinner", "models/items/keys/spinner/tris.md2", "items/pkup.wav",
     SqKind::key},
    {"key_pass", "Security Pass", "models/items/keys/pass/tris.md2", "items/pkup.wav", SqKind::key},
    {"key_commander_head", "Commander's Head", "models/monsters/commandr/head/tris.md2",
     "items/pkup.wav", SqKind::key},
    {"key_airstrike_target", "Airstrike Marker", "models/items/keys/target/tris.md2",
     "items/pkup.wav", SqKind::key},
    // The Reckoning's (porting note: q2-reckoning-rules.md §§ 1, 3, 5, 8, 10, 11).
    {"weapon_boomer", "Ionripper", "models/weapons/g_boom/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 50, SqAmmo::cells, 30, gc::Q2Pack::reckoning},
    {"weapon_phalanx", "Phalanx", "models/weapons/g_shotx/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 10, SqAmmo::magslugs, 30, gc::Q2Pack::reckoning},
    {"ammo_magslug", "Mag Slug", "models/objects/ammo/tris.md2", "misc/am_pkup.wav", SqKind::ammo,
     10, SqAmmo::magslugs, 30, gc::Q2Pack::reckoning},
    {"ammo_trap", "Trap", "models/weapons/g_trap/tris.md2", "misc/am_pkup.wav", SqKind::ammo, 1,
     SqAmmo::traps, 30, gc::Q2Pack::reckoning},
    {"item_quadfire", "DualFire Damage", "models/items/quadfire/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 60, gc::Q2Pack::reckoning},
    {"key_green_key", "Green Key", "models/items/keys/green_key/tris.md2", "items/pkup.wav",
     SqKind::key, 0, SqAmmo::none, 0, gc::Q2Pack::reckoning},
    // What a fed trap leaves: health of its drop's count, past the maximum.
    {"foodcube", "Health", "models/objects/trapfx/tris.md2", "items/m_health.wav", SqKind::health,
     0, SqAmmo::none, 0, gc::Q2Pack::reckoning},
    // Ground Zero's: its five weapons, their ammo, its power-ups and keys.
    {"weapon_etf_rifle", "ETF Rifle", "models/weapons/g_etf_rifle/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 50, SqAmmo::flechettes, 30, gc::Q2Pack::ground_zero},
    {"weapon_proxlauncher", "Prox Launcher", "models/weapons/g_plaunch/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 5, SqAmmo::prox, 30, gc::Q2Pack::ground_zero},
    {"weapon_plasmabeam", "Plasma Beam", "models/weapons/g_beamer/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 50, SqAmmo::cells, 30, gc::Q2Pack::ground_zero},
    {"weapon_chainfist", "Chainfist", "models/weapons/g_chainf/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 0, SqAmmo::none, 30, gc::Q2Pack::ground_zero},
    {"weapon_disintegrator", "Disruptor", "models/weapons/g_dist/tris.md2", "misc/w_pkup.wav",
     SqKind::weapon, 15, SqAmmo::rounds, 30, gc::Q2Pack::ground_zero},
    {"ammo_flechettes", "Flechettes", "models/ammo/am_flechette/tris.md2", "misc/am_pkup.wav",
     SqKind::ammo, 50, SqAmmo::flechettes, 30, gc::Q2Pack::ground_zero},
    {"ammo_prox", "Prox", "models/ammo/am_prox/tris.md2", "misc/am_pkup.wav", SqKind::ammo, 5,
     SqAmmo::prox, 30, gc::Q2Pack::ground_zero},
    {"ammo_tesla", "Tesla", "models/ammo/am_tesl/tris.md2", "misc/am_pkup.wav", SqKind::ammo, 5,
     SqAmmo::tesla, 30, gc::Q2Pack::ground_zero},
    {"ammo_nuke", "A-M Bomb", "models/weapons/g_nuke/tris.md2", "misc/am_pkup.wav", SqKind::powerup,
     300, SqAmmo::none, 300, gc::Q2Pack::ground_zero},
    {"ammo_disruptor", "Rounds", "models/ammo/am_disr/tris.md2", "misc/am_pkup.wav", SqKind::ammo,
     15, SqAmmo::rounds, 30, gc::Q2Pack::ground_zero},
    {"item_ir_goggles", "IR Goggles", "models/items/goggles/tris.md2", "items/pkup.wav",
     SqKind::powerup, 60, SqAmmo::none, 60, gc::Q2Pack::ground_zero},
    {"item_double", "Double Damage", "models/items/ddamage/tris.md2", "items/pkup.wav",
     SqKind::powerup, 30, SqAmmo::none, 60, gc::Q2Pack::ground_zero},
    {"item_compass", "compass", "models/objects/fire/tris.md2", "items/pkup.wav", SqKind::powerup,
     60, SqAmmo::none, 60, gc::Q2Pack::ground_zero},
    {"item_sphere_vengeance", "vengeance sphere", "models/items/vengnce/tris.md2", "items/pkup.wav",
     SqKind::powerup, 60, SqAmmo::none, 60, gc::Q2Pack::ground_zero},
    {"item_sphere_hunter", "hunter sphere", "models/items/hunter/tris.md2", "items/pkup.wav",
     SqKind::powerup, 120, SqAmmo::none, 120, gc::Q2Pack::ground_zero},
    {"item_sphere_defender", "defender sphere", "models/items/defender/tris.md2", "items/pkup.wav",
     SqKind::powerup, 60, SqAmmo::none, 60, gc::Q2Pack::ground_zero},
    {"item_doppleganger", "Doppleganger", "models/items/dopple/tris.md2", "items/pkup.wav",
     SqKind::powerup, 90, SqAmmo::none, 90, gc::Q2Pack::ground_zero},
    {"dm_tag_token", "Tag Token", "models/items/tagtoken/tris.md2", "items/pkup.wav",
     SqKind::powerup, 0, SqAmmo::none, 0, gc::Q2Pack::ground_zero},
    {"key_nuke_container", "Antimatter Pod", "models/weapons/g_nuke/tris.md2", "items/pkup.wav",
     SqKind::key, 0, SqAmmo::none, 0, gc::Q2Pack::ground_zero},
    {"key_nuke", "Antimatter Bomb", "models/weapons/g_nuke/tris.md2", "items/pkup.wav", SqKind::key,
     0, SqAmmo::none, 0, gc::Q2Pack::ground_zero},
    // Capture the flag's (games/q2/server/q2_ctf.hpp).
    {"item_flag_team1", "Red Flag", "players/male/flag1.md2", "ctf/flagtk.wav", SqKind::flag, 1,
     SqAmmo::none, 0, gc::Q2Pack::ctf},
    {"item_flag_team2", "Blue Flag", "players/male/flag2.md2", "ctf/flagtk.wav", SqKind::flag, 2,
     SqAmmo::none, 0, gc::Q2Pack::ctf},
    {"weapon_grapple", "Grapple", "", "", SqKind::weapon, 0, SqAmmo::none, 0, gc::Q2Pack::ctf},
    {"item_tech1", "Disruptor Shield", "models/ctf/resistance/tris.md2", "items/pkup.wav",
     SqKind::tech, 1, SqAmmo::none, 0, gc::Q2Pack::ctf},
    {"item_tech2", "Power Amplifier", "models/ctf/strength/tris.md2", "items/pkup.wav",
     SqKind::tech, 2, SqAmmo::none, 0, gc::Q2Pack::ctf},
    {"item_tech3", "Time Accel", "models/ctf/haste/tris.md2", "items/pkup.wav", SqKind::tech, 3,
     SqAmmo::none, 0, gc::Q2Pack::ctf},
    {"item_tech4", "AutoDoc", "models/ctf/regeneration/tris.md2", "items/pkup.wav", SqKind::tech, 4,
     SqAmmo::none, 0, gc::Q2Pack::ctf},
};
// An item's box, a map's or a dropped one's: 15 units each way. A player feels it from two units
// farther out, since Quake II holds every body a unit larger all round than it is, the item's box
// and the player's alike: one at the back of a nook is taken by a player pressed against its shelf.
inline constexpr float kSqItemHalf = 15;
inline constexpr float kSqItemReach = kSqItemHalf + 2;

inline constexpr int kSqItemCount = static_cast<int>(sizeof(kSqItems) / sizeof(kSqItems[0]));

// Whose weapons are held: these rules' own, or another game's fired whole under classic remix
// (Quake's eight, q2_quake_arms.hpp; Quake III Arena's nine, q2_arena_arms.hpp).
enum class SqArsenal : uint8_t { own, quake, arena };

}  // namespace shooters_edge::server
