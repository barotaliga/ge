// QUAKE'S MONSTERS' ATTACKS, one code for every rules that runs them: Quake's own campaign
// (games/q1/server/rules_campaign_monsters*.cpp) and Quake II's rules under classic remix's
// `cr_monsters q1` (games/q2/server/q2_quake_monsters.cpp). An attack is a row of steps, a tenth of
// a second each, the first in the think that chose it; `step` says what step `n` (from 1) of a
// kind's attack does, in the order Quake does it, and the world it happens in is a host:
//
//   struct Host {
//     float roll();                      // 0..1, a draw
//     float foe_dist();                  // origin to origin
//     bool sees_foe();
//     void aim();                        // turned to him
//     void charge(float dist);           // turned to him, a step in until the blow reaches
//     void say(Voice, std::string_view);  // a sound, on its voice or its weapon
//     void flash(bool lit);              // its muzzle's light
//     void pellets(int count, float points, float spread);   // from its gun at his eye
//     void blow(int draws, float factor);     // in reach and seen: the draws' sum × factor
//     void claws(float points);          // points on him, whatever the distance
//     void hurl(const Thrown&, int n, float aside);   // from its muzzle for shot `n`, `aside`
//                                        // of the way off to the right
//     void stroke(float reach, float points);         // lightning along the line to his eye
//     float claw();  void set_claw(float);            // the shambler's swipe or smash, kept
//   };
//
// The leaps are numbers (`leap_of`): the flight and the landing are the world's.
//
// ge:summary Quake's monsters' attacks step by step, over a host: one code in Quake and Quake II
// ge:keywords q1_acts monster-attack one-path remix cr_monsters scrag-spit vore-ball zombie-flesh
// ge:keywords knight-charge shambler-lightning hell-knight-fan ogre-grenade leap
// ge:skill classic shooter
// ge:test tests/shooters_edge_q1_monster_attacks_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <cstdint>
#include <string_view>

