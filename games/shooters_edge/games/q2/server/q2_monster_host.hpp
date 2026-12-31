// Quake II's world as its monsters' attacks see it: the host defs/q2_monster_attacks.hpp runs over
// in Quake II's own rules. Not part of the public API (q2_monsters.hpp).
//
// ge:summary The host Quake II's rules hand the shared monster attacks: foes, muzzles, shots, packs
// ge:keywords q2 monsters q2_acts host one-path monster-attack monster-host
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_monster_attacks.hpp"
#include "shooters_edge/games/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server::monster_ai {

namespace acts = gc::q2_acts;

struct MonsterHost {
  Q2Server& s;
  Q2Monster& m;

  Q2Entity& e() { return body(s, m); }
  const Kind& kind() { return monster_ai::kind(m); }
  double now() { return s.level_time; }
  double roll() { return random01(s); }
  float crandom() { return monster_ai::crandom(s); }
  int skill() { return monster_ai::skill(s); }

  sh::Vec3f at() { return e().origin; }
  float yaw() { return e().angles.y; }
  void face(float yaw, bool turns) {
    m.ideal_yaw = yaw;
    if (turns) e().angles.y = yaw;
  }
  bool foe_lives() { return foe_alive(s, m.enemy); }
  sh::Vec3f foe() { return foe_at(s, m.enemy); }
  void foe_box(sh::Vec3f& lo, sh::Vec3f& hi) { monster_ai::foe_box(s, m.enemy, lo, hi); }
  sh::Vec3f mark(float lead) { return monster_ai::mark(s, m, lead); }
  bool sees_foe() { return reaches(s, m, m.enemy, kOpaque); }
  bool line_to_foe() {
    return reaches(s, m, m.enemy, kShotMask & ~(sh::kSqMonster | sh::kSqDeadMonster));
  }
  static float yaw_to(sh::Vec3f d) { return monster_ai::yaw_to(d); }
  static sh::ViewAxes axes(float yaw) { return sh::angle_vectors({0, yaw, 0}); }

  sh::Vec3f muzzle(const Attack& a, int n, int barrel) {
    return muzzle_of(s, m, a, n, barrel).from;
  }
  sh::Vec3f lob_from(sh::Vec3f from) { return lob_aims_from(s, m, from); }
  void flash(const Attack& a, int n, int barrel, sh::Vec3f to) {
    show_flash(s, m, a, muzzle_of(s, m, a, n, barrel), to);
  }
  void cry(const char* word) { sound(s, m.entity, word); }
  float spread_kept() { return gz_base_spread(s, m); }  // Ground Zero's soldiers' half on hard

  void bolt(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { fire_bolt(s, m, a, from, dir); }
  void bullet(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { fire_bullet(s, m, a, from, dir); }
  void grenade(const Attack& a, sh::Vec3f from, sh::Vec3f dir);
  void rocket(const Attack& a, sh::Vec3f from, sh::Vec3f dir);
  void ball(const Attack& a, sh::Vec3f from, sh::Vec3f dir);
  void rail(const Attack& a, sh::Vec3f from, sh::Vec3f to);
  static void volley_done(const Attack& /*a*/) {}
  void beam(const Attack& a, int i);

  void hurt(int points, sh::Vec3f dir) { hurt_foe(s, m, points, dir); }
  void push(sh::Vec3f by) {
    if (hunted(s, m.enemy)) fight_kick(s, m.enemy, by);
  }
  void stop_and_push(sh::Vec3f by) { push(by - foe_velocity(s, m.enemy)); }
  void line(sh::Vec3f from, sh::Vec3f to) {
    fight_monster_line(s, "te_parasite_attack", m.entity, from, to);
  }
  sh::Vec3f mouth() { return gun_at(e(), gc::kQ2ParasiteMouth); }
  void lift() { e().origin.z += 1; }
  void sparks(sh::Vec3f at) { fight_effect(s, "te_sparks", at); }
  void leap(sh::Vec3f velocity);

  // ---- Ducking and dying ----
  bool has_foe() { return true; }  // a shot at nobody is the attack's own to skip
  void turn_to_foe() { turn(e(), kind(), yaw_to(foe() - at())); }
  void walk(float dist) { step(s, m, forward_of(yaw()) * dist); }
  void duck_box(bool down);
  double duck_low(double kept) {  // Ground Zero's: at least a second, its dodge's hold kept
    const double low = now() + gc::q2_mind::kDuckLow;
    return gz_ai(s) ? std::max(kept, low) : low;
  }
  static sh::Vec3f along(float pitch, float yaw) {
    return sh::angle_vectors({pitch, yaw, 0}).forward;
  }

  // ---- What the packs change ----
  bool own_shot(const Attack& a, sh::Vec3f from) { return gz_base_shoot(s, m, a, from); }
  void begins(const Attack& a);
  double again_more() { return gz_base_again(s, m); }
  int checked(int i, Range r) { return gz_base_pick(s, m, i, r); }
  bool calls_instead(bool melee) { return gz_call_instead(s, m, melee); }
  bool own_choice(bool melee, float dist) {
    if (kind().test != Test::gekk) return false;
    reckoning_choose(s, m, melee, dist);
    return true;
  }
  bool always_fires() { return gz_anger_point(s, m); }  // an anger's point target: at every chance
  bool holds_ground() { return m.hold; }
  void held_fire(Range r);
};

}  // namespace shooters_edge::server::monster_ai
