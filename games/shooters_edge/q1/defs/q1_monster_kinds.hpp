// QUAKE'S MONSTER ROSTER AS DATA: every campaign kind's numbers in one table, read by every rules
// that runs Quake's monsters: the campaign's own spawns (rules/campaign_monsters*.cpp) and Quake
// II's rules wearing them (classic remix's `cr_monsters q1`, q2/defs/q2_monster_kinds.hpp). What a
// kind does (its attacks, leaps and tests) stays code; what it is stays here, so a number changes
// in one place for both. Held bit-exact by the campaign's tests and labs.
//
// - **What it is**: health, the box, the body (walks, flies or swims), its model, its head and
//   the other models it throws, every sound it may make, the calls it makes on sight (one, or one
//   of four drawn), its death call.
// - **How it moves**: a walking and a running step a tenth of a second.
// - **Its frames**: each state's first and last frame in its model (stand, walk, run, melee,
//   missile, leap, pain, two deaths); a state it lacks is unset.
// - **Its death**: below `gib` health it is thrown apart (at or below -1000 never), what its
//   corpse leaves solid for, the ammunition it drops, its gibs' model.
// - **Its pain** (`q1_monster_mind.hpp`'s `pain_of` reads it): how long before the next and how
//   many frames its flinch holds it.
//
// ge:summary Quake's monster roster: health, boxes, bodies, models, sounds, frames, gibs, pain
// ge:keywords q1 monsters roster monster-kinds campaign cr_monsters remix monster-frames
// ge:keywords monster_army monster_dog monster_knight monster_ogre monster_zombie monster_wizard
// ge:keywords monster_fish monster_demon1 monster_shambler monster_shalrath monster_enforcer
// ge:keywords monster_tarbaby monster_hell_knight q1-monster-kinds
// ge:skill classic shooter
// ge:test tests/shooters_edge_q1_monster_kinds_test.cpp
#pragma once

#include "shooters_edge/q1/defs/q1_built.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace ge::classic {

enum class Q1Body : uint8_t { walks, flies, swims };
enum class Q1Drop : uint8_t { none, shells, rockets, cells };

// A state's frames, first to last; unset when the kind has no such state.
struct Q1Frames {
  float first = -1, last = -1;
  constexpr bool set() const { return last >= 0; }
};

struct Q1MonsterKind {  // NOLINT(clang-analyzer-optin.performance.Padding): rows read by name
  std::string_view classname{}, name{};
  Q1Body body = Q1Body::walks;
  float health = 0;
  std::array<float, 3> mins{-16, -16, -24}, maxs{16, 16, 40};
  std::string_view model{}, head{};
  std::string_view thrown{};  // the one other model it throws or fires, if any
  std::string_view gibs{};    // its gibs' model, when not the usual
  std::array<std::string_view, 10> sounds{};
  std::array<std::string_view, 4> sight{};  // one of the set ones, drawn when more than one
  std::string_view death{}, pain{}, gib_noise{};
  float gib = 0;            // thrown apart below this health; at or below kQ1NeverGibbed, never
  float walk = 0, run = 0;  // steps a tenth of a second
  Q1Frames stand{}, walk_frames{}, run_frames{}, melee{}, missile{}, leap{}, pain_frames{},
      death_frames{}, death2{};
  float death_solid = 0;  // what its corpse stays solid for; 0 the usual
  Q1Drop drop = Q1Drop::none;
  bool gib_first = false;              // its gibs fly before its head
  float blast_share = 0;               // the share of a blast it takes; 0 all of it
  float pain_wait = 0, pain_hold = 0;  // s before the next pain; frames a flinch holds it
};

inline constexpr float kQ1NeverGibbed = -1000;

