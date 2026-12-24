// Quake II's monsters in the classic campaign, their attacks and bodies (campaign_q2.hpp): the
// roster's kind and attack, the attack's loop and its shots, ducks and dodges, the players' trail
// marks, the chase's state, a monster fitted where it was placed and spawned, and the dead raised.
//
// ge:summary Quake II's monsters in the campaign: attack loops, shots, ducks, dodges, trail, spawn
// ge:keywords campaign q2-monsters attack-loop roster duck dodge trail-marks spawn raise
// ge:skill progs shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#include "shooters_edge/q1/server/rules_campaign_q2_kinds_internal.hpp"

#if SE_BUILT_Q2  // the whole file: Quake II's monsters, in a build with Quake II

namespace shooters_edge::server::rules::campaign {

using namespace detail::campaign_q2_kinds;

namespace detail::campaign_q2_kinds {

float distance_to(A& q, int32_t e) {
  return q.vlen(q.v(e, q.L.f.origin) - q.v(q.self(), q.L.f.origin));
}

// A clear line from its eye to `foe`'s: nothing solid between (monsters ignored), as Quake II's
// sight looks (water does not hide him).
bool clear_to(A& q, int32_t foe) {
  q.traceline(eye_of(q, q.self()), eye_of(q, foe), 1, q.self());
  return q.gf(q.L.g.trace_fraction) >= 1;
}

// A clear shot at `foe`: the line from its eye to his stopped by nothing, or by him.
bool shot_at(A& q, int32_t foe) {
  q.traceline(eye_of(q, q.self()), eye_of(q, foe), 0, q.self());
  return (q.gf(q.L.g.trace_fraction) >= 1) | (q.gi(q.L.g.trace_ent) == foe);
}

float points(A& q, const gc::roster::Attack& a) {
  return static_cast<float>(a.damage) + q.random() * static_cast<float>(a.damage_max - a.damage);
}

// A loop of shots begins: the first after the wind-up, then one every `every` s until its end.
void begin_loop(A& q, const gc::roster::Attack& a, bool first) {
  const int32_t me = q.self();
  float every = a.every, loop = a.loop;
  if (!first) {
    if (a.again_every > 0) every = a.again_every;
    if (a.again_loop > 0) loop = a.again_loop;
  }
  if (a.fire == Fire::burst && loop == 0) {
    loop = a.burst_min + q.random() * (a.burst_max - a.burst_min);
    every = 0.1f;
  } else if (a.fire == Fire::rockets && every == 0 && a.count > 1) {
    every = 0.2f;
    loop = 0.2f * static_cast<float>(a.count);
  } else if (loop == 0) {
    loop = 0.05f;  // one shot
  }
  const float start = first ? q.time() + a.windup : q.time();
  q.set_f(me, f_sq_next, start);
  q.set_f(me, f_sq_every, every > 0 ? every : loop + 1);
  q.set_f(me, f_sq_end, start + loop);
  q.set_f(me, f_sq_rest, 0);
  q.set_f(me, f_sq_shot, first || a.again_loop == 0 ? 0.0f : 1.0f);  // a later loop: past the first
}

namespace {

// How a soldier stands as it fires, by what it is doing.
gc::Q2Stance stance_of(A& q, int run) {
  const int32_t me = q.self();
  if (q.f(me, q.L.f.health) <= 0)
    return q.f(me, q.L.f.frame) < static_cast<float>(gc::q2_mind::kDyingShotSecond)
               ? gc::Q2Stance::falling
               : gc::Q2Stance::fallen;
  if (q.f(me, f_sq_duck_frame) > 0) return gc::Q2Stance::ducked;
  if (q.f(me, f_sq_run_step) > 0) return gc::Q2Stance::running;
  const gc::SqMonsterPoses* p = poses_of(run);
  if (p == nullptr) return gc::Q2Stance::first;
  if (p->attack[2][1].none()) return gc::Q2Stance::burst;  // the heavy guard's one attack
  const bool second = q.v(me, f_fr_now).x == static_cast<float>(p->attack[2][1].first);
  return second ? gc::Q2Stance::second : gc::Q2Stance::first;
}

}  // namespace

// Where shot `n` of its attack `fire` leaves it: its gun's place by the shot (defs/q2_muzzles.hpp),
// a parasite's mouth, else its eye.
Vec3 gun_at(A& q, int run, Fire fire, int n) {
  gc::Q2Muzzle g = gc::kQ2ParasiteMouth;
  if (fire != Fire::drain) {
    const int at = gc::q2_gun_of(kind_of(run), fire, n, 0, stance_of(q, run)).at;
    if (at == 0) return eye_of(q, q.self());
    g = gc::q2_muzzle(at);
  }
  return weapon_at(q, g.ahead, g.right, g.up);
}

// A missile of the kind's from `from` at the enemy, `dmg` on what it strikes.
int32_t missile(A& q, Vec3 from, int model, float speed, float dmg, float lob) {
  return monster_missile_from(q, from, shared(q, model), speed, dmg, lob);
}

// A grenade from `from` at the enemy, lobbed, `dmg` on its blast 2.5 s on or on what it strikes.
int32_t grenade(A& q, Vec3 from, float speed, float dmg) {
  const int32_t g = missile(q, from, kSqGrenade, speed, 0, 200);
  q.set_f(g, q.L.f.movetype, kMovetypeBounce);
  q.set_v(g, q.L.f.avelocity, {300, 300, 300});
  q.set_f(g, f_dmg, dmg);
  q.set_i(g, f_deathtype, q.s(s_blown_up_by_a_grenade));
  q.set_i(g, q.L.f.touch, q.fn(fn_sq_grenade_touch));
  q.set_i(g, q.L.f.think, q.fn(fn_sq_blast));
  q.set_f(g, q.L.f.nextthink, q.time() + 2.5f);
  return g;
}

void shoot(A& q, int run, const gc::roster::Attack& a, bool blow) {
  const int32_t me = q.self();
  const int32_t enemy = q.i(me, q.L.f.enemy);
  const Vec3 from = gun_at(q, run, a.fire, static_cast<int>(q.f(me, f_sq_shot)));
  const Vec3 to = eye_of(q, enemy);
  q.sound(me, kChanWeapon, word(q, run, blow ? kSqBlow : kSqShot), 1, kAttnNorm);
  switch (a.fire) {
    case Fire::bolt:
    case Fire::sweep:
      for (int n = 0; n < a.count; n++) {
        const int32_t m = missile(q, from, kSqLaser, a.speed, points(q, a), 0);
        q.set_i(m, f_deathtype, q.s(s_lasered));
      }
      break;
    case Fire::pellets:
    case Fire::burst:
    case Fire::guns:
      aim_along(q, to - from);
      fire_pellets_from(q, from, a.fire == Fire::pellets ? static_cast<float>(a.count) : 1,
                        points(q, a), a.h / 8192, 2048);
      break;
    case Fire::grenade:
      grenade(q, from, a.speed, points(q, a));
      break;
    case Fire::rockets:
    case Fire::bfg: {
      const int32_t r = missile(q, from, kSqRocket, a.speed > 0 ? a.speed : 500, 0, 0);
      q.set_f(r, f_dmg, points(q, a));
      q.set_i(r, f_deathtype, q.s(s_blown_apart));
      q.set_i(r, q.L.f.touch, q.fn(fn_sq_rocket_touch));
      break;
    }
    case Fire::rail: {
      aim_along(q, to - from);
      q.traceline(from, from + q.v_forward() * 8192, 0, me);
      const Vec3 end = q.gv(q.L.g.trace_endpos);
      effect_beam(q, from, end);
      const int32_t hit = q.gi(q.L.g.trace_ent);
      if ((hit != 0) & on(q.f(hit, q.L.f.takedamage))) {
        q.set_i(hit, f_deathtype, q.s(s_shot));
        damage(q, hit, me, me, points(q, a));
      }
      break;
    }
    case Fire::drain:
    case Fire::zap:
    case Fire::tongue:  // a pack's pull and beams land as a blow where it sees him
    case Fire::laser:
      if ((a.fire == Fire::drain) & (q.vlen(to - eye_of(q, me)) > 256)) break;
      if (!can_see(q, enemy)) break;
      if (a.fire == Fire::drain) effect_beam(q, from, to);
      q.set_i(enemy, f_deathtype, q.s(s_mauled));
      damage(q, enemy, me, me, points(q, a));
      break;
    case Fire::club: {
      const Vec3 d = q.v(enemy, q.L.f.origin) - q.v(me, q.L.f.origin);
      if (q.vlen(d) > kind_of(run).maxs.x + 48) break;
      if (!can_see(q, enemy)) break;
      q.set_i(enemy, f_deathtype, q.s(s_mauled));
      damage(q, enemy, me, me, points(q, a));
      if (a.kick != 0)
        q.set_v(enemy, q.L.f.velocity,
                q.v(enemy, q.L.f.velocity) + q.normalize(d) * static_cast<float>(a.kick));
      break;
    }
    case Fire::leap:
      q.set_f(me, f_dmg, points(q, a));
      leap_off(q, a.speed, 250, fn_sq_leap_touch);
      break;
    case Fire::none:
      break;
  }
}

void start_attack(A& q, int slot) {
  const int32_t me = q.self();
  const int run = run_of(q, me);
  q.set_f(me, f_sq_slot, static_cast<float>(slot));
  q.set_f(me, f_sq_loops, 0);
  Vec3 frames = q.v(me, f_fr_run);
  if (const gc::SqMonsterPoses* p = poses_of(run)) {
    const bool two = !p->attack[slot][1].none() && q.random() < 0.5f;
    if (!p->attack[slot][two ? 1 : 0].none()) frames = frames_of(p->attack[slot][two ? 1 : 0]);
  }
  anim_begin(q, frames);
  begin_loop(q, attack_of(kind_of(run), slot), true);
  sq_attack_step(q);
}

// THE DUCK: the kind's row (null for a kind that never ducks), and its box lowered or put back.
const gc::roster::Duck* duck_row(int run) {
  for (const gc::roster::Duck& d : gc::roster::kDucks)
    if (std::string_view(d.classname) == kSqRuns[run].classname) return &d;
  return nullptr;
}

bool soldier(int run) {
  return std::string_view(kSqRuns[run].classname).starts_with("monster_soldier");
}

void duck_box(A& q, int run, bool low) {
  const gc::roster::Kind& k = kind_of(run);
  const float drop = low ? gc::q2_mind::kDuckDrop : 0;
  q.setsize(q.self(), {k.mins.x, k.mins.y, k.mins.z}, {k.maxs.x, k.maxs.y, k.maxs.z - drop});
}

// The duck over: the box back if it is still low, and the run again next think.
void duck_done(A& q, int run) {
  const int32_t me = q.self();
  if (on(q.f(me, f_sq_ducked))) duck_box(q, run, false);
  q.set_f(me, f_sq_duck_frame, 0);
  q.set_f(me, f_sq_ducked, 0);
  q.set_f(me, f_sq_duck_still, 0);
  think_again(q, fn_monster_run);
}

// A shot offered to the monster (self) from player `shooter`, `dist` along its line at `speed`:
// from in front, one in four ducked, a soldier's held past its arrival and at times shot from.
void dodge(A& q, int32_t shooter, float dist, float speed) {
  const int32_t me = q.self();
  const int run = run_of(q, me);
  if ((duck_row(run) == nullptr) | (q.f(me, q.L.f.health) <= 0) | (q.f(me, q.L.f.deadflag) != 0))
    return;
  const Vec3 to = q.normalize(q.v(shooter, q.L.f.origin) - q.v(me, q.L.f.origin));
  q.makevectors({0, q.v(me, q.L.f.angles).y, 0});
  const Vec3 f = q.v_forward();
  if (to.x * f.x + to.y * f.y + to.z * f.z <= gc::q2_mind::kInFront) return;
  const double eta = gc::q2_mind::dodge_eta(dist, kind_of(run).maxs.x, speed);
  if (!gc::q2_mind::dodges(roll_of(q))) return;
  if (q.i(me, q.L.f.enemy) == 0) {  // found silently: no sight call, no shot on the run
    const int32_t call = q.i(me, q.L.f.noise);
    q.set_i(me, q.L.f.enemy, shooter);
    q.set_i(me, q.L.f.noise, q.s(s_empty));
    found_target(q);
    q.set_self(me);
    q.set_i(me, q.L.f.noise, call);
  }
  const gc::q2_mind::DuckPlan p = gc::q2_mind::duck_plan(
      soldier(run), kSqRuns[run].classname == std::string_view("monster_brain"), skill_of(q),
      q.time(), eta, roll_of(q));
  if (p.hold >= 0) q.set_f(me, f_sq_duck_hold, static_cast<float>(p.hold));
  if ((q.f(me, f_sq_duck_frame) > 0) & (on(q.f(me, f_sq_duck_shoot)) == p.shoots))
    return;                         // goes on
  q.set_f(me, f_sq_duck_frame, 1);  // its first frame (frames are kept one up: 0 is none)
  q.set_f(me, f_sq_duck_still, 0);
  q.set_f(me, f_sq_duck_shoot, p.shoots ? 1.0f : 0.0f);
  q.set_i(me, q.L.f.think, q.fn(fn_sq_duck));  // an attack or a flinch cut short
  q.set_f(me, q.L.f.nextthink, q.time());
}

// THE TRAIL: 8 marks, chained by `sq_goal` from the global `sq_trail`; a mark's place, its time
// (`sq_trail_time`) and the way he went (its yaw). Made with the first of Quake II's monsters.
int32_t mark(A& q, int i) {
  int32_t m = q.ge(g_sq_trail);
  for (int n = 0; n < i && m != 0; n++) m = q.i(m, f_sq_goal);
  return m;
}

int32_t new_mark(A& q) {
  const int32_t m = q.spawn();
  q.set_i(m, q.L.f.classname, q.s(s_empty));
  q.set_f(m, q.L.f.solid, kSolidNot);
  q.set_f(m, q.L.f.movetype, kMovetypeNone);
  q.setsize(m, {0, 0, 0}, {0, 0, 0});
  return m;
}

void make_trail(A& q) {
  if (q.ge(g_sq_trail) != 0) return;
  int32_t next = 0;
  for (int i = 0; i < gc::q2_mind::kTrailMarks; i++) {
    const int32_t m = new_mark(q);
    q.set_i(m, f_sq_goal, next);
    next = m;
  }
  q.set_ge(g_sq_trail, next);
  q.set_g(g_sq_trail_head, 0);
}

ChaseState chase_of(A& q, int32_t me) {
  ChaseState c;
  c.lost = on(q.f(me, f_sq_lost));
  c.on_trail = on(q.f(me, f_sq_on_trail));
  c.side_step = on(q.f(me, f_sq_side_step));
  c.real_goal = q.v(me, f_sq_real_goal);
  const int32_t g = q.i(me, f_sq_goal);
  c.goal = g != 0 ? q.v(g, q.L.f.origin) : q.v(me, f_sq_last_sight);
  c.search_time = q.f(me, f_sq_search);
  c.trail_time = q.f(me, f_sq_trail_time);
  return c;
}

// A monster of the other game's whose box does not fit where the map placed it (a bigger box than
// the monster the map was made for: a gladiator in a knight's corner) is moved to the nearest spot
// within 48 units where it does, a walker dropped to the floor again. When no spot fits (a niche a
// door opens, made for a smaller monster) it takes the smaller monsters' box (a man's: 32 wide, 64
// tall) where it stands, so it can walk out when the door opens, rather than stay stuck in the
// wall. Only the map's brushes are asked, not the monsters beside it.
void fit_where_placed(A& q, int32_t me, bool walker) {
  const Vec3 at = q.v(me, q.L.f.origin), lo = q.v(me, q.L.f.mins), hi = q.v(me, q.L.f.maxs);
  const auto fits = [&](Vec3 p) {
    q.tracebox(p, lo, hi, p, 1, me);
    return q.gf(q.L.g.trace_startsolid) == 0 && q.gf(q.L.g.trace_allsolid) == 0;
  };
  if (fits(at)) return;
  constexpr float kD = 0.70710678f;  // the diagonals' share of a step
  constexpr float kWays[8][2] = {{1, 0},  {kD, kD},   {0, 1},  {-kD, kD},
                                 {-1, 0}, {-kD, -kD}, {0, -1}, {kD, -kD}};
  for (const float r : {8.0f, 16.0f, 24.0f, 32.0f, 40.0f, 48.0f})
    for (const auto& w : kWays) {
      const Vec3 p{at.x + w[0] * r, at.y + w[1] * r, at.z};
      if (!fits(p)) continue;
      q.setorigin(me, p);
      if (walker) q.droptofloor();
      return;
    }
  const Vec3 small_lo{-16, -16, -24}, small_hi{16, 16, 40};
  q.tracebox(at, small_lo, small_hi, at, 1, me);
  if (q.gf(q.L.g.trace_startsolid) == 0 && q.gf(q.L.g.trace_allsolid) == 0)
    q.setsize(me, small_lo, small_hi);
}

// The kind's spawn: its numbers, model, frames and sounds, over the campaign's minds.
void spawn(A& q, int run) {
  if (no_monsters_here(q)) return;
  const int32_t self = q.self();
  make_trail(q);
  q.set_self(self);
  const gc::roster::Kind& k = kind_of(run);
  for (int w = kSqSight; w < kSqWords; w++) q.precache_sound(word(q, run, w));
  for (int w = kSqLaser; w <= kSqHead; w++) q.precache_model(shared(q, w));
  q.precache_model(word(q, run, kSqModel));
  const int32_t me = q.self();
  q.set_f(me, f_sq_kind, static_cast<float>(run));
  q.set_i(me, q.L.f.noise, word(q, run, kSqSight));
  q.set_i(me, q.L.f.noise1, word(q, run, kSqDeath));
  q.set_i(me, f_head_model, shared(q, kSqHead));
  q.set_f(me, f_gib_health, k.gib == gc::roster::kNoGib ? -100000 : static_cast<float>(k.gib));
  q.set_f(me, f_walk_step, k.walk * 0.1f);
  q.set_f(me, f_run_step, k.run * 0.1f);
  q.set_f(me, q.L.f.skin, static_cast<float>(k.skin));
  q.set_i(me, f_th_check, q.fn(k.medic ? fn_sq_medic_check : fn_sq_check));
  if (k.screen) {
    q.set_f(me, q.L.f.armortype, 1.0f / 3.0f);
    q.set_f(me, q.L.f.armorvalue, 100);
  }
  if (k.melee[0].fire != Fire::none) q.set_i(me, f_th_melee, q.fn(fn_sq_melee));
  if (k.missile[0].fire != Fire::none) q.set_i(me, f_th_missile, q.fn(fn_sq_missile));
  q.set_i(me, f_th_pain, q.fn(fn_sq_pain));
  q.set_i(me, f_th_die, q.fn(fn_monster_die));
  if (const gc::SqMonsterPoses* p = poses_of(run)) {
    q.set_v(me, f_fr_stand, frames_of(p->stand));
    q.set_v(me, f_fr_walk, frames_of(p->walk.none() ? p->run : p->walk));
    q.set_v(me, f_fr_run, frames_of(p->run.none() ? p->walk : p->run));
    q.set_v(me, f_fr_pain, frames_of(p->pain[0]));
    q.set_v(me, f_fr_death, frames_of(p->death[0]));
    q.set_v(me, f_fr_death2, frames_of(p->death[1]));
  }
  q.set_f(me, f_death_solid, 2);
  const Vec3 lo{k.mins.x, k.mins.y, k.mins.z}, hi{k.maxs.x, k.maxs.y, k.maxs.z};
  const auto hp = static_cast<float>(k.health);
  if (k.flies)
    flymonster_start(q, word(q, run, kSqModel), hp, lo, hi);
  else if (k.swims)
    swimmonster_start(q, word(q, run, kSqModel), hp, lo, hi);
  else
    walkmonster_start(q, word(q, run, kSqModel), hp, lo, hi);
  fit_where_placed(q, me, !k.flies && !k.swims);
}

// A body a medic may raise: a monster's corpse lying still (its fall over), not torn apart.
bool raisable(A& q, int32_t e) {
  return (q.f(e, q.L.f.deadflag) == kDeadDead) & (q.f(e, q.L.f.movetype) == kMovetypeStep) &
         (q.i(e, f_th_run) != 0) & (q.f(e, q.L.f.frame) >= q.v(e, f_fr_now).y);
}

// The dead monster `c` up again: its health whole, solid, counted, and after the medic's enemy.
void raise(A& q, int32_t c) {
  const int32_t me = q.self();
  q.set_f(c, q.L.f.health, q.f(c, q.L.f.max_health));
  q.set_f(c, q.L.f.deadflag, 0);
  q.set_f(c, q.L.f.takedamage, kDamageAim);
  q.set_f(c, q.L.f.solid, kSolidSlidebox);
  q.set_i(c, f_th_hurt, q.fn(fn_monster_hurt));  // its corpse's blows done with
  {
    const gc::roster::Kind& k = kind_of(run_of(q, c));
    q.setsize(c, {k.mins.x, k.mins.y, k.mins.z}, {k.maxs.x, k.maxs.y, k.maxs.z});
  }
  q.set_f(c, q.L.f.flags, bor(q.f(c, q.L.f.flags), kFlMonster));
  q.set_f(c, q.L.f.frame, q.v(c, f_fr_stand).x);
  q.setorigin(c, q.v(c, q.L.f.origin));
  q.add_to(q.L.g.total_monsters, 1);
  q.set_i(c, q.L.f.enemy, q.i(me, q.L.f.enemy));
  q.set_f(c, f_sq_duck_frame, 0);  // up again out of no duck and no shot on the run
  q.set_f(c, f_sq_ducked, 0);
  q.set_f(c, f_sq_run_step, 0);
  q.set_i(c, q.L.f.think, q.fn(fn_monster_run));
  q.set_f(c, q.L.f.nextthink, q.time() + 0.1f);
}

}  // namespace detail::campaign_q2_kinds

}  // namespace shooters_edge::server::rules::campaign

#endif  // SE_BUILT_Q2
