// The roster, the smaller kinds: each kind's numbers and attacks over the minds in campaign_ai.cpp.
// The rifleman, the hound, the swordsman, the brute (and its marksman, the same), the ghoul, the
// flyer and the eel. The classnames are the maps'; the models and sounds are the pack's names,
// mapped to our own by content/classic.assetmap.
//
// ge:summary The campaign's smaller monsters in C++: rifleman, hound, swordsman, brute,
// ge:summary ghoul, flyer
// ge:keywords campaign native-campaign monster_army monster_dog monster_knight monster_ogre
// ge:keywords monster_zombie monster_wizard monster_fish roster
// ge:skill progs shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#include <cstdint>

#include "shooters_edge/q1/defs/q1_monster_mind.hpp"
#include "shooters_edge/q1/server/rules_campaign_decl.hpp"

namespace shooters_edge::server::rules::campaign {

namespace gc = ge::classic;

namespace {

// The rules' string for a row's text, which the rules' list must hold (the roster test checks it).
St st(std::string_view text) { return st_of(text); }

float drop_of(gc::Q1Drop d) {
  switch (d) {
    case gc::Q1Drop::shells:
      return kDropShells;
    case gc::Q1Drop::rockets:
      return kDropRockets;
    case gc::Q1Drop::cells:
      return kDropCells;
    case gc::Q1Drop::none:
      break;
  }
  return 0;
}

void frames(A& q, Fd k, gc::Q1Frames f) {
  if (f.set()) set_frames(q, k, f.first, f.last);
}

}  // namespace

// Every text a row of Quake's roster names is one of the rules' strings.
static_assert([] {
  for (const gc::Q1MonsterKind& k : gc::kQ1Monsters) {
    for (std::string_view t : {k.model, k.head, k.thrown, k.gibs, k.death, k.gib_noise})
      if (!t.empty() && st_of(t) == kStringCount) return false;
    for (std::string_view t : k.sounds)
      if (!t.empty() && st_of(t) == kStringCount) return false;
    for (std::string_view t : k.sight)
      if (!t.empty() && st_of(t) == kStringCount) return false;
  }
  return true;
}());

void q1_kind_begin(A& q, const gc::Q1MonsterKind& k) {
  q.precache_model(q.s(st(k.model)));
  // A head of its own is precached here; a gib in its place is the world's.
  if (k.head.starts_with("progs/h_")) q.precache_model(q.s(st(k.head)));
  if (!k.thrown.empty()) q.precache_model(q.s(st(k.thrown)));
  for (std::string_view snd : k.sounds)
    if (!snd.empty()) q.precache_sound(q.s(st(snd)));
  St sight = k.sight[0].empty() ? s_empty : st(k.sight[0]);
  if (const int n = gc::q1_sight_count(k); n > 1) {  // one of n calls, by one draw
    const float r = q.random();
    sight = st(k.sight[n - 1]);
    for (int c = 0; c < n - 1; c++)
      if (r < static_cast<float>(c + 1) / static_cast<float>(n)) {
        sight = st(k.sight[c]);
        break;
      }
  }
  monster_kind(q, sight, k.death.empty() ? s_empty : st(k.death), st(k.head), k.gib, k.walk, k.run);
  const int32_t me = q.self();
  if (!k.gibs.empty()) q.set_i(me, f_gib_model, q.s(st(k.gibs)));
  if (k.gib_first) q.set_f(me, f_gib_first, 1);
  if (!k.gib_noise.empty()) q.set_i(me, f_gib_noise, q.s(st(k.gib_noise)));
  if (k.blast_share != 0) q.set_f(me, f_blast_share, k.blast_share);
  if (k.death_solid != 0) q.set_f(me, f_death_solid, k.death_solid);
  if (k.drop != gc::Q1Drop::none) q.set_f(me, f_drop_ammo, drop_of(k.drop));
  frames(q, f_fr_stand, k.stand);
  frames(q, f_fr_walk, k.walk_frames);
  frames(q, f_fr_run, k.run_frames);
  frames(q, f_fr_melee, k.melee);
  frames(q, f_fr_missile, k.missile);
  frames(q, f_fr_leap, k.leap);
  frames(q, f_fr_pain, k.pain_frames);
  frames(q, f_fr_death, k.death_frames);
  frames(q, f_fr_death2, k.death2);
}

void q1_kind_start(A& q, const gc::Q1MonsterKind& k) {
  const Vec3 lo{k.mins[0], k.mins[1], k.mins[2]}, hi{k.maxs[0], k.maxs[1], k.maxs[2]};
  const int32_t mdl = q.s(st(k.model));
  switch (k.body) {
    case gc::Q1Body::walks:
      walkmonster_start(q, mdl, k.health, lo, hi);
      break;
    case gc::Q1Body::flies:
      flymonster_start(q, mdl, k.health, lo, hi);
      break;
    case gc::Q1Body::swims:
      swimmonster_start(q, mdl, k.health, lo, hi);
      break;
  }
}

// Off the ground toward the enemy: `fwd` along its facing and `up`, a unit raised, `touch` its
// contact while in the air.
void leap_off(A& q, float fwd, float up, Fn touch) {
  face_enemy(q);
  const int32_t me = q.self();
  q.makevectors(q.v(me, q.L.f.angles));
  q.set_v(me, q.L.f.velocity, q.v_forward() * fwd + Vec3{0, 0, up});
  Vec3 o = q.v(me, q.L.f.origin);
  o.z = o.z + 1;
  q.set_v(me, q.L.f.origin, o);
  q.setorigin(me, q.v(me, q.L.f.origin));
  lands_no_flag(q, me);
  q.set_i(me, q.L.f.touch, q.fn(touch));
}

// THE RIFLEMAN (monster_army): 30 health, a four-pellet blast after a short wind-up.
namespace {

void army_fire(A& q) {
  const int32_t me = q.self();
  const Vec3 from = q1_weapon_at(q, "monster_army");
  aim_along(q, enemy_origin(q) + q.v(q.i(me, q.L.f.enemy), q.L.f.view_ofs) - from);
  q.sound(me, kChanWeapon, q.s(s_soldier_sattck1_wav), 1, kAttnNorm);
  q.set_f(me, q.L.f.effects, bor(q.f(me, q.L.f.effects), kEfMuzzleflash));
  fire_pellets_from(q, from, 4, 4, 0.1f, 2048);
}

void no_flash(A& q) {
  const float e = q.f(q.self(), q.L.f.effects);
  q.set_f(q.self(), q.L.f.effects, e - band(e, kEfMuzzleflash));
}

}  // namespace

// Four steps aiming, the shot, three steps to recover.
void army_attack(A& q) {
  think_again(q, fn_army_attack);
  no_flash(q);
  anim_tick(q);
  if (anim_step(q) <= 4) face_enemy(q);
  if (anim_step(q) == 5) army_fire(q);
  if (anim_step(q) >= 8) monster_run(q);
}

void army_missile(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_missile));
  army_attack(q);
}

