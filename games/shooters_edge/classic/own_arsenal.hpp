// OUR OWN WEAPONS, AMMUNITION, ARMOUR AND HEALTH IN NUMBERS (classic remix's `cr_items se`): one
// set for every classic game, so a weapon or an item of ours does the same wherever it is played.
// Each game's rules map its own places onto these rows (Quake's: profiles/own_remix.hpp) and keep
// what belongs to the game: where a thing lies, how long until it lies there again, its name, its
// powers, and what its modes do.
//
// - **Weapons** (`kOwnArms`): what a pull of the trigger spends, throws and costs. Shots a second
//   and points a shot are chosen so that each weapon has a use of its own: the pump shotgun reaches
//   (fifty points in a narrow cone, slowly), the double one ends a fight at arm's length, the
//   nailguns hold a corridor, the lightning gun follows a target, the launchers move people. The
//   pistol never runs dry, the machine gun and the minigun trade reach for noise, the plasma rifle
//   fills a doorway, the railgun rewards one good shot, the room clearer spends a pack of cells on
//   a room, a hand grenade goes round a corner, and the power saw is for who gets close.
// - **Which of ours a game's weapons are** (`kOwnInQ1` and on, a row a game in `kOwnHeld`): by the
//   game's own order of its weapons. Quake's eight are the first eight rows.
// - **Ammunition** (`kOwnAmmo`): a small box and a large one of twice as much, and the
//   most carried.
// - **Health** (`kOwnHealth`): points and how high they may take a player; a player over 100 loses
//   a point a second.
// - **Armour** (`kOwnArmour`): plates that add up. Every piece adds its points onto what is worn,
// up
//   to one most, and all of it takes the same share of a blow, so no pickup is ever worse than what
//   it lies on.
// - **Powers** (`kOwnPowers`): their names alone; what one does, and for how long, is each game's.
//
// The models are content/models/view, items, arms, shots, vitals and powers (`own_weapons.hpp`,
// `own_items.hpp`).
//
// ge:summary Our own weapons, ammunition, armour and health in numbers, one set for every game
// ge:keywords own-arsenal cr_items se own-weapons own-items damage refire amount limit armour-share
// ge:keywords pistol machine-gun minigun plasma-rifle railgun room-clearer hand-grenade power-saw
// ge:keywords health-amount ammo-amount carry-limit shard stim mega kownarms kownhealth
// ge:skill classic original-assets
// ge:test tests/classic_own_arsenal_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ge::classic {

// The value a `cr_` setting names ours by.
inline constexpr std::string_view kOwnThings = "se";

enum class OwnAmmoKind : uint8_t { none, shells, nails, rockets, cells, bullets, slugs, bombs };

// How a weapon hits: an edge swung, pellets at once, a nail flown, a grenade lobbed, a rocket, a
// beam held on a target, a rail through everyone on its line, or a ball of plasma.
enum class OwnShot : uint8_t { edge, pellets, nail, grenade, rocket, beam, rail, ball };

struct OwnArm {
  std::string_view name;  // own_weapons.hpp's and view/weapons.hpp's
  OwnShot shot = OwnShot::edge;
  OwnAmmoKind ammo = OwnAmmoKind::none;
  int cost = 0;        // ammunition a shot; with less left it does not fire
  float refire_s = 0;  // between shots while the trigger is held
  int count = 1;       // pellets a shot
  float damage = 0;    // each pellet's, the edge's, the nail's, the rocket's hit, a beam's touch
  float spread = 0;    // the pellets' cone, a share of the way flown
  float reach = 0;     // units: the edge's, a pellet's, the beam's
  float speed = 0;     // units a second: what flies
  float life_s = 0;    // how long it flies; a grenade's fuse; an edge's, from the swing to its hit
  float splash = 0;    // a blast's points at its middle; for the beam, a cell's let go under water
  int found_with = 0;  // ammunition lying with the weapon
  std::string_view missile = {};  // what is seen flying (own_weapons.hpp's); empty: no model
};