namespace ge::classic::q1_acts {

enum class Slot : uint8_t { melee, missile, charge };
enum class Voice : uint8_t { voice, weapon };

// What they throw, by what it is as it lands.
enum class Throw : uint8_t { laser, spit, magic, flesh, grenade, ball };
struct Thrown {
  Throw what = Throw::laser;
  std::string_view model;
  float speed = 0;   // at him
  float hit = 0;     // points on what it meets
  float lob = 0;     // up as well, and it falls; aimed level with its hand
  float splash = 0;  // its blast's points at the middle
  float life = 5;    // s; a grenade's fuse
  float turns = 0;   // s between two turns straight at him, 0 none
};
inline constexpr Thrown kLaser{Throw::laser, "progs/laser.mdl", 600, 15};
inline constexpr Thrown kSpit{Throw::spit, "progs/w_spike.mdl", 600, 9};
inline constexpr Thrown kMagic{Throw::magic, "progs/k_spike.mdl", 300, 9};
inline constexpr Thrown kFlesh{Throw::flesh, "progs/zom_gib.mdl", 600, 10, 200};
inline constexpr Thrown kGrenade{Throw::grenade, "progs/grenade.mdl", 600, 0, 200, 40, 2.5f};
inline constexpr Thrown kBall{Throw::ball, "progs/v_spike.mdl", 400, 110, 0, 40, 20, 0.2f};
inline constexpr float kBallAimsUp = 10;  // over his origin
inline constexpr int kFan = 6;            // the death knight's bolts
inline constexpr float kFanStep = 0.1f;   // of the way flown, between two of them
inline constexpr float kStrokeReach = 600;

// A leap: along its facing and up, how fast it must still go to hurt what it meets, and how much;
// the sounds it makes as it goes, as it strikes and as it lands (empty: none).
struct Leap {
  float along = 0, up = 0, fast = 0, hit = 0, hit_more = 0;
  std::string_view goes{}, strikes{}, lands{};
  constexpr bool leaps() const { return along > 0; }
};
constexpr Leap leap_of(std::string_view kind) {
  if (kind == "monster_dog") return {300, 200, 300, 10, 10, "dog/dattack1.wav"};
  if (kind == "monster_demon1")
    return {600, 250, 400, 40, 10, "demon/djump.wav", {}, "demon/dland2.wav"};
  if (kind == "monster_tarbaby")
    return {600, 200, 400, 10, 10, {}, "blob/hit1.wav", "blob/land1.wav"};
  return {};
}

// Step `n` (from 1) of `kind`'s attack; false when that was its last.
template <class H>
constexpr bool step(H& h, std::string_view kind, Slot slot, int n) {
  if (kind == "monster_army") {  // four steps aiming, the shot, three to recover
    h.flash(false);
    if (n <= 4) h.aim();
    if (n == 5) {
      h.say(Voice::weapon, "soldier/sattck1.wav");
      h.flash(true);
      h.pellets(4, 4, 0.1f);
    }
    return n < 8;
  }
  if (kind == "monster_dog") {  // a bite
    h.charge(12);
    if (n == 3) {
      h.say(Voice::voice, "dog/dattack1.wav");
      h.blow(3, 8);
    }
    return n < 5;
  }
  if (kind == "monster_knight") {  // the blade landing on the third step and the fifth
    h.charge(10);
    if (n == 1) h.say(Voice::weapon, h.roll() < 0.5f ? "knight/sword1.wav" : "knight/sword2.wav");
    if (n == 3 || n == 5) h.blow(3, 3);
    return n < 6;
  }
  if (kind == "monster_ogre" || kind == "monster_ogre_marksman") {
    if (slot == Slot::missile) {  // the grenade
      if (n <= 2) h.aim();
      if (n == 3) {
        h.say(Voice::weapon, "weapons/grenade.wav");
        h.hurl(kGrenade, 0, 0);
      }
      return n < 5;
    }
    h.charge(6);  // the saw, biting on four of its eight steps
    if (n == 1) h.say(Voice::weapon, "ogre/ogsawatk.wav");
    if (n >= 3 && n <= 6) h.blow(3, 4);
    return n < 8;
  }
  if (kind == "monster_zombie") {  // its own flesh, thrown
    if (n <= 3) h.aim();
    if (n == 4) {
      h.say(Voice::weapon, "zombie/z_shot1.wav");
      h.hurl(kFlesh, 0, 0);
    }
    return n < 6;
  }
  if (kind == "monster_wizard") {  // two spits, 0.3 s and 0.8 s in, one from each side
    h.aim();
    if (n == 4 || n == 9) {
      h.say(Voice::weapon, "wizard/wattack.wav");
      h.hurl(kSpit, n == 4 ? 0 : 1, 0);
    }
    return n < 10;
  }
  if (kind == "monster_fish") {  // a bite
    h.charge(10);
    if (n == 3) {
      h.say(Voice::voice, "fish/bite.wav");
      h.blow(2, 3);
    }
    return n < 5;
  }
  if (kind == "monster_demon1") {  // two claws
    h.charge(8);
    if (n == 3 || n == 6) {
      const bool near = h.foe_dist() <= 80;
      const bool seen = h.sees_foe();  // asked either way
      if (near && seen) {
        h.say(Voice::weapon, "demon/dhit2.wav");
        h.claws(10 + 5 * h.roll());
      }
    }
    return n < 8;
  }
  if (kind == "monster_shambler") {
    if (slot == Slot::missile) {  // three strokes of lightning
      h.aim();
      if (n == 1) h.say(Voice::weapon, "shambler/sattck1.wav");
      if (n >= 4 && n <= 6) h.stroke(kStrokeReach, 10);
      return n < 9;
    }
    h.charge(6);  // a swipe or, one time in three, the two-handed smash
    if (n == 1) {
      const bool smash = h.roll() < 0.33f;
      h.set_claw(smash ? 40.0f : 20.0f);
      h.say(Voice::weapon, smash ? "shambler/melee2.wav" : "shambler/melee1.wav");
    }
    if (n == 5) {
      const bool near = h.foe_dist() <= 100;
      const bool seen = h.sees_foe();  // asked either way
      if (near && seen) h.say(Voice::voice, "shambler/smack.wav");
      h.blow(3, h.claw());
    }
    return n < 9;
  }
  if (kind == "monster_shalrath") {  // the homing ball
    h.aim();
    if (n == 1) h.say(Voice::voice, "shalrath/attack.wav");
    if (n == 6) {
      h.say(Voice::weapon, "shalrath/attack2.wav");
      h.hurl(kBall, 0, 0);
    }
    return n < 9;
  }
  if (kind == "monster_enforcer") {  // two bolts
    h.flash(false);
    h.aim();
    if (n == 4 || n == 6) {
      h.say(Voice::weapon, "enforcer/enfire.wav");
      h.flash(true);
      h.hurl(kLaser, 0, 0);
    }
    return n < 9;
  }
  if (kind == "monster_hell_knight") {
    if (slot == Slot::missile) {  // a fan of slow bolts across him
      h.aim();
      if (n == 1) h.say(Voice::voice, "hknight/attack1.wav");
      if (n == 4)
        for (int i = 0; i < kFan; i++) h.hurl(kMagic, 0, (static_cast<float>(i) - 2.5f) * kFanStep);
      return n < 8;
    }
    if (slot == Slot::charge) {  // a dozen steps at speed, the blade landing whenever it reaches
      h.charge(20);
      if (n >= 4 && n <= 10) h.blow(3, 2);
      return n < 12;
    }
    h.charge(10);  // the sword
    if (n == 1) h.say(Voice::weapon, "hknight/slash1.wav");
    if (n == 3 || n == 5) h.blow(3, 3);
    return n < 6;
  }
  return false;
}

}  // namespace ge::classic::q1_acts