// Flinches for 0.3 s.
void army_flinch(A& q) { flinch(q, fn_army_flinch, q1_mind::pain_of("monster_army").frames); }

void army_pain(A& q) {
  hold_pain(q, q1_mind::pain_of("monster_army").wait);
  if (q.random() < 0.5f)
    q.sound(q.self(), kChanVoice, q.s(s_soldier_pain1_wav), 1, kAttnNorm);
  else
    q.sound(q.self(), kChanVoice, q.s(s_soldier_pain2_wav), 1, kAttnNorm);
  anim_begin(q, q.v(q.self(), f_fr_pain));
  army_flinch(q);
}

void monster_army(A& q) {
  if (on(q.deathmatch())) {
    q.remove(q.self());
    return;
  }
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_army");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_missile, q.fn(fn_army_missile));
  q.set_i(me, f_th_pain, q.fn(fn_army_pain));
  q.set_i(me, f_th_die, q.fn(fn_monster_die));
  q1_kind_start(q, k);
}

// THE HOUND (monster_dog): 25 health, a bite, and a leap that bites on contact.
void dog_bite_step(A& q) {
  think_again(q, fn_dog_bite_step);
  anim_tick(q);
  ai_charge(q, 12);
  if (anim_step(q) == 3) {
    q.sound(q.self(), kChanVoice, q.s(s_dog_dattack1_wav), 1, kAttnNorm);
    melee_blow(q, 8);
  }
  if (anim_step(q) >= 5) monster_run(q);
}