inline constexpr Q1MonsterKind kQ1Monsters[] = {
    {.classname = "monster_army",
     .name = "a rifleman",
     .health = 30,
     .model = "progs/soldier.mdl",
     .head = "progs/h_guard.mdl",
     .sounds = {"soldier/death1.wav", "soldier/idle.wav", "soldier/pain1.wav", "soldier/pain2.wav",
                "soldier/sattck1.wav", "soldier/sight1.wav"},
     .sight = {"soldier/sight1.wav"},
     .death = "soldier/death1.wav",
     .pain = "soldier/pain1.wav",
     .gib = -35,
     .walk = 1,
     .run = 12,
     .stand = {0, 7},
     .walk_frames = {90, 113},
     .run_frames = {73, 80},
     .missile = {81, 89},
     .pain_frames = {40, 45},
     .death_frames = {8, 17},
     .death2 = {18, 28},
     .death_solid = 2,
     .drop = Q1Drop::shells,
     .pain_wait = 1,
     .pain_hold = 3},
    {.classname = "monster_dog",
     .name = "a hound",
     .health = 25,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 40},
     .model = "progs/dog.mdl",
     .head = "progs/h_dog.mdl",
     .gibs = "progs/gib3.mdl",
     .sounds = {"dog/dattack1.wav", "dog/ddeath.wav", "dog/dpain1.wav", "dog/dsight.wav",
                "dog/idle.wav"},
     .sight = {"dog/dsight.wav"},
     .death = "dog/ddeath.wav",
     .pain = "dog/dpain1.wav",
     .gib = -35,
     .walk = 8,
     .run = 18,
     .stand = {69, 77},
     .walk_frames = {78, 85},
     .run_frames = {48, 59},
     .melee = {0, 7},
     .leap = {60, 68},
     .pain_frames = {26, 31},
     .death_frames = {8, 16},
     .death2 = {17, 25},
     .gib_first = true,
     .pain_wait = 1,
     .pain_hold = 3},
    {.classname = "monster_knight",
     .name = "a swordsman",
     .health = 75,
     .model = "progs/knight.mdl",
     .head = "progs/h_knight.mdl",
     .sounds = {"knight/kdeath.wav", "knight/khurt.wav", "knight/ksight.wav", "knight/sword1.wav",
                "knight/sword2.wav", "knight/idle.wav"},
     .sight = {"knight/ksight.wav"},
     .death = "knight/kdeath.wav",
     .pain = "knight/khurt.wav",
     .gib = -40,
     .walk = 3,
     .run = 14,
     .stand = {0, 8},
     .walk_frames = {53, 66},
     .run_frames = {9, 16},
     .melee = {17, 27},
     .pain_frames = {28, 30},
     .death_frames = {76, 85},
     .death2 = {86, 96},
     .death_solid = 2,
     .pain_wait = 1,
     .pain_hold = 3},
    {.classname = "monster_ogre",
     .name = "a brute",
     .health = 200,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 64},
     .model = "progs/ogre.mdl",
     .head = "progs/h_ogre.mdl",
     .thrown = "progs/grenade.mdl",
     .gibs = "progs/gib3.mdl",
     .sounds = {"ogre/ogdrag.wav", "ogre/ogdth.wav", "ogre/ogidle.wav", "ogre/ogpain1.wav",
                "ogre/ogsawatk.wav", "ogre/ogwake.wav", "weapons/grenade.wav",
                "weapons/bounce.wav"},
     .sight = {"ogre/ogwake.wav"},
     .death = "ogre/ogdth.wav",
     .pain = "ogre/ogpain1.wav",
     .gib = -80,
     .walk = 2,
     .run = 14,
     .stand = {0, 8},
     .walk_frames = {9, 24},
     .run_frames = {25, 32},
     .melee = {33, 46},
     .missile = {61, 66},
     .pain_frames = {67, 71},
     .death_frames = {112, 125},
     .death2 = {126, 135},
     .death_solid = 2,
     .drop = Q1Drop::rockets,
     .pain_wait = 1.5f,
     .pain_hold = 4},
    {.classname = "monster_zombie",
     .name = "a ghoul",
     .health = 60,
     .model = "progs/zombie.mdl",
     .head = "progs/h_zombie.mdl",
     .thrown = "progs/zom_gib.mdl",
     .sounds = {"zombie/z_idle.wav", "zombie/z_idle1.wav", "zombie/z_shot1.wav", "zombie/z_gib.wav",
                "zombie/z_pain.wav", "zombie/z_pain1.wav", "zombie/z_fall.wav", "zombie/z_miss.wav",
                "zombie/z_hit.wav", "zombie/idle_w2.wav"},
     .sight = {"zombie/z_idle.wav"},
     .death = "zombie/z_gib.wav",
     .pain = "zombie/z_pain.wav",
     .gib_noise = "zombie/z_gib.wav",
     .gib = 0,
     .walk = 1,
     .run = 6,
     .stand = {0, 14},
     .walk_frames = {15, 33},
     .run_frames = {34, 51},
     .missile = {52, 64},
     .pain_frames = {91, 102},
     .pain_wait = 1,
     .pain_hold = 0},
    {.classname = "monster_wizard",
     .name = "a flyer",
     .body = Q1Body::flies,
     .health = 80,
     .model = "progs/wizard.mdl",
     .head = "progs/h_wizard.mdl",
     .thrown = "progs/w_spike.mdl",
     .gibs = "progs/gib2.mdl",
     .sounds = {"wizard/hit.wav", "wizard/wattack.wav", "wizard/wdeath.wav", "wizard/widle1.wav",
                "wizard/widle2.wav", "wizard/wpain.wav", "wizard/wsight.wav"},
     .sight = {"wizard/wsight.wav"},
     .death = "wizard/wdeath.wav",
     .pain = "wizard/wpain.wav",
     .gib = -40,
     .walk = 8,
     .run = 16,
     .stand = {0, 14},
     .walk_frames = {0, 14},
     .run_frames = {15, 28},
     .missile = {29, 41},
     .pain_frames = {42, 45},
     .death_frames = {46, 53},
     .death_solid = 2,
     .pain_wait = 1,
     .pain_hold = 2},
    {.classname = "monster_fish",
     .name = "an eel",
     .body = Q1Body::swims,
     .health = 25,
     .maxs = {16, 16, 24},
     .model = "progs/fish.mdl",
     .head = "progs/gib2.mdl",
     .sounds = {"fish/bite.wav", "fish/death.wav", "fish/idle.wav"},
     .death = "fish/death.wav",
     .pain = "fish/bite.wav",
     .gib = kQ1NeverGibbed,
     .walk = 8,
     .run = 12,
     .stand = {39, 56},
     .walk_frames = {39, 56},
     .run_frames = {39, 56},
     .melee = {0, 17},
     .pain_frames = {57, 65},
     .death_frames = {18, 38},
     .death_solid = 20,
     .pain_wait = 1,
     .pain_hold = 2},
    {.classname = "monster_demon1",
     .name = "a fiend",
     .health = 300,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 64},
     .model = "progs/demon.mdl",
     .head = "progs/h_demon.mdl",
     .gibs = "progs/gib1.mdl",
     .sounds = {"demon/ddeath.wav", "demon/dhit2.wav", "demon/djump.wav", "demon/dpain1.wav",
                "demon/idle1.wav", "demon/sight2.wav", "demon/dland2.wav"},
     .sight = {"demon/sight2.wav"},
     .death = "demon/ddeath.wav",
     .pain = "demon/dpain1.wav",
     .gib = -80,
     .walk = 8,
     .run = 20,
     .stand = {0, 12},
     .walk_frames = {13, 20},
     .run_frames = {21, 26},
     .melee = {54, 68},
     .leap = {27, 38},
     .pain_frames = {39, 44},
     .death_frames = {45, 53},
     .death_solid = 5,
     .pain_wait = 1,
     .pain_hold = 3},
    {.classname = "monster_shambler",
     .name = "a shambler",
     .health = 600,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 64},
     .model = "progs/shambler.mdl",
     .head = "progs/h_shams.mdl",
     .sounds = {"shambler/sattck1.wav", "shambler/sboom.wav", "shambler/sdeath.wav",
                "shambler/shurt2.wav", "shambler/sidle.wav", "shambler/ssight.wav",
                "shambler/melee1.wav", "shambler/melee2.wav", "shambler/smack.wav"},
     .sight = {"shambler/ssight.wav"},
     .death = "shambler/sdeath.wav",
     .pain = "shambler/shurt2.wav",
     .gib = -60,
     .walk = 8,
     .run = 20,
     .stand = {0, 16},
     .walk_frames = {17, 28},
     .run_frames = {29, 34},
     .melee = {35, 46},
     .missile = {65, 76},
     .pain_frames = {77, 82},
     .death_frames = {83, 93},
     .death_solid = 2,
     .blast_share = 0.5f,
     .pain_wait = 2,
     .pain_hold = 4},
    {.classname = "monster_shalrath",
     .name = "a vore",
     .health = 400,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 64},
     .model = "progs/shalrath.mdl",
     .head = "progs/h_shal.mdl",
     .thrown = "progs/v_spike.mdl",
     .sounds = {"shalrath/attack.wav", "shalrath/attack2.wav", "shalrath/death.wav",
                "shalrath/idle.wav", "shalrath/pain.wav", "shalrath/sight.wav",
                "weapons/r_exp3.wav"},
     .sight = {"shalrath/sight.wav"},
     .death = "shalrath/death.wav",
     .pain = "shalrath/pain.wav",
     .gib = -90,
     .walk = 6,
     .run = 6,
     .stand = {23, 34},
     .walk_frames = {23, 34},
     .run_frames = {23, 34},
     .missile = {0, 10},
     .pain_frames = {11, 15},
     .death_frames = {16, 22},
     .pain_wait = 3,
     .pain_hold = 4},
    {.classname = "monster_enforcer",
     .name = "an enforcer",
     .health = 80,
     .model = "progs/enforcer.mdl",
     .head = "progs/h_mega.mdl",
     .thrown = "progs/laser.mdl",
     .sounds = {"enforcer/death1.wav", "enforcer/enfire.wav", "enforcer/enfstop.wav",
                "enforcer/idle1.wav", "enforcer/pain1.wav", "enforcer/pain2.wav",
                "enforcer/sight1.wav", "enforcer/sight2.wav", "enforcer/sight3.wav",
                "enforcer/sight4.wav"},
     .sight = {"enforcer/sight1.wav", "enforcer/sight2.wav", "enforcer/sight3.wav",
               "enforcer/sight4.wav"},
     .death = "enforcer/death1.wav",
     .pain = "enforcer/pain1.wav",
     .gib = -35,
     .walk = 2,
     .run = 14,
     .stand = {0, 6},
     .walk_frames = {7, 22},
     .run_frames = {23, 30},
     .missile = {31, 40},
     .pain_frames = {66, 69},
     .death_frames = {41, 54},
     .death2 = {55, 65},
     .death_solid = 2,
     .drop = Q1Drop::cells,
     .pain_wait = 1,
     .pain_hold = 3},
    {.classname = "monster_tarbaby",
     .name = "a spawn",
     .health = 80,
     .model = "progs/tarbaby.mdl",
     .head = "progs/gib1.mdl",
     .sounds = {"blob/death1.wav", "blob/hit1.wav", "blob/land1.wav", "blob/sight1.wav"},
     .sight = {"blob/sight1.wav"},
     .gib = kQ1NeverGibbed,
     .walk = 2,
     .run = 2,
     .stand = {0, 24},
     .walk_frames = {0, 24},
     .run_frames = {25, 49},
     .leap = {50, 59}},
    {.classname = "monster_hell_knight",
     .name = "a death knight",
     .health = 250,
     .model = "progs/hknight.mdl",
     .head = "progs/h_hellkn.mdl",
     .thrown = "progs/k_spike.mdl",
     .sounds = {"hknight/attack1.wav", "hknight/death1.wav", "hknight/pain1.wav",
                "hknight/sight1.wav", "hknight/hit.wav", "hknight/slash1.wav", "hknight/idle.wav",
                "hknight/grunt.wav"},
     .sight = {"hknight/sight1.wav"},
     .death = "hknight/death1.wav",
     .pain = "hknight/pain1.wav",
     .gib = -40,
     .walk = 2,
     .run = 16,
     .stand = {0, 8},
     .walk_frames = {9, 28},
     .run_frames = {29, 36},
     .melee = {112, 121},
     .missile = {155, 165},
     .leap = {63, 78},
     .pain_frames = {37, 41},
     .death_frames = {42, 53},
     .death2 = {54, 62},
     .death_solid = 2,
     .pain_wait = 1,
     .pain_hold = 3},
};

// A kind by its classname (the ogre marksman is the ogre); nullptr for none of Quake's.
constexpr const Q1MonsterKind* q1_monster(std::string_view classname) {
  if (classname == "monster_ogre_marksman") classname = "monster_ogre";
  for (const Q1MonsterKind& k : kQ1Monsters)
    if (k.classname == classname) return &k;
  return nullptr;
}

// How many sight calls a kind has to draw from.
constexpr int q1_sight_count(const Q1MonsterKind& k) {
  int n = 0;
  for (std::string_view s : k.sight) n += s.empty() ? 0 : 1;
  return n;
}

}  // namespace ge::classic
