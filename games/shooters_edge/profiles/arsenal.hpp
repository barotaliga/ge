// A GAME'S ARSENAL AS DATA: its weapons and its armour, one row each, which our programs
// (games/shooters_edge/q1/server/rules_common_*.cpp) fire, show, pick up and absorb through instead
// of naming a weapon by a constant (docs/shooters-edge.md § Weapons and armour).
//
// - **A weapon row** (`WeaponRow`): its slot (the number key, 1..8, and the order the best-weapon
//   choice prefers); how it fires (`Fire`: a cut in front, pellets, a spike, a bouncing grenade,
//   a rocket, a beam, a stream of fire; or one of Quake II's weapons whole, `q2_*`); the ammunition
//   it spends and how much a shot; how often it fires; its pellets, the damage of each, their
//   spread; its reach or its missile's speed; a missile's life (a grenade's fuse; a
//   cut's, from the swing to its landing); the splash (a
//   blast's radius damage; for a beam, what a discharge in water does per cell; for fire, what a
//   burning body loses each half second); and by the content's names its view model, its fire
//   sound, its missile's model, the sound its shot makes where it lands (a cut on a wall, a
//   grenade's bounce) and its blast's sound; the model it lies on a map as and the ammunition that
//   comes with it. "-" is none.
// - **An armour row** (`ArmourRow`): its slot (1..3: the map's three armour items, weakest
//   first), the share of a blow it takes, its amount, its pickup's model, skin and sound.
// - **Another game's looks** (`ItemLook`, classic remix): the model and pickup sound another game
//   lends the rules' ammunition, health and artifacts (`set arsenal_ammo<n> "<model> <sound>
//   <lift>"`, `arsenal_health<n>`, `arsenal_power<n>`: the quad, the pentagram, the ring, the
//   suit), and a weapon's pickup sound (`arsenal_pickup`).
// - **Into the program**: `arsenal_lines` writes each row as a server setting
//   (`set arsenal_weapon<slot> "<fields>"`, `set arsenal_armour<slot> "<fields>"`), which the
//   program reads with `cvar_string` (an extension both program forms have) as a map starts; a
//   slot with no row keeps the program's own. The field order is `weapon_text`'s and
//   `armour_text`'s, and the program's `arsenal_keep` and `armour_start` read the same order.
//
// ge:summary A game's weapons and armour as data rows our programs fire and absorb through
// ge:keywords arsenal weapon-row armour-row weapon-slot armour-slot fire-kind ammunition
// ge:keywords arsenal_lines weapon_text armour_text arsenal_weapon arsenal_armour kclassicarsenal
// ge:skill shooter progs
// ge:test tests/shooters_edge_game_profile_test.cpp
#pragma once

#include <charconv>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_arms.hpp"
#include "shooters_edge/q1/defs/q1_body.hpp"
#endif