void dog_melee(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_melee));
  dog_bite_step(q);
}

// In the air: the first thing that takes damage it meets at speed is bitten.
void dog_leap_touch(A& q) {
  const int32_t me = q.self();
  const int32_t other = q.other();
  const bool hurts = q.f(other, q.L.f.takedamage) != 0;
  const bool fast = q.vlen(q.v(me, q.L.f.velocity)) > 300;
  if (hurts & fast) {
    q.set_i(other, f_deathtype, q.s(s_mauled));
    damage(q, other, me, me, 10 + 10 * q.random());
    q.set_i(q.self(), q.L.f.touch, q.fn(fn_noop));
  }
}

// On the ground again it runs (stuck in the air, on a monster or a ledge's lip: it runs anyway).
void dog_leap_step(A& q) {
  think_again(q, fn_dog_leap_step);
  anim_tick(q);
  if ((anim_step(q) > 2) & (band(q.f(q.self(), q.L.f.flags), kFlOnground) != 0)) {
    q.set_i(q.self(), q.L.f.touch, q.fn(fn_noop));
    monster_run(q);
  }
  if (anim_step(q) > 30) {
    q.set_i(q.self(), q.L.f.touch, q.fn(fn_noop));
    monster_run(q);
  }
}

namespace {

void dog_leap(A& q) {
  leap_off(q, 300, 200, fn_dog_leap_touch);
  q.sound(q.self(), kChanVoice, q.s(s_dog_dattack1_wav), 1, kAttnNorm);
  anim_begin(q, q.v(q.self(), f_fr_leap));
  dog_leap_step(q);
}

// The hound's own decision: the bite in melee range; the leap from 80 to 150 units off, the enemy
// not far above or below.
bool dog_decides(A& q) {
  const int32_t me = q.self();
  if (range_to(q, q.i(me, q.L.f.enemy)) == kRangeMelee) {
    const int32_t enemy = q.i(me, q.L.f.enemy);
    q.traceline(q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs),
                q.v(enemy, q.L.f.origin) + q.v(enemy, q.L.f.view_ofs), 0, me);
    if (q.gi(q.L.g.trace_ent) == q.i(me, q.L.f.enemy)) {
      q.set_f(me, f_attack_state, kAsMelee);
      return true;
    }
  }
  const Vec3 delta = enemy_origin(q) - q.v(me, q.L.f.origin);
  if (!q1_mind::leaps(q1_mind::kHoundLeap, q.fabs(delta.z), q.vlen(delta))) return false;
  if (q.time() < q.f(me, f_attack_finished)) return false;
  if (!can_see(q, q.i(me, q.L.f.enemy))) return false;
  q.set_f(me, f_attack_finished, q.time() + q1_mind::kHoundLeap.refire);
  dog_leap(q);
  return true;
}

}  // namespace

void dog_check(A& q) { q.ret_f(dog_decides(q) ? 1.0f : 0.0f); }

void dog_flinch(A& q) { flinch(q, fn_dog_flinch, q1_mind::pain_of("monster_dog").frames); }

void dog_pain(A& q) {
  hold_pain(q, q1_mind::pain_of("monster_dog").wait);
  q.sound(q.self(), kChanVoice, q.s(s_dog_dpain1_wav), 1, kAttnNorm);
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_noop));
  anim_begin(q, q.v(q.self(), f_fr_pain));
  dog_flinch(q);
}

void monster_dog(A& q) {
  if (on(q.deathmatch())) {
    q.remove(q.self());
    return;
  }
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_dog");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_melee, q.fn(fn_dog_melee));
  q.set_i(me, f_th_check, q.fn(fn_dog_check));
  q.set_i(me, f_th_pain, q.fn(fn_dog_pain));
  q.set_i(me, f_th_die, q.fn(fn_monster_die));
  q1_kind_start(q, k);
}

