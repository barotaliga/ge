// QUAKE III ARENA'S WEAPONS FIRED BY THE CLASSIC RULES (classic remix's `cr_items q3`): a slot
// whose row fires `q3_*` is Quake III Arena's weapon whole (games/shooters_edge/q3/defs/
// q3_arms.hpp), under the classic rules' armour, quad, ammunition and scoring.
//
// - **The clock**: each weapon's own time between shots (the machinegun 0.1 s, the shotgun 1 s,
//   the rail 1.5 s, the lightning gun 0.05 s: two beams in a frame that is long enough), kept
//   from shot to shot while the attack is held. The gauntlet's clock runs only when it lands.
// - **The shots**, each from the muzzle (the eye, 14 units along the view, cut to whole units):
//   the gauntlet's 32 units, the machinegun's bullet thrown round the aim, the shotgun's eleven
//   pellets in their seeded pattern, the lightning gun's 768 units, the rail through up to four
//   bodies, and the missiles (the grenade lofted, the rocket at 900, the plasma at 2000), each 50
//   ms on its way as it leaves.
// - **How they land** (genres/shooter/hit_rules.hpp's `kQ3Hits`): a line meets a player in
//   Quake III Arena's box (30 wide), passing one it would only meet in the rules' wider box; a
//   blast reaches the box's nearest point and falls to nothing at its rim; a blow pushes 5 a
//   point of 200 at most, a blast from 24 units under its middle. A missile's own touch and a
//   grenade's bounce are the rules' physics.
// - **Told**: each kill in Quake III Arena's words; the shots' and blasts' samples are its own,
//   the marks, the beam and the blasts the rules' own effects, the rail's line a named one.
//
// ge:summary The classic rules firing Quake III Arena's weapons whole: clock, shots, hit set
// ge:keywords remix cr_items q3-arms real-weapons weapon-clock gauntlet machinegun pellets
// ge:keywords lightning rail-through plasma rocket grenade hit-set q3-hits q3-obituary
// ge:keywords q3_weapon_frame q3_radius shot-box blast-push
// ge:skill progs shooter
// ge:test tests/shooters_edge_remix_q1_q3_arms_test.cpp
#include <cstdint>
#include <string_view>

#include "shooter/hit_rules.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q1/server/rules_pellets.hpp"
#include "shooters_edge/q1/server/rules_variant.hpp"
#if defined(SE_RULES_CAMPAIGN)
#include "shooters_edge/q1/server/rules_campaign_q2.hpp"
#endif
#if SE_BUILT_Q3
#include "shooters_edge/q3/defs/q3_arm_strings.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#endif