inline constexpr OwnArm kOwnArms[] = {
    {.name = "axe",
     .shot = OwnShot::edge,
     .refire_s = 0.6f,
     .damage = 30,
     .reach = 64,
     .life_s = 0.15f},
    {.name = "shotgun",
     .shot = OwnShot::pellets,
     .ammo = OwnAmmoKind::shells,
     .cost = 1,
     .refire_s = 0.9f,
     .count = 10,
     .damage = 5,
     .spread = 0.045f,
     .reach = 2048,
     .found_with = 8},
    {.name = "double_shotgun",
     .shot = OwnShot::pellets,
     .ammo = OwnAmmoKind::shells,
     .cost = 2,
     .refire_s = 1.1f,
     .count = 20,
     .damage = 5,
     .spread = 0.08f,
     .reach = 2048,
     .found_with = 8},
    {.name = "nailgun",
     .shot = OwnShot::nail,
     .ammo = OwnAmmoKind::nails,
     .cost = 1,
     .refire_s = 0.1f,
     .damage = 10,
     .speed = 1200,
     .life_s = 6,
     .found_with = 40,
     .missile = "shot_nail"},
    {.name = "heavy_nailgun",
     .shot = OwnShot::nail,
     .ammo = OwnAmmoKind::nails,
     .cost = 2,
     .refire_s = 0.12f,
     .damage = 20,
     .speed = 1200,
     .life_s = 6,
     .found_with = 40,
     .missile = "shot_spike"},
    {.name = "grenade_launcher",
     .shot = OwnShot::grenade,
     .ammo = OwnAmmoKind::rockets,
     .cost = 1,
     .refire_s = 0.7f,
     .speed = 650,
     .life_s = 2.5f,
     .splash = 110,
     .found_with = 5,
     .missile = "shot_bomb"},
    {.name = "rocket_launcher",
     .shot = OwnShot::rocket,
     .ammo = OwnAmmoKind::rockets,
     .cost = 1,
     .refire_s = 0.8f,
     .damage = 100,
     .speed = 950,
     .life_s = 5,
     .splash = 110,
     .found_with = 5,
     .missile = "shot_rocket"},
    {.name = "lightning_gun",
     .shot = OwnShot::beam,
     .ammo = OwnAmmoKind::cells,
     .cost = 1,
     .refire_s = 0.1f,
     .damage = 24,
     .reach = 700,
     .splash = 30,
     .found_with = 20},
    {.name = "pistol",
     .shot = OwnShot::pellets,
     .refire_s = 0.3f,
     .damage = 15,
     .spread = 0.005f,
     .reach = 8192},
    {.name = "machine_gun",
     .shot = OwnShot::pellets,
     .ammo = OwnAmmoKind::bullets,
     .cost = 1,
     .refire_s = 0.1f,
     .damage = 8,
     .spread = 0.02f,
     .reach = 8192,
     .found_with = 50},
    {.name = "minigun",
     .shot = OwnShot::pellets,
     .ammo = OwnAmmoKind::bullets,
     .cost = 2,
     .refire_s = 0.1f,
     .count = 2,
     .damage = 8,
     .spread = 0.05f,
     .reach = 8192,
     .found_with = 100},
    {.name = "plasma_rifle",
     .shot = OwnShot::ball,
     .ammo = OwnAmmoKind::cells,
     .cost = 1,
     .refire_s = 0.1f,
     .damage = 18,
     .speed = 1600,
     .life_s = 5,
     .found_with = 50},
    {.name = "railgun",
     .shot = OwnShot::rail,
     .ammo = OwnAmmoKind::slugs,
     .cost = 1,
     .refire_s = 1.5f,
     .damage = 90,
     .reach = 8192,
     .found_with = 10},
    {.name = "room_clearer",
     .shot = OwnShot::ball,
     .ammo = OwnAmmoKind::cells,
     .cost = 40,
     .refire_s = 1.2f,
     .damage = 100,
     .speed = 700,
     .life_s = 10,
     .splash = 200,
     .found_with = 40},
    {.name = "hand_grenade",
     .shot = OwnShot::grenade,
     .ammo = OwnAmmoKind::bombs,
     .cost = 1,
     .refire_s = 0.9f,
     .speed = 700,
     .life_s = 2.5f,
     .splash = 120,
     .found_with = 5,
     .missile = "shot_grenade"},
    {.name = "power_saw", .shot = OwnShot::edge, .refire_s = 0.1f, .damage = 12, .reach = 64},
};