// THE SWORDSMAN (monster_knight): 75 health, a sword swung while charging. Six steps: closing in,
// the blade landing on the third and the fifth.
void knight_swing(A& q) {
  think_again(q, fn_knight_swing);
  anim_tick(q);
  ai_charge(q, 10);
  if (anim_step(q) == 1) {
    if (q.random() < 0.5f)
      q.sound(q.self(), kChanWeapon, q.s(s_knight_sword1_wav), 1, kAttnNorm);
    else
      q.sound(q.self(), kChanWeapon, q.s(s_knight_sword2_wav), 1, kAttnNorm);
  }
  if ((anim_step(q) == 3) | (anim_step(q) == 5)) melee_blow(q, 3);
  if (anim_step(q) >= 6) monster_run(q);
}

void knight_melee(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_melee));
  knight_swing(q);
}

// The swordsman's own decision: the swing once the enemy is within 80 units and seen.
void knight_check(A& q) {
  bool yes = false;
  if (enemy_distance(q) <= q1_mind::kKnightReach && can_see(q, q.i(q.self(), q.L.f.enemy))) {
    q.set_f(q.self(), f_attack_state, kAsMelee);
    yes = true;
  }
  q.ret_f(yes ? 1.0f : 0.0f);
}

void knight_flinch(A& q) { flinch(q, fn_knight_flinch, q1_mind::pain_of("monster_knight").frames); }

void knight_pain(A& q) {
  hold_pain(q, q1_mind::pain_of("monster_knight").wait);
  q.sound(q.self(), kChanVoice, q.s(s_knight_khurt_wav), 1, kAttnNorm);
  anim_begin(q, q.v(q.self(), f_fr_pain));
  knight_flinch(q);
}

void monster_knight(A& q) {
  if (no_monsters_here(q)) return;
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_knight");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_melee, q.fn(fn_knight_melee));
  q.set_i(me, f_th_check, q.fn(fn_knight_check));
  q.set_i(me, f_th_pain, q.fn(fn_knight_pain));
  q.set_i(me, f_th_die, q.fn(fn_monster_die));
  q1_kind_start(q, k);
}

// THE BRUTE (monster_ogre): 200 health, a chainsaw and a lobbed grenade. The grenade's blast: 40
// less half the distance to everything near, the brute's own kind too.
void ogre_grenade_blast(A& q) {
  const int32_t me = q.self();
  radius_damage(q, me, q.i(me, q.L.f.owner), 40, q.world(), q.s(s_blown_up_by_a_grenade));
  q.sound(q.self(), kChanVoice, q.s(s_weapons_r_exp3_wav), 1, kAttnNorm);
  effect_explosion(q, q.v(q.self(), q.L.f.origin));
  q.remove(q.self());
}

void ogre_grenade_touch(A& q) {
  if (q.other() == q.i(q.self(), q.L.f.owner)) return;
  if (q.f(q.other(), q.L.f.takedamage) == kDamageAim) {
    ogre_grenade_blast(q);
    return;
  }
  q.sound(q.self(), kChanVoice, q.s(s_weapons_bounce_wav), 1, kAttnNorm);
}

// Five steps: aiming, the grenade (600 at the enemy, 200 up, bouncing, a 2.5 s fuse), recovering.
void ogre_throw(A& q) {
  think_again(q, fn_ogre_throw);
  anim_tick(q);
  if (anim_step(q) <= 2) face_enemy(q);
  if (anim_step(q) == 3) {
    q.sound(q.self(), kChanWeapon, q.s(s_weapons_grenade_wav), 1, kAttnNorm);
    const int32_t g =
        monster_missile_from(q, q1_weapon_at(q, "monster_ogre"), q.s(s_grenade_mdl), 600, 0, 200);
    q.set_f(g, q.L.f.movetype, kMovetypeBounce);
    q.set_v(g, q.L.f.avelocity, {300, 300, 300});
    q.set_i(g, q.L.f.touch, q.fn(fn_ogre_grenade_touch));
    q.set_i(g, q.L.f.think, q.fn(fn_ogre_grenade_blast));
    q.set_f(g, q.L.f.nextthink, q.time() + 2.5f);
  }
  if (anim_step(q) >= 5) monster_run(q);
}

void ogre_missile(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_missile));
  ogre_throw(q);
}