namespace shooters_edge::server::rules::SE_RULES_NS {

#if SE_BUILT_Q3

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;

#if defined(SE_RULES_CAMPAIGN)
constexpr int kQ3Base = kStringCount + kSqStringCount + kQ2Strings;
#else
constexpr int kQ3Base = kStringCount + kQ2Strings;
#endif

constexpr const sh::HitRules& kHits = sh::kQ3Hits;
constexpr float kIdle = 0.1f;     // a clock this far behind starts afresh
constexpr int kMostShots = 2;     // shots a frame at most (the lightning gun's two beams)
constexpr float kFaceAhead = 32;  // units past a burst missile its wall is looked for
constexpr float kBoxReach = 64;   // a walk by middles asks this much wider than a blast's radius
// `g_q2_blow`: this set's push along the line, from under a blast, along a missile's flight.
constexpr float kBlowShot = 2, kBlowBlast = 3, kBlowMissile = 4;

int32_t q3s(A& q, int index) { return q.str(kQ3Base + index); }
constexpr int idx(const char* name) { return gc::q3_arm_string(name); }

sh::Vec3f kit(Vec3 v) { return {v.x, v.y, v.z}; }
Vec3 own(sh::Vec3f v) { return {v.x, v.y, v.z}; }

// The Quake III Arena weapon a held weapon `w` is (its row's fire word), else 0.
int arm_of(A& q, float w) {
  const int32_t fire = weapon_word(q, w, 0);
  for (int a = gc::kQ3Gauntlet; a <= gc::kQ3Bfg; a++)
    if (q.is(fire, gc::kQ3ArmFireWords[a])) return a;
  return 0;
}

// Where a shot of weapon `a` ended, told by its own name, facing `off` what it struck.
void tell(A& q, gc::ShotEnd end, int a, Vec3 at, Vec3 off) {
  const char* name = gc::q3_shot_name(end, a);
  if (name == nullptr) return;
  q.pointparticles(q.particleeffectnum(q3s(q, idx(name))), at, off, 1);
}

bool spends(A& q, float w) { return !q.is(weapon_word(q, w, 1), "none"); }
bool loaded(A& q, float w) { return !spends(q, w) || ammo_for(q, w) >= 1; }

void kill_words(A& q, int32_t targ, int a, bool blast) {
  const gc::Q3ArmWords w = gc::q3_arm_words(a, blast);
  if (w.words != nullptr) q.set_i(targ, f_deathtype, q3s(q, idx(w.words)));
}

// A blow of `points` to `targ` by weapon `a`, pushed by Quake III Arena's set (`how`); `pellets` of
// a shot at once, each of those points.
void hit(A& q, int32_t targ, int32_t inflictor, int32_t attacker, float points, int a, bool blast,
         float how, int pellets = 1) {
  if (q.f(targ, q.L.f.takedamage) == 0) return;
  kill_words(q, targ, a, blast);
  q.set_g(g_q2_blow, how);
  q.set_g(g_q2_kick, -1);  // the blow's own points
  const auto n = static_cast<float>(pellets);
  q.set_g(g_blow_pellets, n);
  damage(q, targ, inflictor, attacker, points * n);
  q.set_g(g_blow_pellets, 0);
  q.set_g(g_q2_blow, 0);
  q.set_g(g_q2_kick, 0);
}

sh::HitBody body_of(A& q, int32_t e) {
  const Vec3 place = q.v(e, q.L.f.origin);
  return sh::hit_body(kit(place), kit(place + q.v(e, q.L.f.mins)), kit(place + q.v(e, q.L.f.maxs)));
}

// Whether a blast at `at` sees `body`: one of the set's lines clear of walls.
bool blast_sees(A& q, int32_t inflictor, Vec3 at, const sh::HitBody& body) {
  for (const sh::Vec3f& to : sh::blast_sight(kHits, body)) {
    q.traceline(at, own(to), 1, inflictor);
    if (q.gf(q.L.g.trace_fraction) >= 1) return true;
  }
  return false;
}

// A blast at `inflictor` of `points` over `radius`: whoever's box the radius reaches takes the
// set's points, half on the attacker; `spare` is left out.
void q3_radius(A& q, int32_t inflictor, int32_t attacker, float points, float radius, int32_t spare,
               int a) {
  const Vec3 at = q.v(inflictor, q.L.f.origin);
  int32_t e = q.findradius(at, radius + kBoxReach);
  while (e != 0) {
    const int32_t next = q.i(e, q.L.f.chain);
    if ((e != spare) & (q.f(e, q.L.f.takedamage) != 0)) {
      const sh::HitBody body = body_of(q, e);
      float d = sh::blast_points(kHits, kit(at), points, radius, body);
      if (e == attacker) d = d * 0.5f;
      if ((d > 0) && blast_sees(q, inflictor, at, body))
        hit(q, e, inflictor, attacker, d, a, true, kBlowBlast);
    }
    e = next;
  }
}

// What a line from `from` to `to` meets first by the set: the world and everything else as the
// rules' line meets it, a living player only where the line meets Quake III Arena's box.
struct Met {
  int32_t ent = 0;
  Vec3 at;
  Vec3 normal;
  bool any = false;
};
Met line(A& q, Vec3 from, Vec3 to, int32_t ignore) {
  Vec3 start = from;
  for (int pass = 0; pass < gc::kQ3RailMaxHits + 1; pass++) {
    q.traceline(start, to, 0, ignore);
    if (q.gf(q.L.g.trace_fraction) >= 1) return {};
    const int32_t ent = q.gi(q.L.g.trace_ent);
    const Vec3 at = q.gv(q.L.g.trace_endpos);
    const Vec3 normal = q.gv(q.L.g.trace_plane_normal);
    const bool player =
        (band(q.f(ent, q.L.f.flags), kFlClient) != 0) & (q.f(ent, q.L.f.health) > 0);
    if (!player) return {ent, at, normal, true};
    const sh::HitBox box =
        sh::shot_box(kHits, kit(q.v(ent, q.L.f.origin)), false, q.v(ent, q.L.f.maxs).z);
    const sh::ShotMeet meet = sh::shot_meets(kHits, kit(from), kit(to), box);
    if (meet.hit()) return {ent, from + (to - from) * meet.fraction, own(meet.normal), true};
    ignore = ent;  // past him: only the rules' wider box was in the way
    start = at;
  }
  return {};
}

// What a shot's line met: a blow to a body (given to `met` when the shot's pellets are told
// together), else its mark on the wall.
void mark(A& q, const Met& m, int32_t me, float points, int a, PelletsMet* met = nullptr) {
  if (!m.any) return;
  if (q.f(m.ent, q.L.f.takedamage) != 0) {
    tell(q, gc::ShotEnd::flesh, a, m.at, m.normal);
    if (met != nullptr)
      met->add(m.ent);
    else
      hit(q, m.ent, me, me, points, a, false, kBlowShot);
    return;
  }
  if (q.pointcontents(m.at - m.normal * 2) == kContentSky) return;
#if defined(SE_RULES_CAMPAIGN)
  sq_note_impact(q, me, m.at);  // Quake II's monsters may hear where it landed
#endif
  tell(q, gc::ShotEnd::wall, a, m.at, m.normal);
}

// The rail: through up to four bodies to the first wall, each hit once, its line drawn.
void fire_rail(A& q, Vec3 muzzle, int a) {
  const int32_t me = q.self();
  const Vec3 end = muzzle + q.v_forward() * gc::kQ3RailReach;
  Vec3 from = muzzle, last = end;
  int32_t ignore = me;
  for (int through = 0; through < gc::kQ3RailMaxHits; through++) {
    const Met m = line(q, from, end, ignore);
    if (!m.any) break;
    last = m.at;
    if (q.f(m.ent, q.L.f.takedamage) == 0 || m.ent == q.world()) break;
    tell(q, gc::ShotEnd::flesh, a, m.at, m.normal);
    hit(q, m.ent, me, me, static_cast<float>(gc::q3_arm(a).damage), a, false, kBlowShot);
    ignore = m.ent;
    from = m.at;
  }
  // Its trail from nearer the drawn gun.
  const Vec3 start =
      muzzle + q.v_right() * gc::kQ3RailTrailBeside + q.v_up() * gc::kQ3RailTrailBelow;
  q.trailparticles(me, q.particleeffectnum(q3s(q, idx(gc::kQ3RailLine))), start, last);
}

// A missile of row `w` launched from the muzzle: on its trajectory's rate, 50 ms on its way.
void fire_missile(A& q, float w, Vec3 muzzle, int a) {
  const int32_t me = q.self();
  const gc::Q3Missile row = gc::q3_missile(a);
  const gc::Q3Trajectory tr = gc::q3_launch(a, kit(muzzle), kit(q.v_forward()), 0);
  const Vec3 rate{tr.delta[0], tr.delta[1], tr.delta[2]};
  const int32_t m = q.spawn();
  q.set_i(m, q.L.f.owner, me);
  q.set_f(m, q.L.f.movetype, row.falls ? kMovetypeBounce : kMovetypeFlymissile);
  q.set_f(m, q.L.f.solid, kSolidBbox);
  q.set_v(m, q.L.f.velocity, rate);
  q.set_v(m, q.L.f.angles, q.vectoangles(rate));
  if (row.falls) q.set_v(m, q.L.f.avelocity, {300, 300, 300});
  q.set_f(m, q.L.f.nextthink, q.time() + static_cast<float>(row.life_ms) / 1000.0f);
  q.set_i(m, q.L.f.think, q.fn(fn_q3_missile_blast));
  q.set_i(m, q.L.f.touch, q.fn(row.falls ? fn_q3_grenade_touch : fn_q3_missile_touch));
  const int32_t model = weapon_missile(q, w);
  if (!q.is(model, "-")) q.setmodel(m, model);
  q.setsize(m, {0, 0, 0}, {0, 0, 0});
  Vec3 start = muzzle + rate * (static_cast<float>(gc::kQ3MissilePrestepMs) / 1000.0f);
  q.traceline(muzzle, start, 0, me);
  if (q.gf(q.L.g.trace_fraction) < 1) start = q.gv(q.L.g.trace_endpos) - q.v_forward();
  q.setorigin(m, start);
  q.set_i(m, q.L.f.classname,
          q.s(row.falls                    ? s_grenade
              : a == gc::kQ3RocketLauncher ? s_rocket
                                           : s_spike));
  if (!row.falls && a != gc::kQ3RocketLauncher) q.set_f(m, q.L.f.effects, kEfDimlight);
  q.set_f(m, q.L.f.weapon, w);
  q.set_f(m, f_q3_arm, static_cast<float>(a));
  missile_now(q, m);
  if (a == gc::kQ3RocketLauncher) midair_fired(q, m);
#if defined(SE_RULES_CAMPAIGN)
  if (!row.falls) sq_offer_dodge(q, m);
#endif
}

// One shot of weapon `a` (row `w`); false when it made none (the gauntlet's with nothing in reach).
bool fire(A& q, float w, int a) {
  const int32_t me = q.self();
  const gc::Q3Arm& row = gc::q3_arm(a);
  const sh::ViewAxes aim{kit(q.v_forward()), kit(q.v_right()), kit(q.v_up())};
  const Vec3 muzzle = own(gc::q3_muzzle(
      kit(q.v(me, q.L.f.origin)), static_cast<int32_t>(q.v(me, q.L.f.view_ofs).z), aim.forward));
  const auto points = static_cast<float>(row.damage);
  switch (row.shot) {
    case gc::Q3Shot::melee: {
      const Met m = line(q, muzzle, muzzle + q.v_forward() * row.reach, me);
      if (!m.any || q.f(m.ent, q.L.f.takedamage) == 0) return false;
      mark(q, m, me, points, a);
      return true;
    }
    case gc::Q3Shot::bullet: {
      gc::Q3Rand rand{static_cast<int32_t>(q.random() * 16777216.0f)};
      // The turn about the aim by the rules' own angle call (a package links no sine).
      q.makevectors({0, rand.unit() * 360.0f, 0});
      const Vec3 turn = q.v_forward();
      q.makevectors(q.v(me, q.L.f.v_angle));
      const Vec3 end =
          own(gc::q3_bullet_thrown(kit(muzzle), aim, row.spread, turn.y, turn.x, rand));
      mark(q, line(q, muzzle, end, me), me, points, a);
      return true;
    }
    case gc::Q3Shot::pellets: {
      const int32_t seed = static_cast<int32_t>(q.random() * 256.0f) & 255;
      PelletsMet met;
      for (const sh::Vec3f& end :
           gc::q3_pellet_ends(kit(muzzle), gc::q3_shot_event_aim(aim.forward), seed))
        mark(q, line(q, muzzle, own(end), me), me, points, a, &met);
      for (int i = 0; i < met.count; i++)
        hit(q, met.bodies[i].ent, me, me, points, a, false, kBlowShot, met.bodies[i].pellets);
      return true;
    }
    case gc::Q3Shot::beam: {
      const Vec3 end = muzzle + q.v_forward() * row.reach;
      const Met m = line(q, muzzle, end, me);
      effect_beam(q, muzzle, m.any ? m.at : end);
      if (m.any && q.f(m.ent, q.L.f.takedamage) != 0) {
        tell(q, gc::ShotEnd::flesh, a, m.at, m.normal);
        hit(q, m.ent, me, me, points, a, false, kBlowShot);
      }
      return true;
    }
    case gc::Q3Shot::rail:
      fire_rail(q, muzzle, a);
      return true;
    case gc::Q3Shot::missile:
      fire_missile(q, w, muzzle, a);
      return true;
    default:
      return false;
  }
}

// A missile's blast where it is: everything near but `spare` (whom it struck; -1: its clock ran
// out), its effect and sample, then gone.
void burst(A& q, int32_t spare) {
  const int32_t me = q.self();
  const int a = static_cast<int>(q.f(me, f_q3_arm));
  const gc::Q3Missile row = gc::q3_missile(a);
  q3_radius(q, me, q.i(me, q.L.f.owner), static_cast<float>(row.blast),
            static_cast<float>(row.radius), spare, a);
#if defined(SE_RULES_CAMPAIGN)
  sq_note_impact(q, me, q.v(me, q.L.f.origin));  // Quake II's monsters may hear where it blew
#endif
  const Vec3 at = q.v(me, q.L.f.origin);
  // It faces off the wall just ahead of it; gone off by its clock, up; on a body, nowhere.
  Vec3 off{0, 0, 1};
  if (spare >= 0) {
    q.traceline(at, at + q.normalize(q.v(me, q.L.f.velocity)) * kFaceAhead, 1, me);
    off = q.gf(q.L.g.trace_fraction) < 1 ? q.gv(q.L.g.trace_plane_normal) : Vec3{};
  }
  tell(q, a == gc::kQ3PlasmaGun ? gc::ShotEnd::spark : gc::ShotEnd::burst, a, at, off);
  q.sound(me, kChanAuto,
          q3s(q, idx(a == gc::kQ3PlasmaGun ? gc::kQ3PlasmaHitSound : gc::kQ3BlastSound)), 1,
          kAttnNorm);
  q.remove(me);
}

}  // namespace

