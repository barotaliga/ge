// QUAKE II'S WEAPON TABLE: every weapon a player can hold (`SqWeapon`: the base game's, then
// Quake's and Quake III Arena's under classic remix), the shots they make (`SqShot`), and each
// weapon's row (`kSqWeapons`: its name, item, model, sound, ammo, frames and fire frames). Plain
// data, so the rules (games/q2/server/q2_combat.hpp: the hand's step, the damage) and a client of a
// Quake II server (the standalone bots, bot/q2) read the same rows without the server.
//
// ge:summary Quake II's weapon table: weapons, shots, each weapon's row and its frames
// ge:keywords q2 weapons weapon-table sq-weapons sq-weapon shot-kinds weapon-frames fire-frame
// ge:keywords ammo-per-shot remix-weapons held-fire
// ge:skill shooter
// ge:test tests/shooters_edge_q2_combat_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#if !defined(SE_BUILT_Q1) || !defined(SE_BUILT_Q3)
#error \
    "SE_BUILT_Q1/Q3 unset: link ge_classic, which sets them (games/shooters_edge/classic/CMakeLists.txt)"
#endif
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#endif
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_item_table.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#endif

namespace shooters_edge::server {

namespace gc = ge::classic;

// The weapons a player can hold, in the order a number key picks them (1 the blaster); the hand
// grenade, last, is chosen by `use Grenades`.
enum class SqWeapon : uint8_t {
  blaster,
  shotgun,
  super_shotgun,
  machinegun,
  chaingun,
  grenade_launcher,
  rocket_launcher,
  hyperblaster,
  railgun,
  bfg,
  hand_grenade,
  // The Reckoning's (q2_pack.hpp): the ion ripper, the phalanx and the trap (thrown as the hand
  // grenade is).
  ion_ripper,
  phalanx,
  trap,
  // Ground Zero's (q2_gz.hpp): the chainfist, the ETF rifle, the prox launcher, the plasma beam,
  // the disruptor and the thrown tesla.
  chainfist,
  etf_rifle,
  prox_launcher,
  plasma_beam,
  disruptor,
  tesla,
  // Capture the flag's (q2_grapple.hpp).
  grapple,
  // Quake's eight (q2_quake_arms.hpp), fired whole by these rules when they wear Quake's things
  // (classic remix's `cr_items q1`): then they alone are held, in Quake's order.
  q1_axe,
  q1_shotgun,
  q1_super_shotgun,
  q1_nailgun,
  q1_super_nailgun,
  q1_grenade_launcher,
  q1_rocket_launcher,
  q1_lightning,
  // Quake III Arena's nine (q2_arena_arms.hpp), fired whole the same way (`cr_items q3`), in its
  // own order.
  q3_gauntlet,
  q3_machinegun,
  q3_shotgun,
  q3_grenade_launcher,
  q3_rocket_launcher,
  q3_lightning,
  q3_railgun,
  q3_plasma,
  q3_bfg,
};
inline constexpr int kSqWeaponCount = 38;
inline constexpr int kSqQuakeFirst = int(SqWeapon::q1_axe);
inline constexpr int kSqArenaFirst = int(SqWeapon::q3_gauntlet);
// Whether weapon `w` is one of Quake's, or one of Quake III Arena's.
constexpr bool sq_quake_weapon(int w) {
  return SE_BUILT_Q1 && w >= kSqQuakeFirst && w < kSqArenaFirst;
}
// (A build without Quake III Arena keeps its rows' places, empty, and never holds one.)
constexpr bool sq_arena_weapon(int w) {
  return SE_BUILT_Q3 && w >= kSqArenaFirst && w < kSqWeaponCount;
}
// An arsenal's first row and how many it holds (the rules' own: the whole table from 0).
constexpr int sq_arsenal_first(SqArsenal a) {
  return a == SqArsenal::quake ? kSqQuakeFirst : a == SqArsenal::arena ? kSqArenaFirst : 0;
}
constexpr int sq_arsenal_size(SqArsenal a) {
  return a == SqArsenal::quake   ? kSqArenaFirst - kSqQuakeFirst
         : a == SqArsenal::arena ? kSqWeaponCount - kSqArenaFirst
                                 : kSqQuakeFirst;
}

// What one shot is. The Reckoning's after the base game's: the ion ripper's bouncing bolt, the
// hyper guard's blue bolt, the phalanx's plasma ball, the beta maiden's homing rocket, the gekk's
// spit and the thrown trap.
enum class SqShot : uint8_t {
  bolt,
  pellets,
  bullet,
  grenade,
  rocket,
  rail,
  bfg,
  hand_grenade,
  ripper,
  blue_bolt,
  plasma,
  heat_rocket,
  spit,
  trap,
  // Ground Zero's: the flechette, the prox mine, the tesla, the disruptor's bolt, the A-M bomb, and
  // the two that never fly (the plasma beam's line, the chainfist's reach).
  flechette,
  prox,
  tesla,
  tracker,
  nuke,
  heat_beam,
  chainfist,
  // Ground Zero's monsters' green bolt (the daedalus, the medic commander, the stalker, a
  // turret's blaster) and the defender sphere's: the blaster's and the tracker's light in flight,
  // its own mark where it lands.
  green_bolt,
  // Ground Zero's three spheres (q2_gz_spheres.cpp), which float by their owner rather than fly.
  defender_sphere,
  hunter_sphere,
  vengeance_sphere,
  grapple,  // capture the flag's hook (q2_grapple.cpp)
  // Quake's (q2_quake_arms.hpp): the spike and the super spike, the grenade that bursts on what
  // it touches, the rocket.
  q1_spike,
  q1_super_spike,
  q1_grenade,
  q1_rocket,
  // Quake III Arena's (q2_arena_arms.hpp): the grenade that bounces, the rocket, the plasma
  // gun's ball and the BFG's.
  q3_grenade,
  q3_rocket,
  q3_plasma,
  q3_bfg,
};
inline constexpr int kSqShotKinds = 34;
inline constexpr int kSqQuakeShotFirst = int(SqShot::q1_spike);
inline constexpr int kSqArenaShotFirst = int(SqShot::q3_grenade);
// Whether shot kind `k` is one of Quake's, or one of Quake III Arena's.
constexpr bool sq_quake_shot(SqShot k) {
  return SE_BUILT_Q1 && int(k) >= kSqQuakeShotFirst && int(k) < kSqArenaShotFirst;
}
constexpr bool sq_arena_shot(SqShot k) { return SE_BUILT_Q3 && int(k) >= kSqArenaShotFirst; }
// Each kind's effect bits in flight (its trail and light on a client): a bolt the blaster's (8), a
// grenade's smoke (32), a rocket's (16), the BFG's ball (128) with its frames run fast (0x2000);
// the ion ripper's trail (0x00100000), the blue bolt's (0x00400000), the plasma's (0x01000000,
// its frames fast), the spit the blaster's; Ground Zero's mines and bomb the grenade's smoke, the
// disruptor's bolt the tracker's (0x04000000), the green bolt the blaster's and the tracker's;
// Quake's spikes none, its grenade the grenade's smoke, its rocket the rocket's; Quake III
// Arena's grenade and rocket the same, its plasma the blue bolt's, its BFG's ball the BFG's.
inline constexpr int kSqShotEffects[kSqShotKinds] = {
    8,           0, 0, 32, 16, 0,  128 | 0x2000, 32, 0x00100000, 0x00400000, 0x01000000 | 0x2000,
    16,          8, 0, 0,  32, 32, 0x04000000,   32, 0,          0,          8 | 0x04000000,
    0,           0, 0, 0,  0,  0,  32,           16, 32,         16,         0x00400000,
    128 | 0x2000};
// The render flag each kind is drawn with (8 full bright: the ion ripper's bolt, the flechette;
// 0x8000 seen through IR goggles: Ground Zero's mines and bomb; its spheres both).
inline constexpr int kSqShotRender[kSqShotKinds] = {
    0, 0,      0, 0, 0, 0,          0,          0,          8, 0, 0, 0, 0, 0, 8, 0x8000, 0x8000,
    0, 0x8000, 0, 0, 0, 8 | 0x8000, 8 | 0x8000, 8 | 0x8000, 0, 0, 0, 0, 0, 0, 0, 0,      0};

struct SqWeaponRow {       // NOLINT(clang-analyzer-optin.performance.Padding): a table
  const char* name;        // the name a player reads and `use` takes
  const char* item;        // the item that gives it (q2_items.hpp); null for the blaster
  const char* view_model;  // the first-person model
  const char* sound;       // its firing sound
  SqAmmo ammo;
  int per_shot;  // ammo a shot takes (0 the blaster)
  // The last frame of each run: activate 0..a, fire a+1..f, idle f+1..i, deactivate i+1..d.
  int last_activate, last_fire, last_idle, last_deactivate;
  int fire_from, fire_to;  // the frames that fire (a range; the held-fire weapons loop in it)
  SqShot shot;
  int damage_dm, damage_sp;  // a hit's damage, in deathmatch and outside it
  int kick;                  // a hit's knockback
  float forward, right;      // the shot's start from the eye, units
  // The rules it belongs to (q2_pack.hpp): its view model, sound and shots are registered only
  // under its pack, so the base game's lists do not move.
  gc::Q2Pack pack = gc::Q2Pack::base;
  // Whose it is: another game's (q2_quake_arms.hpp, q2_arena_arms.hpp) is held, registered and
  // fired only when the rules wear that game's weapons, and then alone.
  SqArsenal arsenal = SqArsenal::own;
};

// A base game's weapon's row: its numbers the shared hand's
// (shooters_edge/games/q2/defs/q2_arms.hpp), so these rules and another game's wearing Quake II's
// weapons fire the same weapon.
constexpr SqWeaponRow sq_base_row(ge::classic::Q2ArmId id, const char* item, const char* view,
                                  const char* sound, SqAmmo ammo, SqShot shot) {
  const ge::classic::Q2Arm& a = ge::classic::q2_arm(id);
  return {a.name,
          item,
          view,
          sound,
          ammo,
          a.per_shot,
          a.frames.last_activate,
          a.frames.last_fire,
          a.frames.last_idle,
          a.frames.last_deactivate,
          a.frames.fire_from,
          a.frames.fire_to,
          shot,
          a.damage_dm,
          a.damage_sp,
          a.kick,
          a.forward,
          a.right};
}

#if SE_BUILT_Q1
// One of Quake's weapons' row (games/q1/defs/q1_arms.hpp's weapon `i`: its view model, its sound,
// its damage): a weapon of `period` steps stands on frame 0, fires on frame 1 and is ready again on
// the step its period is up; one of a single step (the nailguns, the lightning gun) fires each
// step while attack is held, frames 1 and 2 in turn (q2_quake_arms.hpp turns these into the
// frames Quake's view models show). Each shot takes one of its ammunition (the super shotgun's and
// the super nailgun's second is their fire's).
constexpr SqWeaponRow sq_quake_row(int i, const char* name, const char* item, SqAmmo ammo,
                                   int period, SqShot shot) {
  const bool held = period == 1;
  const int last_fire = held ? 2 : period - 1;
  const int damage = static_cast<int>(gc::kQ1ArmDamage[i]);
  return {name,
          item,
          gc::kQ1ArmViews[i],
          gc::kQ1ArmFireSounds[i],
          ammo,
          ammo == SqAmmo::none ? 0 : 1,
          0,
          last_fire,
          last_fire + 1,
          last_fire + 2,
          1,
          held ? 2 : 1,
          shot,
          damage,
          damage,
          damage,
          0,
          0,
          gc::Q2Pack::base,
          SqArsenal::quake};
}
#else
// A build without Quake: its rows' places held by empty rows, never held or fired.
inline constexpr SqWeaponRow kSqQuakeUnbuilt = {"",
                                                nullptr,
                                                "",
                                                "",
                                                SqAmmo::none,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                SqShot::bolt,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                gc::Q2Pack::base,
                                                SqArsenal::quake};
#endif

#if SE_BUILT_Q3
// One of Quake III Arena's weapons' row (`ge::classic::kQ3Arms`' row `weapon`: its name, its
// damage), by the same frames as Quake's rows: its weapon clock in steps of the hand (0.1 s) is
// its `period`, a weapon of one step fires each step while attack is held. `view` is its model,
// `sound` its shot's.
constexpr SqWeaponRow sq_arena_row(int weapon, const char* item, const char* view,
                                   const char* sound, SqAmmo ammo, SqShot shot) {
  const ge::classic::Q3Arm& a = ge::classic::q3_arm(weapon);
  const int period = a.refire_ms <= 100 ? 1 : a.refire_ms / 100;
  const bool held = period == 1;
  const int last_fire = held ? 2 : period - 1;
  return {a.name.data(),
          item,
          view,
          sound,
          ammo,
          ammo == SqAmmo::none ? 0 : 1,
          0,
          last_fire,
          last_fire + 1,
          last_fire + 2,
          1,
          held ? 2 : 1,
          shot,
          a.damage,
          a.damage,
          a.damage,
          0,
          0,
          gc::Q2Pack::base,
          SqArsenal::arena};
}
#else
// A build without Quake III Arena: its rows' places held by empty rows, never held or fired.
inline constexpr SqWeaponRow kSqArenaUnbuilt = {"",
                                                nullptr,
                                                "",
                                                "",
                                                SqAmmo::none,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                SqShot::bolt,
                                                0,
                                                0,
                                                0,
                                                0,
                                                0,
                                                gc::Q2Pack::base,
                                                SqArsenal::arena};
#endif

inline constexpr SqWeaponRow kSqWeapons[kSqWeaponCount] = {
    sq_base_row(ge::classic::Q2ArmId::blaster, nullptr, "models/weapons/v_blast/tris.md2",
                "weapons/blastf1a.wav", SqAmmo::none, SqShot::bolt),
    sq_base_row(ge::classic::Q2ArmId::shotgun, "weapon_shotgun", "models/weapons/v_shotg/tris.md2",
                "weapons/shotgf1b.wav", SqAmmo::shells, SqShot::pellets),
    sq_base_row(ge::classic::Q2ArmId::super_shotgun, "weapon_supershotgun",
                "models/weapons/v_shotg2/tris.md2", "weapons/sshotf1b.wav", SqAmmo::shells,
                SqShot::pellets),
    sq_base_row(ge::classic::Q2ArmId::machinegun, "weapon_machinegun",
                "models/weapons/v_machn/tris.md2", "weapons/machgf1b.wav", SqAmmo::bullets,
                SqShot::bullet),
    sq_base_row(ge::classic::Q2ArmId::chaingun, "weapon_chaingun",
                "models/weapons/v_chain/tris.md2", "weapons/machgf2b.wav", SqAmmo::bullets,
                SqShot::bullet),
    sq_base_row(ge::classic::Q2ArmId::grenade_launcher, "weapon_grenadelauncher",
                "models/weapons/v_launch/tris.md2", "weapons/grenlf1a.wav", SqAmmo::grenades,
                SqShot::grenade),
    sq_base_row(ge::classic::Q2ArmId::rocket_launcher, "weapon_rocketlauncher",
                "models/weapons/v_rocket/tris.md2", "weapons/rocklf1a.wav", SqAmmo::rockets,
                SqShot::rocket),
    sq_base_row(ge::classic::Q2ArmId::hyperblaster, "weapon_hyperblaster",
                "models/weapons/v_hyperb/tris.md2", "weapons/hyprbf1a.wav", SqAmmo::cells,
                SqShot::bolt),
    sq_base_row(ge::classic::Q2ArmId::railgun, "weapon_railgun", "models/weapons/v_rail/tris.md2",
                "weapons/railgf1a.wav", SqAmmo::slugs, SqShot::rail),
    sq_base_row(ge::classic::Q2ArmId::bfg, "weapon_bfg", "models/weapons/v_bfg/tris.md2",
                "weapons/bfg__f1y.wav", SqAmmo::cells, SqShot::bfg),
    sq_base_row(ge::classic::Q2ArmId::hand_grenade, "ammo_grenades",
                "models/weapons/v_handgr/tris.md2", "weapons/hgrent1a.wav", SqAmmo::grenades,
                SqShot::hand_grenade),
    // The Reckoning's (porting note: q2-reckoning-rules.md §§ 1 to 5). The phalanx takes its mag
    // slug with the second ball (a pull's), the trap steps as the hand grenade does.
    {"Ionripper", "weapon_boomer", "models/weapons/v_boomer/tris.md2", "weapons/rippfire.wav",
     SqAmmo::cells, 2, 4, 6, 36, 39, 5, 5, SqShot::ripper, 30, 50, 1, 16, 7, gc::Q2Pack::reckoning},
    {"Phalanx", "weapon_phalanx", "models/weapons/v_shotx/tris.md2", "weapons/plasshot.wav",
     SqAmmo::magslugs, 1, 5, 20, 58, 63, 7, 8, SqShot::plasma, 70, 70, 0, 0, 8,
     gc::Q2Pack::reckoning},
    {"Trap", "ammo_trap", "models/weapons/v_trap/tris.md2", "weapons/trapcock.wav", SqAmmo::traps,
     1, 0, 15, 48, 48, 11, 12, SqShot::trap, 125, 125, 0, 8, 8, gc::Q2Pack::reckoning},
    // Ground Zero's (q2_gz.hpp). The chainfist swings from frame 6 (its hits on 8, 9, 16 to 18, 30
    // and 31), the ETF rifle and the plasma beam loop while held, the tesla is held on frame 1 and
    // thrown on 2; their firing sounds are their muzzle flashes'.
    {"Chainfist", "weapon_chainfist", "models/weapons/v_chainf/tris.md2", "weapons/sawhit.wav",
     SqAmmo::none, 0, 4, 32, 57, 60, 6, 31, SqShot::chainfist, 30, 15, 0, 0, 8,
     gc::Q2Pack::ground_zero},
    {"ETF Rifle", "weapon_etf_rifle", "models/weapons/v_etf_rifle/tris.md2", "weapons/nail1.wav",
     SqAmmo::flechettes, 1, 4, 7, 37, 41, 6, 7, SqShot::flechette, 10, 10, 3, 15, 8,
     gc::Q2Pack::ground_zero},
    {"Prox Launcher", "weapon_proxlauncher", "models/weapons/v_plaunch/tris.md2",
     "weapons/grenlf1a.wav", SqAmmo::prox, 1, 5, 16, 59, 64, 6, 6, SqShot::prox, 90, 90, 0, 8, 8,
     gc::Q2Pack::ground_zero},
    {"Plasma Beam", "weapon_plasmabeam", "models/weapons/v_beamer/tris.md2", "weapons/bfg__l1a.wav",
     SqAmmo::cells, 2, 8, 12, 39, 44, 9, 12, SqShot::heat_beam, 15, 15, 75, 7, 2,
     gc::Q2Pack::ground_zero},
    {"Disruptor", "weapon_disintegrator", "models/weapons/v_dist/tris.md2", "weapons/disrupt.wav",
     SqAmmo::rounds, 1, 4, 9, 29, 34, 5, 5, SqShot::tracker, 30, 45, 0, 24, 8,
     gc::Q2Pack::ground_zero},
    {"Tesla", "ammo_tesla", "models/weapons/v_tesla/tris.md2", "weapons/hgrent1a.wav",
     SqAmmo::tesla, 1, 0, 8, 32, 32, 1, 2, SqShot::tesla, 3, 3, 8, 0, -4, gc::Q2Pack::ground_zero},
    // Capture the flag's: the hook leaves on frame 6, and the hand waits on 9 while it is out.
    {"Grapple", "weapon_grapple", "models/weapons/grapple/tris.md2", "weapons/grapple/grfire.wav",
     SqAmmo::none, 0, 5, 9, 31, 36, 6, 6, SqShot::grapple, 10, 10, 1, 24, 8, gc::Q2Pack::ctf},
#if SE_BUILT_Q1
    // Quake's (q2_quake_arms.hpp).
    sq_quake_row(0, "Axe", nullptr, SqAmmo::none, 5, SqShot::pellets),
    sq_quake_row(1, "Shotgun", nullptr, SqAmmo::shells, 5, SqShot::pellets),
    sq_quake_row(2, "Super Shotgun", "weapon_supershotgun", SqAmmo::shells, 7, SqShot::pellets),
    sq_quake_row(3, "Nailgun", "weapon_machinegun", SqAmmo::bullets, 1, SqShot::q1_spike),
    sq_quake_row(4, "Super Nailgun", "weapon_chaingun", SqAmmo::bullets, 1, SqShot::q1_super_spike),
    sq_quake_row(5, "Grenade Launcher", "weapon_grenadelauncher", SqAmmo::rockets, 6,
                 SqShot::q1_grenade),
    sq_quake_row(6, "Rocket Launcher", "weapon_rocketlauncher", SqAmmo::rockets, 8,
                 SqShot::q1_rocket),
    sq_quake_row(7, "Thunderbolt", "weapon_railgun", SqAmmo::cells, 1, SqShot::rail),
#else
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
    kSqQuakeUnbuilt,
#endif
#if SE_BUILT_Q3
    // Quake III Arena's (q2_arena_arms.hpp): each kept as the item of these rules whose place
    // it takes; the gauntlet and the machinegun are a spawn's.
    sq_arena_row(ge::classic::kQ3Gauntlet, nullptr, "models/weapons2/gauntlet/gauntlet.md3",
                 "weapons/melee/fstatck.wav", SqAmmo::none, SqShot::pellets),
    sq_arena_row(ge::classic::kQ3Machinegun, nullptr, "models/weapons2/machinegun/machinegun.md3",
                 "weapons/machinegun/machgf1b.wav", SqAmmo::bullets, SqShot::bullet),
    sq_arena_row(ge::classic::kQ3Shotgun, "weapon_supershotgun",
                 "models/weapons2/shotgun/shotgun.md3", "weapons/shotgun/sshotf1b.wav",
                 SqAmmo::shells, SqShot::pellets),
    sq_arena_row(ge::classic::kQ3GrenadeLauncher, "weapon_grenadelauncher",
                 "models/weapons2/grenadel/grenadel.md3", "weapons/grenade/grenlf1a.wav",
                 SqAmmo::grenades, SqShot::q3_grenade),
    sq_arena_row(ge::classic::kQ3RocketLauncher, "weapon_rocketlauncher",
                 "models/weapons2/rocketl/rocketl.md3", "weapons/rocket/rocklf1a.wav",
                 SqAmmo::rockets, SqShot::q3_rocket),
    sq_arena_row(ge::classic::kQ3LightningGun, "weapon_chaingun",
                 "models/weapons2/lightning/lightning.md3", "weapons/lightning/lg_fire.wav",
                 SqAmmo::cells, SqShot::rail),
    sq_arena_row(ge::classic::kQ3Railgun, "weapon_railgun", "models/weapons2/railgun/railgun.md3",
                 "weapons/railgun/railgf1a.wav", SqAmmo::slugs, SqShot::rail),
    sq_arena_row(ge::classic::kQ3PlasmaGun, "weapon_hyperblaster",
                 "models/weapons2/plasma/plasma.md3", "weapons/plasma/hyprbf1a.wav", SqAmmo::cells,
                 SqShot::q3_plasma),
    sq_arena_row(ge::classic::kQ3Bfg, "weapon_bfg", "models/weapons2/bfg/bfg.md3",
                 "weapons/bfg/bfg_fire.wav", SqAmmo::cells, SqShot::q3_bfg),
#else
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
    kSqArenaUnbuilt,
#endif
};

// The plasma beam's gun while it burns: the same model with its coils lit, sent in place of the
// weapon's own on every frame of a held beam.
inline constexpr const char* kSqBeamLit = "models/weapons/v_beamer2/tris.md2";

// The weapon a first-person model is (its own or its lit one); -1 none of these.
constexpr int sq_weapon_of_model(std::string_view model) {
  if (model == kSqBeamLit) return static_cast<int>(SqWeapon::plasma_beam);
  for (int w = 0; w < kSqWeaponCount; w++)
    if (model == kSqWeapons[w].view_model) return w;
  return -1;
}

// The colour the shot of the weapon whose first-person model is `model` lights the room with;
// false: not one of these, or a shot that lights nothing.
constexpr bool sq_shot_colour(std::string_view model, float rgb[3]) {
  const int w = sq_weapon_of_model(model);
  if (w < 0 || sq_quake_weapon(w) || sq_arena_weapon(w)) return false;
  const auto give = [rgb](float r, float g, float b) {
    rgb[0] = r, rgb[1] = g, rgb[2] = b;
    return true;
  };
  switch (static_cast<SqWeapon>(w)) {
    case SqWeapon::railgun:
      return give(0.5f, 0.5f, 1);
    case SqWeapon::rocket_launcher:
      return give(1, 0.5f, 0.2f);
    case SqWeapon::grenade_launcher:
    case SqWeapon::prox_launcher:
      return give(1, 0.5f, 0);
    case SqWeapon::bfg:
      return give(0, 1, 0);
    case SqWeapon::ion_ripper:
    case SqWeapon::phalanx:
      return give(1, 0.5f, 0.5f);
    case SqWeapon::etf_rifle:
      return give(0.9f, 0.7f, 0);
    case SqWeapon::hand_grenade:
    case SqWeapon::trap:
    case SqWeapon::tesla:
    case SqWeapon::chainfist:
    case SqWeapon::disruptor:
      return false;
    default:
      return give(1, 1, 0);
  }
}

// A row's runs of frames and how weapon `w`'s fire frames fire, as the shared hand steps them.
constexpr ge::classic::Q2ArmFrames sq_runs(const SqWeaponRow& r) {
  return {r.last_activate, r.last_fire, r.last_idle, r.last_deactivate, r.fire_from, r.fire_to};
}
constexpr ge::classic::Q2Held sq_held_fire(int w) {
  if (sq_quake_weapon(w) || sq_arena_weapon(w))  // another game's: a shot each step while held
    return kSqWeapons[w].fire_to > kSqWeapons[w].fire_from ? ge::classic::Q2Held::loop
                                                           : ge::classic::Q2Held::once;
  return w >= 0 && w < ge::classic::kQ2ArmCount ? ge::classic::kQ2Arms[w].held
                                                : ge::classic::Q2Held::once;
}

}  // namespace shooters_edge::server