// Eight steps of the saw, closing in, biting on four of them.
void ogre_saw(A& q) {
  think_again(q, fn_ogre_saw);
  anim_tick(q);
  ai_charge(q, 6);
  if (anim_step(q) == 1) q.sound(q.self(), kChanWeapon, q.s(s_ogre_ogsawatk_wav), 1, kAttnNorm);
  if ((anim_step(q) >= 3) & (anim_step(q) <= 6)) melee_blow(q, 4);
  if (anim_step(q) >= 8) monster_run(q);
}

void ogre_melee(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_melee));
  ogre_saw(q);
}

void ogre_flinch(A& q) { flinch(q, fn_ogre_flinch, q1_mind::pain_of("monster_ogre").frames); }

void ogre_pain(A& q) {
  hold_pain(q, q1_mind::pain_of("monster_ogre").wait);
  q.sound(q.self(), kChanVoice, q.s(s_ogre_ogpain1_wav), 1, kAttnNorm);
  anim_begin(q, q.v(q.self(), f_fr_pain));
  ogre_flinch(q);
}

void monster_ogre(A& q) {
  if (no_monsters_here(q)) return;
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_ogre");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_melee, q.fn(fn_ogre_melee));
  q.set_i(me, f_th_missile, q.fn(fn_ogre_missile));
  q.set_i(me, f_th_pain, q.fn(fn_ogre_pain));
  q.set_i(me, f_th_die, q.fn(fn_monster_die));
  q1_kind_start(q, k);
}

void monster_ogre_marksman(A& q) { monster_ogre(q); }

// THE GHOUL (monster_zombie): 60 health that every hit short of a big one gives back.
namespace {
constexpr float kGhoulHealth = gc::q1_monster("monster_zombie")->health;
constexpr float kGhoulKnockdown = 25;  // a single hit this big knocks it down
constexpr float kGhoulFelt = 9;        // and one under this it does not even feel
constexpr float kGhoulStagger_s = 3;   // hit again this soon after it reeled, any hit does
}  // namespace

// Thrown flesh: 600 at the enemy, 200 up, 10 on what it hits.
void ghoul_throw(A& q) {
  think_again(q, fn_ghoul_throw);
  anim_tick(q);
  if (anim_step(q) <= 3) face_enemy(q);
  if (anim_step(q) == 4) {
    q.sound(q.self(), kChanWeapon, q.s(s_zombie_z_shot1_wav), 1, kAttnNorm);
    const int32_t m = monster_missile_from(q, q1_weapon_at(q, "monster_zombie"), q.s(s_zom_gib_mdl),
                                           600, 10, 200);
    q.set_i(m, f_deathtype, q.s(s_hit_by_flesh));
  }
  if (anim_step(q) >= 6) monster_run(q);
}

void ghoul_missile(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_missile));
  ghoul_throw(q);
}

// Down: not solid to shots for five seconds, then up again with full health.
void ghoul_down(A& q) {
  think_again(q, fn_ghoul_down);
  anim_tick(q);
  if (anim_step(q) == 50) {
    const int32_t me = q.self();
    q.set_f(me, q.L.f.solid, kSolidSlidebox);
    q.set_f(me, q.L.f.takedamage, kDamageAim);
    Vec3 a = q.v(me, q.L.f.angles);
    a.z = 0;
    q.set_v(me, q.L.f.angles, a);
    q.setorigin(me, q.v(me, q.L.f.origin) + Vec3{0, 0, 16});
    q.set_f(me, q.L.f.health, kGhoulHealth);
    q.sound(me, kChanVoice, q.s(s_zombie_z_idle_wav), 1, kAttnIdle);
  }
  if (anim_step(q) >= 55) monster_run(q);
}