bool q3_weapon_frame(A& q) {
  if (!on(q.g(g_q3_arms))) return false;
  const int32_t me = q.self();
  const float w = q.f(me, q.L.f.weapon);
  const int a = arm_of(q, w);
  if (a == 0) return false;
  if ((q.f(me, q.L.f.deadflag) != kDeadNo) | (q.f(me, q.L.f.button0) == 0)) return true;
  float ready = q.f(me, f_q3_ready);
  if (ready > q.time() + 2) ready = 0;  // a new map's clock
  if (q.time() < ready) return true;
  if (ready < q.time() - kIdle) ready = q.time();
  if (!loaded(q, w)) {
    if (q.time() >= q.f(me, f_q2_click) + 1) {
      q.sound(me, kChanAuto, q3s(q, idx(gc::kQ3NoAmmoSound)), 1, kAttnNorm);
      q.set_f(me, f_q2_click, q.time());
    }
    weapon_select_best(q);
    return true;
  }
  q.makevectors(q.v(me, q.L.f.v_angle));
  const float refire = static_cast<float>(gc::q3_refire_ms(a)) / 1000.0f;
  int shots = 0;
  while (ready <= q.time() && shots < kMostShots && loaded(q, w)) {
    if (!fire(q, w, a)) {
      ready = q.time();
      break;
    }
    if (spends(q, w)) ammo_spend(q, w, 1);
    ready = ready + refire;
    shots++;
  }
  q.set_f(me, f_q3_ready, ready);
  if (shots == 0) return true;
  q.set_f(me, f_attack_finished, ready);
  q.set_f(me, f_show_hostile, q.time() + 1);  // the noise wakes monsters that hear it
  q.set_f(me, q.L.f.effects, bor(q.f(me, q.L.f.effects), kEfMuzzleflash));
  if (quake_rules(q)) quake_quad_heard(q);
  const int32_t snd = weapon_word(q, w, 11);
  if (!q.is(snd, "-")) q.sound(me, kChanWeapon, snd, 1, kAttnNorm);
  if (!loaded(q, w)) weapon_select_best(q);
  return true;
}