// The one of ours in each weapon's place, in Quake's own order (its axe first), in Quake II's (its
// blaster first, its hand grenade last) and in Quake III Arena's (its gauntlet first).
inline constexpr std::string_view kOwnInQ1[] = {
    "axe",           "shotgun",          "double_shotgun",  "nailgun",
    "heavy_nailgun", "grenade_launcher", "rocket_launcher", "lightning_gun"};
inline constexpr std::string_view kOwnInQ2[] = {
    "pistol",  "shotgun",          "double_shotgun",  "machine_gun",
    "minigun", "grenade_launcher", "rocket_launcher", "plasma_rifle",
    "railgun", "room_clearer",     "hand_grenade"};
inline constexpr std::string_view kOwnInQ3[] = {
    "power_saw",     "machine_gun", "double_shotgun", "grenade_launcher", "rocket_launcher",
    "lightning_gun", "railgun",     "plasma_rifle",   "room_clearer"};
// And in the mission packs' own weapons' places, after the game's, in the order the game's tables
// list them: Quake's (profiles/game_profile.hpp `kQ1PackHeld`), Quake II's (its rules' order) and
// Quake III Arena's (Team Arena's). These places keep the pack's own numbers: ours is what is seen
// and heard there.
inline constexpr std::string_view kOwnInQ1Packs[] = {
    "ricochet_gun",  "power_saw",        "mine_launcher",   "nailgun",
    "heavy_nailgun", "grenade_launcher", "rocket_launcher", "lightning_gun"};
inline constexpr std::string_view kOwnInQ2Packs[] = {
    "ricochet_gun",  "pulse_cannon",  "planted_charge", "power_saw",      "nailgun",
    "mine_launcher", "lightning_gun", "pulse_cannon",   "planted_charge", "grapple"};
inline constexpr std::string_view kOwnInQ3Packs[] = {"nailgun", "mine_launcher", "minigun"};
// The sixteen Return to Castle Wolfenstein's weapons are held as, whose rules keep their own
// numbers too; its module's `demo_weapon` answers a place in this order.
inline constexpr std::string_view kOwnInRtcw[] = {
    "axe",           "pistol",          "machine_gun", "scoped_rifle", "automatic_rifle",
    "hand_grenade",  "rocket_launcher", "minigun",     "flamethrower", "lightning_gun",
    "heavy_pistol",  "submachine_gun",  "night_rifle", "iron_grenade", "silent_gun",
    "planted_charge"};

// Doom's nine, whose rules keep their own numbers too, in the order its rules count them: the fist
// first, the chainsaw and the super shotgun last.
inline constexpr std::string_view kOwnInDoom[] = {
    "axe",          "pistol",       "shotgun",   "minigun",       "rocket_launcher",
    "plasma_rifle", "room_clearer", "power_saw", "double_shotgun"};

// WHEN OURS ARE HELD FOR A GAME'S (`cr_items se`): its places, its packs', and what its window must
// hold for ours to take over. A game is a row; one with no row keeps its own weapons in hand.
enum class OwnPackPlaces : uint8_t {
  none,
  together,  // all of them, once the set held has a pack's own gun
  one_each,  // each where the set held has that weapon; the others stay the game's
  asked,     // when the window says that the pack is played
};
struct OwnHeldRow {
  std::string_view game;  // its rules' id
  std::span<const std::string_view> places, packs;
  OwnPackPlaces when = OwnPackPlaces::none;
  bool drawer = false;  // the game's own drawer holds its weapons: ours take an empty set's place
};
inline constexpr size_t kOwnPackGuns = 3;  // Quake's packs' that are kinds of their own
inline constexpr OwnHeldRow kOwnHeld[] = {
    {"q1", kOwnInQ1, std::span(kOwnInQ1Packs).first(kOwnPackGuns), OwnPackPlaces::together},
    {"q2", kOwnInQ2, kOwnInQ2Packs, OwnPackPlaces::one_each},
    {"q3", kOwnInQ3, kOwnInQ3Packs, OwnPackPlaces::asked, true},
    {"rtcw", kOwnInRtcw, {}, OwnPackPlaces::none, true},
    {"doom", kOwnInDoom, {}, OwnPackPlaces::none, true},
};
inline constexpr const OwnHeldRow* own_held_row(std::string_view game) {
  for (const OwnHeldRow& row : kOwnHeld)
    if (row.game == game) return &row;
  return nullptr;
}