// A hit it lives through is shrugged off (its health back), unless it is big enough to knock it
// down or finds it on its heels from the last; it still turns on whoever hit it.
void ghoul_hurt(A& q) {
  const int32_t me = q.self();
  const float taken = kGhoulHealth - q.f(me, q.L.f.health);
  q.set_f(me, q.L.f.health, kGhoulHealth);
  // Reeling from a hit, the next ones only keep it on its heels; the first after that, while it is,
  // puts it down however small (an axe's second round does).
  const bool reels = q.time() < q.f(me, f_pain_finished);
  const bool falls = taken >= kGhoulKnockdown ||
                     (taken >= kGhoulFelt && !reels && q.time() < q.f(me, f_stagger_until));
  if (taken >= kGhoulFelt) q.set_f(me, f_stagger_until, falls ? 0 : q.time() + kGhoulStagger_s);
  monster_hurt(q);
  if (!falls) return;
  q.sound(q.self(), kChanVoice, q.s(s_zombie_z_fall_wav), 1, kAttnNorm);
  q.set_f(q.self(), q.L.f.solid, kSolidNot);
  q.set_f(q.self(), q.L.f.takedamage, kDamageNo);
  Vec3 a = q.v(q.self(), q.L.f.angles);
  a.z = 90;
  q.set_v(q.self(), q.L.f.angles, a);
  q.setorigin(q.self(), q.v(q.self(), q.L.f.origin) - Vec3{0, 0, 16});
  anim_begin(q, q.v(q.self(), f_fr_pain));
  ghoul_down(q);
}

void ghoul_pain(A& q) {
  hold_pain(q, q1_mind::pain_of("monster_zombie").wait);
  q.sound(q.self(), kChanVoice, q.s(s_zombie_z_pain_wav), 1, kAttnNorm);
}

// Only a single blow of its whole health (an explosion, say) ends it, in pieces.
void ghoul_die(A& q) {
  q.set_f(q.self(), q.L.f.health, -1000);  // whatever killed it: it always bursts
  monster_die(q);
}

void monster_zombie(A& q) {
  if (no_monsters_here(q)) return;
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_zombie");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_missile, q.fn(fn_ghoul_missile));
  q.set_i(me, f_th_pain, q.fn(fn_ghoul_pain));
  q.set_i(me, f_th_die, q.fn(fn_ghoul_die));
  q1_kind_start(q, k);
  q.set_i(q.self(), f_th_hurt, q.fn(fn_ghoul_hurt));
}

// THE FLYER (monster_wizard): 80 health, its own test (q1_mind::scrag_check), hunting straight on
// its fly frames or sliding square to him on its hover frames. Its spit: 10 frames, two spits at
// 600, 9 each, 0.3 s and 0.8 s in; at its end a flat 2 s wait (none at skill 3), then a slide if he
// is near and seen, else straight. Its pain: the cry on every hit, the flinch only when 70 × a
// draw is no more than the blow.
void wizard_mode(A& q, q1_mind::Mode m) {
  if (m == q1_mind::Mode::keep) return;
  const bool slide = m == q1_mind::Mode::slide;
  q.set_f(q.self(), f_attack_state, slide ? kAsSlide : kAsStraight);
  if (slide)
    set_frames(q, f_fr_run, 0, 14);  // the hover
  else
    set_frames(q, f_fr_run, 15, 28);  // the fly
}

// Its own test, with him in sight and its wait spent: out of range or with no clear shot it goes
// straight; else one draw, an attack at 0.9, 0.6 or 0.2 by range, failing it a slide nearer than
// mid range, straight at mid.
void wizard_check(A& q) {
  const int32_t me = q.self();
  const int32_t enemy = q.i(me, q.L.f.enemy);
  if (!can_see(q, enemy) || q.time() < q.f(me, f_attack_finished)) {
    q.ret_f(0);
    return;
  }
  const auto eye = [&q](int32_t e) { return q.v(e, q.L.f.origin) + q.v(e, q.L.f.view_ofs); };
  q.traceline(eye(me), eye(enemy), 0, me);
  const bool clear = !((q.gf(q.L.g.trace_inopen) != 0) & (q.gf(q.L.g.trace_inwater) != 0)) &&
                     q.gi(q.L.g.trace_ent) == enemy;
  const auto r = static_cast<q1_mind::Range>(range_to(q, enemy));
  const q1_mind::ScragTurn t = q1_mind::scrag_check(r, clear, [&q] { return q.random(); });
  wizard_mode(q, t.mode);
  if (t.attack) q.set_f(me, f_attack_state, kAsMissile);
  q.ret_f(t.attack ? 1.0f : 0.0f);
}