void q3_weapon_precache(A& q) {
  bool worn = false;
  for (int slot = 1; slot <= 8; slot++)
    worn = worn || arm_of(q, weapon_of_rank(static_cast<float>(slot))) != 0;
  q.set_g(g_q3_arms, worn ? 1.0f : 0.0f);  // read once: the frames and deaths ask it
  if (!worn) return;
  for (int i = 0; i < gc::kQ3ArmStringCount; i++) {
    const std::string_view s = gc::kQ3ArmStrings[static_cast<size_t>(i)];
    if (s.ends_with(".wav")) q.precache_sound(q3s(q, i));
  }
}

bool q3_obituary(A& q, int32_t targ, int32_t attacker) {
  if (!on(q.g(g_q3_arms))) return false;
  const int32_t how = q.i(targ, f_deathtype);
  for (int a = gc::kQ3Gauntlet; a <= gc::kQ3Bfg; a++)
    for (const bool blast : {false, true}) {
      const gc::Q3ArmWords w = gc::q3_arm_words(a, blast);
      if (w.words == nullptr || !q.is(how, w.words)) continue;
      say_all(q, kPrintMedium,
              {q.i(targ, q.L.f.netname), q.s(s_space), how, q.s(s_space),
               q.i(attacker, q.L.f.netname), q3s(q, idx(w.tail)), q.s(s_nl)});
      return true;
    }
  return false;
}