namespace shooters_edge::profiles {

// How a weapon fires: the program's own code for each, the row's numbers in it; or one of Quake
// II's weapons whole (`q2_*`: classic remix's `cr_items q2`), which the program fires by Quake II's
// own hand and shots (games/shooters_edge/q2/defs/q2_arms.hpp), or one of Quake III Arena's
// (`q3_*`: `cr_items q3`, games/shooters_edge/q3/defs/q3_arms.hpp), the row giving only the
// ammunition it takes and its models and sounds.
enum class Fire : uint8_t {
  melee,
  pellets,
  spike,
  grenade,
  rocket,
  beam,
  flame,
  q2_blaster,
  q2_shotgun,
  q2_super_shotgun,
  q2_machinegun,
  q2_chaingun,
  q2_grenade_launcher,
  q2_rocket_launcher,
  q2_hyperblaster,
  q2_railgun,
  q2_bfg,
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
// The first of Quake II's (their order shooters_edge/q2/defs/q2_arms.hpp's `Q2ArmId`'s) and of
// Quake III Arena's (its weapons' numbers from the gauntlet's, shooters_edge/q3/defs/q3_defs.hpp).
inline constexpr Fire kFireQ2First = Fire::q2_blaster;
inline constexpr Fire kFireQ3First = Fire::q3_gauntlet;
constexpr bool fire_is_q2(Fire f) { return f >= kFireQ2First && f < kFireQ3First; }
constexpr bool fire_is_q3(Fire f) { return f >= kFireQ3First; }
// The ammunition a weapon spends.
enum class Ammo : uint8_t { none, shells, nails, rockets, cells };

struct WeaponRow {
  int32_t slot = 0;  // 1..8: its number key and its rank
  Fire fire = Fire::melee;
  Ammo ammo = Ammo::none;
  int32_t cost = 0;   // ammunition a shot
  float refire = 0;   // s between shots
  int32_t count = 1;  // pellets a shot
  float damage = 0;   // each pellet's, the cut's, the spike's, the rocket's direct hit, the beam's
  float spread = 0;   // the pellets' cone, a share of the forward line; fire's width at its end, a
                      // share of its reach
  float reach = 0;    // a cut's or a beam's reach, a pellet's range or a missile's speed, u
  float life = 0;     // s a missile flies (a grenade's fuse); from a swing to its cut's landing
  float splash = 0;   // a blast's radius damage; a beam's discharge in water, a cell
  std::string_view view;  // the content's names, "-" for none
  std::string_view fire_sound;
  std::string_view missile;
  std::string_view land_sound;
  std::string_view blast_sound;
  std::string_view pickup = "-";  // the model it lies on a map as ("-": it never lies there)
  int32_t pickup_ammo = 0;        // the ammunition that comes with it
  // Another game's weapon (classic remix): how much of its ammunition is carried by that game's
  // own rules (0: the played rules' own limit).
  int32_t ammo_most = 0;
  // Another game's weapon lying on the map: how far above the floor its model's origin stands,
  // units (that game's pickups are measured from their middle); 0 on the floor.
  int32_t lift = 0;
};

struct ArmourRow {
  int32_t slot = 0;  // 1..3, weakest first
  float absorb = 0;  // the share of a blow it takes
  int32_t amount = 0;
  int32_t skin = 0;
  std::string_view model;
  std::string_view sound;
  // Quake II's take rule (games/shooters_edge/q2/defs/q2_body.hpp): the most it holds, a picked-up
  // one adding onto the worn one up to it; below 0, Quake III Arena's pooled rule: one count every
  // armour adds onto up to -most, at the one share every armour takes; 0: Quake's, the better
  // armour replacing the worn one outright.
  int32_t most = 0;
  int32_t lift = 0;  // as a weapon row's: how far above the floor its model's origin stands
};

// Another game's look for one of the rules' own items (classic remix): the server setting that
// carries it (`arsenal_ammo1`..4: shells, nails, rockets, cells; `arsenal_health1`..3: the small,
// the plain and the mega health), the model, the pickup sound ("-": the item's own) and how far
// above the floor the model's origin stands, units (that game's items are measured from their
// middle). A model "-" keeps the item's own look and place: only its amount is another's.
struct ItemLook {
  std::string_view setting;
  std::string_view model;
  std::string_view sound = "-";
  int32_t lift = 0;
  int32_t amount = 0;  // a box's ammunition or a health item's points by that game's own rules (0:
                       // the rules' own)
  int32_t limit = 0;   // the health a health item may take a player to (0: the rules' own)
};

struct Arsenal {
  std::span<const WeaponRow> weapons;
  std::span<const ArmourRow> armour;
  std::span<const ItemLook> looks = {};  // none: every other item its own
  std::string_view pickup_sound = "";    // a weapon's pickup sound ("": the rules' own)
};

// The flamethrower Quake's rules put in the arc gun's slot under `sv_flamethrower` (their own row,
// rules_common_flame.cpp): 450 units of fire (genres/shooter/flame_stream.hpp) at 10 a touch.
inline constexpr WeaponRow kFlamethrower = {8,
                                            Fire::flame,
                                            Ammo::cells,
                                            1,
                                            0.1f,
                                            1,
                                            10,
                                            0.22f,
                                            450,
                                            0.9f,
                                            5,
                                            "progs/v_light.mdl",
                                            "boss1/throw.wav",
                                            "-",
                                            "-",
                                            "-",
                                            "progs/g_light.mdl",
                                            15};

#if SE_BUILT_Q1
// Quake's eight weapons and three armours (a build with Quake only).
inline constexpr WeaponRow kQ1Weapons[] = {
    {1, Fire::melee, Ammo::none, 0, 0.5f, 1, 20, 0, 64, 0, 0, ge::classic::kQ1ArmViews[0],
     ge::classic::kQ1ArmFireSounds[0], "-", "player/axhit2.wav", "-", "-", 0},
    {2, Fire::pellets, Ammo::shells, 1, 0.5f, 6, 4, 0.04f, 2048, 0, 0, ge::classic::kQ1ArmViews[1],
     ge::classic::kQ1ArmFireSounds[1], "-", "-", "-", "-", 0},
    {3, Fire::pellets, Ammo::shells, 2, 0.7f, 14, 4, 0.07f, 2048, 0, 0, ge::classic::kQ1ArmViews[2],
     ge::classic::kQ1ArmFireSounds[2], "-", "-", "-", "progs/g_shot.mdl", 5},
    {4, Fire::spike, Ammo::nails, 1, 0.1f, 1, 9, 0, 1000, 6, 0, ge::classic::kQ1ArmViews[3],
     ge::classic::kQ1ArmFireSounds[3], "progs/spike.mdl", "-", "-", "progs/g_nail.mdl", 30},
    {5, Fire::spike, Ammo::nails, 2, 0.1f, 1, 18, 0, 1000, 6, 0, ge::classic::kQ1ArmViews[4],
     ge::classic::kQ1ArmFireSounds[4], "progs/s_spike.mdl", "-", "-", "progs/g_nail2.mdl", 30},
    {6, Fire::grenade, Ammo::rockets, 1, 0.6f, 1, 0, 0, 600, 2.5f, 120, ge::classic::kQ1ArmViews[5],
     ge::classic::kQ1ArmFireSounds[5], "progs/grenade.mdl", "weapons/bounce.wav",
     "weapons/r_exp3.wav", "progs/g_rock.mdl", 5},
    {7, Fire::rocket, Ammo::rockets, 1, 0.8f, 1, 100, 0, 1000, 5, 120, ge::classic::kQ1ArmViews[6],
     ge::classic::kQ1ArmFireSounds[6], "progs/missile.mdl", "-", "weapons/r_exp3.wav",
     "progs/g_rock2.mdl", 5},
    {8, Fire::beam, Ammo::cells, 1, 0.1f, 1, 30, 0, 600, 0, 35, ge::classic::kQ1ArmViews[7],
     ge::classic::kQ1ArmFireSounds[7], "-", "-", "-", "progs/g_light.mdl", 15},
};
inline constexpr ArmourRow kQ1Armour[] = {
    {1, ge::classic::kQ1Armours[1].share, ge::classic::kQ1Armours[1].value, 0, "progs/armor.mdl",
     "items/armor1.wav"},
    {2, ge::classic::kQ1Armours[2].share, ge::classic::kQ1Armours[2].value, 1, "progs/armor.mdl",
     "items/armor1.wav"},
    {3, ge::classic::kQ1Armours[3].share, ge::classic::kQ1Armours[3].value, 2, "progs/armor.mdl",
     "items/armor1.wav"},
};
inline constexpr Arsenal kQ1Arsenal{kQ1Weapons, kQ1Armour};
#endif  // SE_BUILT_Q1

inline constexpr std::string_view kFireWords[] = {"melee",
                                                  "pellets",
                                                  "spike",
                                                  "grenade",
                                                  "rocket",
                                                  "beam",
                                                  "flame",
                                                  "q2_blaster",
                                                  "q2_shotgun",
                                                  "q2_super_shotgun",
                                                  "q2_machinegun",
                                                  "q2_chaingun",
                                                  "q2_grenade_launcher",
                                                  "q2_rocket_launcher",
                                                  "q2_hyperblaster",
                                                  "q2_railgun",
                                                  "q2_bfg",
                                                  "q3_gauntlet",
                                                  "q3_machinegun",
                                                  "q3_shotgun",
                                                  "q3_grenade_launcher",
                                                  "q3_rocket_launcher",
                                                  "q3_lightning",
                                                  "q3_railgun",
                                                  "q3_plasma",
                                                  "q3_bfg"};
inline constexpr std::string_view kAmmoWords[] = {"none", "shells", "nails", "rockets", "cells"};

// A number as the shortest text that reads back as the same float ("0.04", "2.5", "120").
inline std::string number_text(float v) {
  char buf[32];
  const auto r = std::to_chars(buf, buf + sizeof buf, v);
  return std::string(buf, r.ptr);
}

// A weapon row as the program reads it: the fields in order, a space between.
inline std::string weapon_text(const WeaponRow& w) {
  std::string t;
  for (const std::string& f :
       {std::string(kFireWords[static_cast<int>(w.fire)]),
        std::string(kAmmoWords[static_cast<int>(w.ammo)]), number_text(float(w.cost)),
        number_text(w.refire), number_text(float(w.count)), number_text(w.damage),
        number_text(w.spread), number_text(w.reach), number_text(w.life), number_text(w.splash),
        std::string(w.view), std::string(w.fire_sound), std::string(w.missile),
        std::string(w.land_sound), std::string(w.blast_sound), std::string(w.pickup),
        number_text(float(w.pickup_ammo))}) {
    if (!t.empty()) t += ' ';
    t += f;
  }
  if (w.ammo_most > 0 || w.lift > 0) t += ' ' + number_text(float(w.ammo_most));
  if (w.lift > 0) t += ' ' + number_text(float(w.lift));
  return t;
}

// An armour row as the program reads it.
inline std::string armour_text(const ArmourRow& a) {
  return number_text(a.absorb) + " " + number_text(float(a.amount)) + " " +
         number_text(float(a.skin)) + " " + std::string(a.model) + " " + std::string(a.sound) +
         (a.most != 0 || a.lift > 0 ? " " + number_text(float(a.most)) : "") +
         (a.lift > 0 ? " " + number_text(float(a.lift)) : "");
}

// The server's console lines that give the program `arsenal`.
inline std::vector<std::string> arsenal_lines(const Arsenal& arsenal) {
  std::vector<std::string> lines;
  for (const WeaponRow& w : arsenal.weapons)
    lines.push_back("set arsenal_weapon" + std::to_string(w.slot) + " \"" + weapon_text(w) + "\"");
  for (const ArmourRow& a : arsenal.armour)
    lines.push_back("set arsenal_armour" + std::to_string(a.slot) + " \"" + armour_text(a) + "\"");
  for (const ItemLook& l : arsenal.looks)
    lines.push_back("set " + std::string(l.setting) + " \"" + std::string(l.model) + " " +
                    std::string(l.sound) + " " + std::to_string(l.lift) +
                    (l.amount > 0 || l.limit > 0 ? " " + std::to_string(l.amount) : "") +
                    (l.limit > 0 ? " " + std::to_string(l.limit) : "") + "\"");
  if (!arsenal.pickup_sound.empty())
    lines.push_back("set arsenal_pickup \"" + std::string(arsenal.pickup_sound) + "\"");
  return lines;
}

}  // namespace shooters_edge::profiles
