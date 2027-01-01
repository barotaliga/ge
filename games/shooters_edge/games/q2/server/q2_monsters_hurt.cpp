// Quake II's monsters hurt and used (q2_monsters.hpp states the rules): dodging a shot,
// reacting to an attacker, pain, damage and death's start, lasers, targets, a use and a spare
// brought out.
//
// ge:summary Quake II's monsters hurt: dodges, reactions, pain, monster damage, use, spares
// ge:keywords q2 monsters monster-damage pain react monster-use dodge
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server {

using namespace monster_ai;

void monster_dodge(Q2Server& s, int e, int shooter, float dist, float speed, sh::Vec3f hit) {
  const int i = monster_index(s, e);
  if (i < 0 || !hunted(s, shooter)) return;
  Q2Monster& m = s.monsters[size_t(i)];
  const Q2Entity& ent = s.entities[size_t(e)];
  if (lent_kind(m.kind)) return;    // its own mind keeps it out of the way
  const bool gz = gz_dodges(s, m);  // Ground Zero's dodge (q2_gz_ai.cpp), or the base game's duck
  if (m.dead || m.waiting || ent.gone || ent.health <= 0 || (!gz && duck_of(m) == nullptr)) return;
  // Only from in front: the shooter within the cone its facing makes (0.3 the cosine).
  sh::Vec3f to = unpack(s.players[shooter].move.origin) - ent.origin;
  if (sh::normalize(to) <= 0 || sh::dot(to, forward_of(ent.angles.y)) <= 0.3f) return;
  const double eta = gc::q2_mind::dodge_eta(dist, ent.maxs.x, speed);
  bool shoot = false;
  if (gz) {
    if (gz_dodge(s, m, shooter, hit, eta) != GzDodgeAct::duck || duck_of(m) == nullptr) return;
  } else {
    if (!gc::q2_mind::dodges(draw(s))) return;       // one shot in four
    if (m.enemy == -1) found(s, m, shooter, false);  // silently: no sight sound
    const gc::q2_mind::DuckPlan p = gc::q2_mind::duck_plan(soldier(m), named(m, "monster_brain"),
                                                           skill(s), s.level_time, eta, draw(s));
    if (p.hold >= 0) m.duck_hold = p.hold;
    shoot = p.shoots;
  }
  if (m.duck_frame >= 0 && m.duck_shoot == shoot) return;  // already in it: goes on
  m.duck_frame = 0;
  m.duck_fresh = true;
  m.duck_shoot = shoot;
  m.burst_until = -1;  // an attack or a flinch cut short
  m.pain_hold = 0;
}

// Monster `m` hurt by `attacker` (a slot, or a monster as -2 - its entity) turns on it, as the
// game's monsters do: a player at once (the one it fought kept, if a player, to go back to); a
// monster that moves as it does (walks, flies or swims alike) and is another kind, unless one of
// the heavy kinds whose splash hits its own side; one that was aiming at it; else it joins that
// monster's fight against its foe.
void react(Q2Server& s, Q2Monster& m, int attacker) {
  if (gz_tesla_holds(s, m)) return;  // Ground Zero: a monster fighting a tesla minds only it
  if (gz_anger_holds(s, m)) return;  // set on an anger's target, others' blows ignored
  if (hunted(s, attacker) && !kind(m).good) {
    if (m.patient >= 0 && m.enemy != -1) return;  // a medic at a corpse keeps to it
    if (attacker == m.enemy) return;
    if (m.enemy >= 0 && m.patient < 0) m.old_enemy = m.enemy;
    found(s, m, attacker, false);
    return;
  }
  const Q2Monster* a = foe_monster(s, attacker);
  if (a == nullptr || a == &m || a->dead || attacker == m.enemy) return;
  if (kind(m).good && !named(m, "misc_actor")) return;  // an actor fights back
  const Kind& ak = kind(*a);
  const Kind& k = kind(m);
  if (const gc::LentMonster *mine = lent_row(m.kind), *his = lent_row(a->kind);
      mine != nullptr && his != nullptr && mine->side == his->side)
    return;  // of one side
  // Shots between a boss (or a monster a spawner brought) and another start no fight.
  if (ak.ignore_shots || k.ignore_shots || a->commander >= 0 || m.commander >= 0) return;
  if (gz_ignores_shots(s, *a) || gz_ignores_shots(s, m)) return;  // Ground Zero's flag
#if SE_BUILT_Q1
  if (q1_mind::runs(
          k.model)) {  // one of Quake's: on any of another kind (a rifleman on its own too)
    if (!q1_mind::turns_on(std::string_view(ak.classname) != k.classname, named(m, "monster_army")))
      return;
    if (m.enemy >= 0) m.old_enemy = m.enemy;
    found(s, m, attacker, false);
    return;
  }
#endif
  gc::q2_mind::Attacker by;
  by.alike = ak.flies == k.flies && ak.swims == k.swims;
  by.same_kind = std::string_view(ak.classname) == k.classname;
  by.heavy = !gz_ai(s) && gc::q2_mind::heavy(ak.classname);
  by.aiming_at_me = a->enemy == foe_of_entity(m.entity);
  by.has_live_foe = a->enemy != -1 && foe_alive(s, a->enemy);
  const gc::q2_mind::Turn t = gc::q2_mind::infight(by);
  const int foe = t == gc::q2_mind::Turn::attacker        ? attacker
                  : t == gc::q2_mind::Turn::attackers_foe ? a->enemy
                                                          : -1;
  if (foe == -1 || foe == m.enemy) return;
  if (m.enemy >= 0) m.old_enemy = m.enemy;
  found(s, m, foe, false);
}

#if SE_BUILT_Q1
// A Quake kind's pain: none while its last one's wait lasts; at the hardest skill each puts the
// next 5 s off; a strong shambler may shrug the blow; else its wait, its cry and its flinch.
// `m.pain_at` keeps the time its wait ends less Quake II's `kPainEvery`, which the rest reads.
void quake_pain(Q2Server& s, Q2Monster& m, int e, float health, float damage, bool waiting) {
  if (waiting) return;
  const gc::roster::Kind& k = kind(m);
  const double now = s.level_time;
  double until = now;
  if (skill(s) >= 3) until = now + double(q1_mind::kPainEveryHard);
  m.pain_at = until - kPainEvery;
  if (q1_mind::shrugs(k.classname, health, draw(s))) return;
  const q1_mind::Pain p = q1_mind::pain_of(k.classname);
  until = std::max(until, now + double(p.wait));
  m.pain_at = until - kPainEvery;
  if (k.pain != nullptr) sound(s, e, k.pain);
  if (p.frames > 0 && q1_mind::flinches(k.classname, damage, draw(s))) {  // it cuts what it did
    m.pose.cue_pain = true;
    m.pain_hold = now + 0.1 * double(p.frames);
    m.run_shoot = -1;
    m.busy_until = m.burst_until = std::min(m.burst_until, now);
  }
}
#endif  // SE_BUILT_Q1

int monster_harm(Q2Server& s, int from, int damage) {
  const int i = from >= 0 ? monster_index(s, from) : -1;
  if (i < 0 || s.monsters[size_t(i)].match_harm == 1) return damage;
  Q2Monster& m = s.monsters[size_t(i)];
  const float all = static_cast<float>(damage) * m.match_harm + m.match_left;
  const int whole = static_cast<int>(all);
  m.match_left = all - static_cast<float>(whole);
  return whole;
}

bool monster_damage(Q2Server& s, int e, int attacker, int damage, sh::Vec3f dir, bool splash,
                    const sh::Vec3f* point) {
  const int i = monster_index(s, e);
  if (i < 0) return false;
  Q2Monster& m = s.monsters[size_t(i)];
  Q2Entity& ent = s.entities[size_t(e)];
  const Kind& k = kind(m);
  if (k.prop) {  // a figure: never hurt, but for the commander's body with its god mode off
    if (!named(m, "monster_commander_body") || ent.gone || damage <= 0 ||
        s.cvars.find("g_commanderbody_nogod")->integer() == 0)
      return true;
    sound(s, e, "tank/pain.wav");
    ent.gone = true;
    gib_monster(s, m, damage);  // the tank's pieces, the head a gear
    return true;
  }
  if (ent.gone || m.waiting || damage <= 0) return false;
  damage = monster_harm(s, -2 - attacker, damage);
  if (damage <= 0) return true;                  // short of a whole point yet
  if (m.down_step > 0 && !ent.box) return true;  // lying, to get up again: no blow finds it
  if (gz_untouchable(s, m)) return true;         // a wall turret still in its wall
  if (m.dead && k.end != End::corpse && k.end != End::crash) return true;  // a dying boss
  // A player's blow on a monster that has not yet noticed anyone: twice its points (not a blast's).
  if (!splash && !m.dead && m.enemy == -1 && hunted(s, attacker)) damage *= 2;
  // A power screen takes a third of a blow from in front (but not while its chest is open).
  const bool opened =
      (m.attack == 1 || attack_of(m).fire == Fire::tongue) && s.level_time + 0.001 < m.busy_until;
  if (m.screen > 0 && !opened && sh::normalize(dir) > 0 &&
      sh::dot(dir * -1.0f, forward_of(ent.angles.y)) > kInFront) {
    const int saved = std::min(damage / 3, m.screen);
    m.screen -= saved;
    damage -= saved;
    if (saved > 0)
      m.screen_flash = fight_power_hit(s, ent.origin + dir * -16.0f, dir * -1.0f, false);
    if (damage <= 0) return true;
  }
  if (m.shield > 0) {
    damage = shield_take(s, m, damage, dir);
    if (damage <= 0) return true;
  }
  if (lent_kind(m.kind) && !m.dead) {
    lent_hurt(s, m, attacker, damage, dir, splash);
    return true;
  }
#if SE_BUILT_Q1
  if (!m.dead) damage = quake_worn(s, m, damage);
#endif
  fight_dealt(s, attacker, e, damage);
  ent.health -= damage;
  // The knockback: 500 × damage / mass along the blow (a flier's too; not a swimmer's).
  if (sh::normalize(dir) > 0 && !k.swims) {
    m.velocity = m.velocity + dir * (500.0f * float(damage) / float(std::max(50, k.mass)));
    m.on_ground = false;
  }
  if (m.dead) {  // a corpse thrown apart
    if (tears(m, ent.health)) {
      ent.gone = true;
      gib_monster(s, m, damage);
    }
    return true;
  }
  if (ent.health <= 0) {
    // A shot that lands within 4 of a soldier's eye: its head-shot death.
    m.head_shot = point != nullptr && soldier(m) && std::abs(point->z - (ent.origin.z + 25)) <= 4;
    die(s, m, attacker, damage);
    return true;
  }
  react(s, m, attacker);
  if (m.chant) {  // a chant's first blow only wakes it
    m.chant = false;
    return true;
  }
  if (m.leaping || m.ducked) return true;  // ducked (in the air from a leap too): no pain
  if (gz_pain(s, m, damage)) return true;  // Ground Zero's kinds' own (a turret's none)
  if (gz_base_pain(s, m)) return true;     // and its base kinds' (none in the air)
  const bool waiting = s.level_time + 0.001 < m.pain_at + kPainEvery;
#if SE_BUILT_Q1
  if (q1_mind::runs(k.model)) {  // Quake's kinds: Quake's pains (q1_monster_mind.hpp)
    if (quake_knocked(s, m, damage)) return true;
    quake_pain(s, m, e, static_cast<float>(ent.health), float(damage), waiting);
    return true;
  }
#endif
  if (named(m, "misc_actor") && actor_pain(s, m, attacker, waiting)) return true;
  if (monster_pain_known(pain_class(k))) {  // its pains as data (q2_monster_pain.cpp)
    const gc::PainChoice c =
        monster_pain(gz_base_pain_class(s, m, pain_class(k)), damage,
                     k.pain_at_3 ? std::min(skill(s), 2) : skill(s), m.velocity.z, m.pose.frame,
                     m.pose.span.first, m.pose.act == gc::SqMonsterPose::Act::pain, waiting, s.rng);
    if (c.spent) m.pain_at = s.level_time;
    if (c.sound != nullptr) sound(s, e, c.sound, c.everywhere ? 0.0f : 1.0f);
    if (!c.run.none()) {  // the flinch cuts what it was doing
      m.pose.cue_pain = true;
      m.pose.pain_run = c.run;
      m.pain_hold = s.level_time + 0.1 * (c.run.last - c.run.first + 1);
      m.run_shoot = -1;
      m.busy_until = m.burst_until = std::min(m.burst_until, s.level_time);
    }
  } else if (!waiting) {
    m.pain_at = s.level_time;
    // The flinch: held until its pain frames have played (pose_monster sets the end from the
    // run it picks). At skill 3 none, but the hornet's.
    const bool flinch =
        skill(s) < 3 || k.pain_at_3 || k.classname == std::string_view("monster_boss2");
    if (flinch) {
      m.pain_hold = s.level_time + 0.3;  // a kind with no pain frames
      m.pose.cue_pain = true;
      m.run_shoot = -1;
      if (named(m, "misc_insane"))  // a man's cry by his health, close by
        sound(s, e, insane_pain(s, ent.health), 2);
      else
        sound(s, e, k.pain);
    }
  }
  // At skill 3 every blow puts the next pain 5 s off.
  if (skill(s) == 3) m.pain_at = s.level_time + 2;
  return true;
}

bool monster_laser_proof(const Q2Server& s, int e) {
  const int i = monster_index(s, e);
  return i >= 0 &&
         (named(s.monsters[size_t(i)], "monster_boss2") || kind(s.monsters[size_t(i)]).laser_proof);
}

bool monster_targetable(const Q2Server& s, int slot) { return targetable(s, slot); }

bool monster_use(Q2Server& s, int e, int activator) {
  const int i = monster_index(s, e);
  if (i < 0) return false;
  Q2Monster& m = s.monsters[size_t(i)];
  Q2Entity& ent = s.entities[size_t(e)];
  if (kind(m).prop) {
    if (kind(m).keep) {  // the commander's body slumps
      if (m.used_at < 0) {
        m.used_at = s.level_time;
        sound(s, e, "tank/pain.wav");
      }
    } else {  // the Makron's figure goes, in a flash
      fight_effect(s, "te_boss_teleport", ent.origin);
      ent.gone = true;
      ent.box = false;
    }
    return true;
  }
  if (m.spare) return true;
  if (gz_use(s, m)) return true;  // a wall turret comes out
  if (!m.waiting && named(m, "misc_actor")) return actor_use(s, m);
  if (!m.waiting) {  // awake: a use with no enemy angers it at a player who used it
    if (!m.dead && m.enemy == -1 && targetable(s, activator)) found(s, m, activator, false);
    return true;
  }
  m.waiting = false;
  m.air_until = s.level_time + 12;
  ent.hidden = false;
  ent.box = true;
  if (!afloat(kind(m)) && m.gravity != 0)  // a unit up, to fall from where it was left
    ent.origin.z += m.gravity < 0 ? -1.0f : 1.0f;
  for (int p = 0; p < sh::kMaxClients; p++) {  // whoever stands there dies
    if (!hunted(s, p)) continue;
    const sh::Vec3f at = unpack(s.players[p].move.origin);
    const Q2Player& pl = s.players[p];
    if (at.x + pl.mins.x < ent.origin.x + ent.maxs.x &&
        at.x + pl.maxs.x > ent.origin.x + ent.mins.x &&
        at.y + pl.mins.y < ent.origin.y + ent.maxs.y &&
        at.y + pl.maxs.y > ent.origin.y + ent.mins.y &&
        at.z + pl.mins.z < ent.origin.z + ent.maxs.z &&
        at.z + pl.maxs.z > ent.origin.z + ent.mins.z)
      fight_hurt(s, p, -1, {}, 100000, 0, kSqByTelefrag, 3);
  }
  // An ambusher appears without its trigger's player for an enemy: it waits to see or be hurt.
  if (!m.ambush && targetable(s, activator)) found(s, m, activator, false);
  return true;
}

bool monster_class(std::string_view classname, gc::Q2Pack pack) {
  return lent_kind_named(classname) >= 0 || gc::roster::kind_named(classname, pack) >= 0;
}

bool monster_bring_spare(Q2Server& s, int block, sh::Vec3f at, sh::Vec3f angles, sh::Vec3f velocity,
                         int activator) {
  for (Q2Monster& m : s.monsters) {
    if (!m.spare || !m.waiting) continue;
    Q2Entity& e = body(s, m);
    if (e.block != block) continue;
    m.spare = false;
    m.waiting = false;
    e.hidden = false;
    e.box = true;
    e.origin = at;
    e.angles = angles;
    m.ideal_yaw = angles.y;
    m.velocity = velocity;
    m.on_ground = velocity.z <= 0 && on_floor(s, m);
    s.monsters_total++;
    for (int p = 0; p < sh::kMaxClients; p++) {  // whoever stands there dies
      if (!hunted(s, p)) continue;
      const sh::Vec3f pa = unpack(s.players[p].move.origin);
      const Q2Player& pl = s.players[p];
      if (pa.x + pl.mins.x < at.x + e.maxs.x && pa.x + pl.maxs.x > at.x + e.mins.x &&
          pa.y + pl.mins.y < at.y + e.maxs.y && pa.y + pl.maxs.y > at.y + e.mins.y &&
          pa.z + pl.mins.z < at.z + e.maxs.z && pa.z + pl.maxs.z > at.z + e.mins.z)
        fight_hurt(s, p, -1, {}, 100000, 0, kSqByTelefrag, 3);
    }
    for (const Q2Monster& o : s.monsters) {  // and any monster there
      if (&o == &m || o.spare || o.dead) continue;
      const Q2Entity& b = s.entities[size_t(o.entity)];
      if (b.gone || b.hidden) continue;
      if (b.origin.x + b.mins.x < at.x + e.maxs.x && b.origin.x + b.maxs.x > at.x + e.mins.x &&
          b.origin.y + b.mins.y < at.y + e.maxs.y && b.origin.y + b.maxs.y > at.y + e.mins.y &&
          b.origin.z + b.mins.z < at.z + e.maxs.z && b.origin.z + b.maxs.z > at.z + e.mins.z)
        monster_damage(s, o.entity, -1, 100000, {});
    }
    (void)activator;  // it wakes as any monster does: by what it sees and hears
    return true;
  }
  return false;
}

}  // namespace shooters_edge::server