// void() q3_missile_touch: a rocket's or a plasma ball's hit, then its blast sparing the one hit.
void q3_missile_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  const int a = static_cast<int>(q.f(me, f_q3_arm));
  const int32_t other = q.other();
  if (q.f(other, q.L.f.takedamage) != 0)
    hit(q, other, me, q.i(me, q.L.f.owner), static_cast<float>(gc::q3_missile(a).damage), a, false,
        kBlowMissile);
  q.set_v(me, q.L.f.origin, q.v(me, q.L.f.origin) - q.normalize(q.v(me, q.L.f.velocity)) * 8);
  burst(q, other);
}

// void() q3_grenade_touch: a bounce off what cannot be hurt, a burst on what can.
void q3_grenade_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  const int32_t other = q.other();
  if (q.f(other, q.L.f.takedamage) == 0) {
    q.sound(me, kChanVoice, q3s(q, idx(gc::kQ3GrenadeBounce)), 1, kAttnNorm);
    if (same_vec(q.v(me, q.L.f.velocity), {0, 0, 0})) q.set_v(me, q.L.f.avelocity, {0, 0, 0});
    return;
  }
  const int a = static_cast<int>(q.f(me, f_q3_arm));
  hit(q, other, me, q.i(me, q.L.f.owner), static_cast<float>(gc::q3_missile(a).damage), a, false,
      kBlowMissile);
  burst(q, other);
}

// void() q3_missile_blast: a missile's time is up (a grenade's 2.5 s): its blast where it is.
void q3_missile_blast(A& q) { burst(q, -1); }

#else  // SE_BUILT_Q3

// Quake III Arena is not in this build (SE_GAMES): no slot holds one of its weapons, so its hand
// and missiles are never asked for; their calls do nothing.
bool q3_weapon_frame(A& /*q*/) { return false; }
void q3_weapon_precache(A& /*q*/) {}
bool q3_obituary(A& /*q*/, int32_t /*targ*/, int32_t /*attacker*/) { return false; }
void q3_missile_touch(A& /*q*/) {}
void q3_grenade_touch(A& /*q*/) {}
void q3_missile_blast(A& /*q*/) {}

#endif  // SE_BUILT_Q3

}  // namespace shooters_edge::server::rules::SE_RULES_NS