struct OwnAmmoRow {
  OwnAmmoKind kind = OwnAmmoKind::none;
  int box = 0;   // a small box's; a large one holds twice as much
  int most = 0;  // carried
};
inline constexpr OwnAmmoRow kOwnAmmo[] = {
    {OwnAmmoKind::shells, 12, 60}, {OwnAmmoKind::nails, 40, 200},   {OwnAmmoKind::rockets, 5, 50},
    {OwnAmmoKind::cells, 12, 100}, {OwnAmmoKind::bullets, 50, 200}, {OwnAmmoKind::slugs, 10, 50},
    {OwnAmmoKind::bombs, 5, 50},
};

inline constexpr int kOwnHealthFull = 100, kOwnHealthOver = 200;
struct OwnHealthRow {
  std::string_view name;  // own_items.hpp's
  int points = 0;
  int limit = kOwnHealthFull;  // the health it may take a player to
};
inline constexpr OwnHealthRow kOwnHealth[] = {
    {"health_shard", 5, kOwnHealthOver},
    {"stim", 10, kOwnHealthOver},
    {"health_small", 15},
    {"health_medium", 25},
    {"health_large", 50},
    {"health_mega", 100, kOwnHealthOver},
};

// The share of a blow any armour of ours takes, and the most of it worn.
inline constexpr float kOwnArmourShare = 0.66f;
inline constexpr int kOwnArmourMost = 200;
struct OwnArmourRow {
  std::string_view name;  // own_items.hpp's
  int points = 0;
};
inline constexpr OwnArmourRow kOwnArmour[] = {
    {"armour_shard", 5},
    {"armour_light", 50},
    {"armour_medium", 100},
    {"armour_heavy", 150},
};

// The powers and what is carried for later: what each does and for how long stays the game's
// rules'.
struct OwnPowerRow {
  std::string_view name;   // own_items.hpp's
  std::string_view title;  // as a player reads it
};
inline constexpr OwnPowerRow kOwnPowers[] = {
    {"power_damage", "Damage"},
    {"power_ward", "Ward"},
    {"power_veil", "Veil"},
    {"power_suit", "Diving Suit"},
    {"power_breath", "Breath"},
    {"power_hush", "Hush"},
    {"power_haste", "Haste"},
    {"power_regen", "Healing"},
    {"power_flight", "Flight"},
    {"carry_door", "Door Away"},
    {"carry_case", "Surgeon's Box"},
    {"guard_screen", "Fire Screen"},
    {"guard_parasol", "Iron Parasol"},
    {"heal_cuff", "Ember Cuff"},
    {"heal_hearth", "Hearth"},
    {"load_yoke", "Yoke and Pails"},
    {"load_frame", "Pack"},
    {"power_double", "Double"},
    {"power_keg", "Powder Keg"},
    {"power_thorns", "Thorns"},
    {"power_lucky", "Lucky Dip"},
    {"power_sight", "Night Sight"},
    {"call_horn", "War Horn"},
    {"call_hawk", "Hawk"},
    {"call_hive", "Hive"},
    {"trait_scout", "Scout"},
    {"trait_guard", "Guard"},
    {"trait_feed", "Feed"},
    {"guard_helm", "Helmet"},
    {"heal_bread", "Bread"},
    {"heal_roast", "Roast"},
};

// A row by its name or kind; null for one no row has.
constexpr const OwnArm* own_arm(std::string_view name) {
  for (const OwnArm& a : kOwnArms)
    if (a.name == name) return &a;
  return nullptr;
}
constexpr const OwnAmmoRow* own_ammo(OwnAmmoKind kind) {
  for (const OwnAmmoRow& a : kOwnAmmo)
    if (a.kind == kind) return &a;
  return nullptr;
}
constexpr const OwnHealthRow* own_health(std::string_view name) {
  for (const OwnHealthRow& h : kOwnHealth)
    if (h.name == name) return &h;
  return nullptr;
}
constexpr const OwnPowerRow* own_power(std::string_view name) {
  for (const OwnPowerRow& p : kOwnPowers)
    if (p.name == name) return &p;
  return nullptr;
}
constexpr const OwnArmourRow* own_armour(std::string_view name) {
  for (const OwnArmourRow& a : kOwnArmour)
    if (a.name == name) return &a;
  return nullptr;
}

}  // namespace ge::classic