void wizard_spit(A& q) {
  think_again(q, fn_wizard_spit);
  anim_tick(q);
  face_enemy(q);
  if ((anim_step(q) == 4) | (anim_step(q) == 9)) {  // 0.3 s and 0.8 s in
    q.sound(q.self(), kChanWeapon, q.s(s_wizard_wattack_wav), 1, kAttnNorm);
    const Vec3 from = q1_weapon_at(q, "monster_wizard", anim_step(q) == 4 ? 0 : 1);
    const int32_t m = monster_missile_from(q, from, q.s(s_w_spike_mdl), 600, 9, 0);
    q.set_i(m, f_deathtype, q.s(s_spat_on));
  }
  if (anim_step(q) < 10) return;
  const int32_t me = q.self();
  const int32_t enemy = q.i(me, q.L.f.enemy);
  q.set_f(me, f_attack_finished,
          q.time() + (q.cvar(q.s(s_skill)) >= 3 ? 0.0f : q1_mind::kScragWait));
  const bool seen = (enemy != 0) && can_see(q, enemy);
  wizard_mode(q, q1_mind::scrag_after_spit(static_cast<q1_mind::Range>(range_to(q, enemy)), seen));
  monster_run(q);
}

void wizard_missile(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_missile));
  wizard_spit(q);
}

void wizard_flinch(A& q) { flinch(q, fn_wizard_flinch, q1_mind::pain_of("monster_wizard").frames); }

void wizard_pain(A& q) {
  const int32_t me = q.self();
  const float health = q.f(me, q.L.f.health);
  float had = q.f(me, f_last_health);
  if (had < health) had = 80;  // the first blow (none kept yet)
  q.set_f(me, f_last_health, health);
  hold_pain(q, q1_mind::pain_of("monster_wizard").wait);
  q.sound(me, kChanVoice, q.s(s_wizard_wpain_wav), 1, kAttnNorm);
  if (!q1_mind::flinches("monster_wizard", had - health, [&q] { return q.random(); })) return;
  anim_begin(q, q.v(me, f_fr_pain));
  wizard_flinch(q);
}

// Dead, it falls.
void wizard_die(A& q) {
  monster_die(q);
  const int32_t me = q.self();
  const float flags = q.f(me, q.L.f.flags);
  q.set_f(me, q.L.f.flags, flags - band(flags, kFlFly));
  q.set_f(me, q.L.f.movetype, kMovetypeToss);
}

void monster_wizard(A& q) {
  if (no_monsters_here(q)) return;
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_wizard");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_missile, q.fn(fn_wizard_missile));
  q.set_i(me, f_th_check, q.fn(fn_wizard_check));
  q.set_i(me, f_th_pain, q.fn(fn_wizard_pain));
  q.set_i(me, f_th_die, q.fn(fn_wizard_die));
  q1_kind_start(q, k);
}

// THE EEL (monster_fish): 25 health, a bite.
void fish_bite_step(A& q) {
  think_again(q, fn_fish_bite_step);
  anim_tick(q);
  ai_charge(q, 10);
  if (anim_step(q) == 3) {
    q.sound(q.self(), kChanVoice, q.s(s_fish_bite_wav), 1, kAttnNorm);
    melee_blow_n(q, 2, 3);
  }
  if (anim_step(q) >= 5) monster_run(q);
}

void fish_melee(A& q) {
  anim_begin(q, q.v(q.self(), f_fr_melee));
  fish_bite_step(q);
}

void fish_pain(A& q) {
  hold_pain(q, q1_mind::pain_of("monster_fish").wait);
  anim_begin(q, q.v(q.self(), f_fr_pain));
  wizard_flinch(q);
}

void monster_fish(A& q) {
  if (no_monsters_here(q)) return;
  const gc::Q1MonsterKind& k = *gc::q1_monster("monster_fish");
  q1_kind_begin(q, k);
  const int32_t me = q.self();
  q.set_i(me, f_th_melee, q.fn(fn_fish_melee));
  q.set_i(me, f_th_pain, q.fn(fn_fish_pain));
  q.set_i(me, f_th_die, q.fn(fn_monster_die));
  q1_kind_start(q, k);
}

}  // namespace shooters_edge::server::rules::campaign
