// Quake II's monsters (q2_monsters.hpp states the rules; the numbers are the clean-room
// note's, porting/shooters-edge/q2-monsters.md; speeds, timings and the step move are ours): a
// monster's think, its death and corpse, spawning them and the frame. Senses, attacks and
// hurts are in q2_monsters_senses.cpp, q2_monsters_attack.cpp and q2_monsters_hurt.cpp.
//
// ge:summary Quake II's monsters at work: the think, death and corpse, spawn and the frame
// ge:keywords q2 monsters corpse monster-think monster-spawn monster-frame
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/games/q2/server/q2_monsters.hpp"

#include <cstdlib>

#include "shooters_edge/classic/lent_place.hpp"
#include "shooters_edge/classic/monster_might.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server {

using namespace monster_ai;

namespace monster_ai {

// The run to its combat point `m.combat`: there, its pathtarget fired; on to the next, or held.
void to_combat_point(Q2Server& s, Q2Monster& m) {
  const Q2Entity& e = body(s, m);
  const sh::Vec3f spot = s.entities[size_t(m.combat)].origin;
  sh::Vec3f d = spot - e.origin;
  d.z = 0;
  if (sh::length(d) >= 16) {
    go_to(s, m, spot, kind(m).run);
    return;
  }
  const int at = m.combat;
  arrive(s, at);
  q2_combat_point_missing(s, at);
  const Q2Entity& point = s.entities[size_t(at)];
  m.combat = q2_find_named(s, point.target, "point_combat");
  if (m.combat < 0) m.hold = (point.spawnflags & 1) != 0 && !afloat(kind(m));
}

void think(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
  if (!k.flies && !k.swims) targets_monster_touch(s, m);
  map_monster_touch(s, m.entity);
  fall(s, m);
  if (lent_down(s, m)) return;  // a lent one that will get up again
#if SE_BUILT_Q1
  if (quake_down(s, m)) return;  // knocked down, to get up again
#endif
  if (m.leaping) return;         // in the air
  if (gz_jumping(s, m)) return;  // a ledge jump in the air
  if (m.duck_frame >= 0) {       // a dodge's duck: nothing else
    ducking(s, m);
    return;
  }
  // A tank's enemy fallen but not torn apart (health above -80) and in sight: it stamps on him
  // (frames 77 to 114, no harm done), then forgets him.
  if (m.stomp < 0 && m.enemy >= 0 && !foe_alive(s, m.enemy) && stamps(m) &&
      s.players[m.enemy].health > -80 && reaches(s, m, m.enemy, kOpaque))
    m.stomp = 0;
  if (m.stomp >= 0) {
    m.pose.shown = 77 + m.stomp;
    m.pose.shown_run = {77, 114};
    if (m.enemy >= 0) turn(e, k, yaw_to(foe_at(s, m.enemy) - e.origin));
    if (++m.stomp > 37) {
      m.stomp = -1;
      m.enemy = m.old_enemy = -1;
    }
    return;
  }
  if (m.enemy != -1 && !foe_alive(s, m.enemy)) {  // dead or gone: back to the one before
    m.enemy = m.old_enemy != -1 && foe_alive(s, m.old_enemy) ? m.old_enemy : -1;
    m.old_enemy = -1;
    if (m.enemy != -1) found(s, m, m.enemy, false);
  }
  if (k.turret) {  // sits its turret: aims it at whom it sees, fires once it has seen long enough
    if (m.enemy == -1) notice(s, m);
    targets_turret(s, m, m.enemy >= 0 && sees(s, m, m.enemy) ? m.enemy : -1);
    return;
  }
  if (reckoning_monster_think(s, m)) return;
  if (gz_base_think(s, m)) return;  // Ground Zero's base kinds' (q2_gz_base_monsters.cpp)
  if (gz_think(s, m)) return;       // Ground Zero's kinds' own (q2_gz_monsters.cpp)
  if (k.medic && tend(s, m)) return;
  if (m.enemy == -1 && !m.chant) notice(s, m);
  if (m.enemy == -1 && m.sound_target) {  // to the noise; within 64 it stands, 5 s on forgets it
    sh::Vec3f d = m.sound_at - e.origin;
    d.z = 0;
    if (sh::length(d) <= gc::q2_mind::kSoundNear) {
      turn(e, k, yaw_to(d));
      if (s.level_time > m.sound_time + gc::q2_mind::kSoundForget) m.sound_target = false;
      return;
    }
    go_to(s, m, m.sound_at, k.run);
    return;
  }
  if (m.enemy == -1) voice(s, m);
  if (m.enemy == -1) {  // walks its path, or stands
    if (m.corner >= 0) {
      const Q2Entity& c = s.entities[size_t(m.corner)];
      sh::Vec3f d = c.origin - e.origin;
      d.z = 0;
      if (s.level_time + 0.001 < m.corner_wait) return;  // held at its corner
      if (sh::length(d) < 16) {
        named(m, "misc_actor") ? actor_arrive(s, m) : arrive_corner(s, m);
        return;
      }
      go_to(s, m, c.origin, k.walk);
    }
    return;
  }
  if (sees(s, m, m.enemy) || reaches(s, m, m.enemy, kOpaque)) {
    m.seen_at = s.level_time;
    m.last_sight = foe_at(s, m.enemy);
    m.trail_time = s.level_time;
    m.lost = m.on_trail = false;
    gz_seen(s, m);  // blind fire's mark
  } else {
    if (gz_hints(s, m)) return;  // Ground Zero's hint paths toward him
    if (q1_mind::runs(k.model))
      m.lost = m.on_trail = false;  // one of Quake's makes for him, seen or not
    else
      pursue(s, m);  // out of sight: the last sighting, then his trail; it never gives him up
  }
  if (lent_row(m.kind) != nullptr) {  // another game's: its own mind from here
    lent_thinks(s, m);
    return;
  }
  if (s.level_time + 0.001 < m.pain_hold) return;  // flinching
  if (gz_dodge_step(s, m)) return;                 // Ground Zero's side-step
  if (m.run_shoot >= 0) {
    run_and_shoot(s, m);
    return;
  }
  attacking(s, m);
  if (s.level_time + 0.001 < m.busy_until) return;
  if (k.screen) m.screen = std::max(m.screen, 0);
  if (m.combat < 0) choose(s, m);  // none on the way to its combat point
  if (s.level_time + 0.001 < m.busy_until) return;
  // The run: to its combat point first, then at the enemy (or where it was last seen).
  if (m.combat >= 0) {
    to_combat_point(s, m);
    return;
  }
  if (m.hold) {
    turn(e, k, yaw_to(m.last_sight - e.origin));
    return;
  }
  if (m.lost) {
    go_to(s, m, m.goal, k.run);
    return;
  }
  // Facing him, a run's step to one side; blocked, the other side (Ground Zero's walkers too,
  // while they see him).
  if (m.slide && (k.flies || (gz_ai(s) && sees(s, m, m.enemy)))) {
    const float to = yaw_to(m.last_sight - e.origin);
    turn(e, k, to);
    m.ideal_yaw = to;
#if SE_BUILT_Q1
    const float step_len =
        q1_mind::runs(k.model) ? q1_mind::kScragSlide : gz_slide_step(s, m, k.run * kStep);
#else
    const float step_len = gz_slide_step(s, m, k.run * kStep);
#endif
    for (int tries = 0; tries < 2; tries++) {
      const sh::Vec3f side = forward_of(to + (m.slide_left ? 90.0f : -90.0f)) * step_len;
      if (step(s, m, side)) return;
      m.slide_left = !m.slide_left;
    }
    return;
  }
  sh::Vec3f goal = m.last_sight;
  if (afloat(k)) goal.z += k.hover;  // a flier keeps 30 to 40 above him (the carrier 104)
  if (range_to(e.origin, m.last_sight) == Range::melee && k.melee[0].fire == Fire::none) {
    turn(e, k, yaw_to(goal - e.origin));
    return;
  }
  sh::Vec3f d = goal - e.origin;
  d.z = 0;
  if (sh::length(d) < 40) {  // close enough
    turn(e, k, yaw_to(d));
    if (afloat(k)) go_to(s, m, goal, k.run);
    return;
  }
  go_to(s, m, goal, k.run);
}

// A boss's wreck thrown apart, or a flier's crash: the blast, and nothing left.
void blow_up(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  fight_effect(s, "te_explosion", e.origin);
  e.gone = true;
}

// The spare Makron that waits inside boss `m` (Jorg) comes out and leaps at the frame's player.
void bring_out(Q2Server& s, const Q2Monster& m) {
  for (Q2Monster& o : s.monsters) {
    if (!o.spare || !o.waiting) continue;
    Q2Entity& e = body(s, o);
    if (e.block != body(s, m).block) continue;
    o.spare = false;
    o.waiting = false;
    e.hidden = false;
    e.box = true;
    e.origin = body(s, m).origin;
    s.monsters_total++;
    const int slot = s.sight_client;
    if (!hunted(s, slot)) return;
    sh::Vec3f d = unpack(s.players[slot].move.origin) - e.origin;
    d.z = 0;
    e.angles.y = o.ideal_yaw = yaw_to(d);
    sh::normalize(d);
    e.origin.z += 1;
    o.velocity = d * 400 + sh::Vec3f{0, 0, 200};
    o.on_ground = false;
    found(s, o, slot, false);
    return;
  }
}

// A dead monster's frame: its fall, and a boss's or a crashed flier's end.
void lie(Q2Server& s, Q2Monster& m) {
  fall(s, m);
  Q2Entity& e = body(s, m);
  if (e.gone) return;
  const End end = kind(m).end;
  if (gz_boss_lie(s, m)) return;  // Ground Zero's bosses' own deaths (q2_gz_bosses.cpp)
  if (end == End::crash) {
    if (m.on_ground || s.level_time + 0.001 >= m.end_at) blow_up(s, m);
    return;
  }
  if (end != End::boss && end != End::launch) return;
  if (s.level_time + 0.001 < m.end_at) return;
  m.boom_step++;  // eight blasts round the wreck, 0.1 s apart, then its pieces
  if (m.boom_step < 8) {
    const float k = m.boom_step < 4 ? 24.0f : 48.0f;
    const float sx = (m.boom_step & 1) != 0 ? k : -k, sy = (m.boom_step & 2) != 0 ? k : -k;
    fight_effect(s, "te_explosion", e.origin + sh::Vec3f{sx, sy, 24 + float(m.boom_step * 2)});
    if (end == End::launch && m.boom_step == 7) bring_out(s, m);
    return;
  }
  e.gone = true;
  gib_monster(s, m, 500);
}

// Whether a blow that left dead `m` at `health` tears it apart: at its gib health or under, or as
// Quake says of its own.
bool tears(const Q2Monster& m, int health) {
  bool torn = health <= kind(m).gib;
#if SE_BUILT_Q1
  quake_torn(m.kind, health, torn);
#endif
  return torn;
}

void die(Q2Server& s, Q2Monster& m, int attacker, int damage) {
  Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
  m.dead = true;
  m.died_at = s.level_time;
  m.duck_frame = m.duck_pose = -1;  // a duck ends at death (the corpse's box is `lay_down`'s)
  m.ducked = m.leaping = false;
  m.screen = 0;
  e.corpse = true;  // shots meet a corpse, moves pass it
  if (!k.good && gz_counted(m)) s.monsters_killed++;
  gz_died(s, m);
  lent_dies(s, m);
  // Co-op scores each kill to the player who made it.
  if (!k.good && attacker >= 0 && attacker < sh::kMaxClients && s.cvars.find("coop")->on() &&
      !s.cvars.find("deathmatch")->on())
    s.players[attacker].frags += 1;
  const gc::q2_death::DeathChoice dc = monster_death(pain_class(k), damage, s.rng);
  m.death_run = dc.run;
  // Torn apart by this blow: the gibs' cry alone, not its own.
  const bool torn = tears(m, e.health) && (k.end == End::corpse || k.end == End::crash);
  if (!torn && named(m, "misc_insane"))  // a prisoner dies with a man's cry, one of four, close by
    sound(s, m.entity, kInsaneDeaths[std::min(3, static_cast<int>(random01(s) * 4))], 2);
  else if (!torn && !lent_kind(m.kind))
    sound(s, m.entity, dc.sound != nullptr ? dc.sound : k.death, dc.everywhere ? 0.0f : 1.0f);
  if (m.patient >= 0) {  // a medic's patient is free for another
    s.monsters[size_t(m.patient)].claimed = false;
    m.patient = -1;
  }
  if (!m.item.empty()) fight_drop_at(s, e.origin, m.item);
  // Its `deathtarget` in place of its `target`, when the map gives one.
  if (e.block >= 0 && size_t(e.block) < s.map->entities.size()) {
    const std::string& deathtarget = s.map->entities[size_t(e.block)].get_any_case("deathtarget");
    if (!deathtarget.empty()) e.target = deathtarget;
  }
  map_use_targets(s, m.entity, m.enemy >= 0 ? m.enemy : attacker >= 0 ? attacker : -1);
  switch (k.end) {
    case End::explode:
      if (k.burst > 0) fight_blast(s, e.origin, -1, k.burst, float(k.burst) + 40, cause_of(m));
      blow_up(s, m);
      return;
    case End::boss:
    case End::launch:
      m.end_at = s.level_time + double(k.death_time);
      return;
    case End::crash:
      m.end_at = s.level_time + double(k.death_time) + 15;
      break;
    case End::corpse:
      break;
  }
  if (torn) {
    e.gone = true;
    gib_monster(s, m, damage);
  }
  m.falling = true;
}

// The body once it lies (its death run played out, or none to play) takes the corpse's box
// (q2_monster_mind.hpp's `corpse_box`). Until then it keeps the box it stood in, so the pellets
// that follow the one that killed it, and the shots at it as it falls, still land and may throw
// it apart. `was`: its frame before this step.
void lay_down(Q2Server& s, Q2Monster& m, int was) {
  const auto& p = m.pose;
  if (!m.falling) return;
#if SE_BUILT_Q1
  quake_falls(s, m);
#endif
  if (p.act == gc::SqMonsterPose::Act::death && (p.frame < p.span.last || p.frame != was)) return;
  m.falling = false;
  Q2Entity& e = body(s, m);
  float lo[3] = {e.mins.x, e.mins.y, e.mins.z}, hi[3] = {e.maxs.x, e.maxs.y, e.maxs.z};
  gc::q2_mind::corpse_box(looks_like(kind(m)), lo, hi);
  e.mins = {lo[0], lo[1], lo[2]};
  e.maxs = {hi[0], hi[1], hi[2]};
}

}  // namespace monster_ai

const char* monster_obituary(int cause) {
  const int k = cause - kSqByMonster;
  if (k < 0 || k >= kKindCount) return nullptr;
  return kKinds[k].name;
}

bool monster_green(const Q2Server& s, int e) {
  const int i = monster_index(s, e);
  return i >= 0 && monster_kind(s.monsters[size_t(i)].kind).green;
}

int monster_index(const Q2Server& s, int e) {
  for (size_t i = 0; i < s.monsters.size(); i++)
    if (s.monsters[i].entity == e) return static_cast<int>(i);
  return -1;
}

namespace {
bool named_jail5(std::string_view map) {
  constexpr std::string_view kJail5 = "jail5";
  if (map.size() != kJail5.size()) return false;
  for (size_t i = 0; i < map.size(); i++)
    if ((map[i] >= 'A' && map[i] <= 'Z' ? char(map[i] + 32) : map[i]) != kJail5[i]) return false;
  return true;
}

// Another game's monster whose box does not fit where the map placed its partner stands at the
// nearest spot where it does (classic/lent_place.hpp), or takes a man's box; the game's own are
// left as the map has them, stuck ones too. Only the map's brushes are asked.
void fit_where_placed(Q2Server& s, Q2Monster& m) {
  if (m.spare || !(q1_mind::runs(kind(m).model) || lent_kind(m.kind))) return;
  Q2Entity& e = s.entities[size_t(m.entity)];
  const auto clear_of = [&](sh::Vec3f p, sh::Vec3f lo, sh::Vec3f hi) {
    const gc::Q2Trace t = map_trace(s, p, lo, hi, p, kMonsterMask, m.entity);
    return !t.start_solid && !t.all_solid;
  };
  if (clear_of(e.origin, e.mins, e.maxs)) return;
  if (const auto p =
          gc::nearest_clear(e.origin, [&](sh::Vec3f by) { return clear_of(by, e.mins, e.maxs); })) {
    e.origin = *p;
    return;
  }
  const auto& l = gc::kManMins;
  const auto& h = gc::kManMaxs;
  const sh::Vec3f man_lo{l[0], l[1], l[2]}, man_hi{h[0], h[1], h[2]};
  if (clear_of(e.origin, man_lo, man_hi)) e.mins = man_lo, e.maxs = man_hi;
}

// One in another's place under classic remix: that one's health and what its hits are worth, as
// the map's text says (`cr_monsters_match`, classic/monster_might.hpp).
void as_hard_as_told(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = s.entities[size_t(m.entity)];
  if (m.spare || e.block < 0) return;
  const ge::bsp::Entity& keys = s.map->entities[size_t(e.block)];
  const int health = std::atoi(keys.get(std::string(gc::kMatchHealthKey)).c_str());
  const auto harm = static_cast<float>(std::atof(keys.get(std::string(gc::kMatchHarmKey)).c_str()));
  if (health > 0) {
#if SE_BUILT_Q1
    if (q1_mind::gets_up(kind(m).classname)) {
      m.mends_left = health;
    } else
#endif
      e.health = e.max_health = health;
  }
  if (harm > 0) m.match_harm = harm;
}
}  // namespace

void monster_spawn(Q2Server& s) {
  s.monsters.clear();
  s.bad_areas.clear();
  for (int i = 0; i < 8; i++) {  // a new map: no trail yet
    s.trail_at[i] = {};
    s.trail_time[i] = 0;
    s.trail_yaw[i] = 0;
  }
  s.trail_head = 0;
  for (Q2Player& p : s.players) p.trail_last = {};
  s.monsters_total = s.monsters_killed = 0;
  s.sight_entity = -1;
  // A boss that brings out another at its death (Jorg) has it waiting inside, unseen: a map
  // entity of its own, so it has its world row from the start.
  const size_t mapped = s.entities.size();
  for (size_t i = 0; i < mapped; i++) {
    const int k = kind_of(s, s.entities[i].classname);
    if (k < 0 || s.entities[i].gone || monster_kind(k).end != End::launch || deathmatch(s))
      continue;
    Q2Entity spare = s.entities[i];
    spare.classname = "monster_makron";
    spare.targetname.clear();
    spare.spawnflags = 2;
    s.entities.push_back(spare);
  }
  gz_spares(s);
  monster_torsos(s);
  for (size_t i = 0; i < s.entities.size(); i++) {
    Q2Entity& e = s.entities[i];
    const int k = kind_of(s, e.classname);
    if (k < 0 || e.gone) continue;
    const Kind& kd = monster_kind(k);
    if (deathmatch(s) && !kd.keep) {
      e.gone = true;
      continue;
    }
    Q2Monster m;
    m.entity = static_cast<int>(i);
    m.kind = k;
    m.spare = i >= mapped || e.block < -1;  // a boss's or a spawner's, waiting unseen
    e.health = kd.health;
    e.max_health = kd.health;
    e.mins = kd.mins;
    e.maxs = kd.maxs;
    e.box = true;
    if (m.spare) {
      const auto found = std::find(s.models.begin(), s.models.end(), kd.model);
      e.modelindex = static_cast<int>(found - s.models.begin());
    }
    // A monster waiting for a use that nothing can give (no name to be targeted by) is said, and
    // with g_fix_triggered 1 stands from the start like any other.
    if (!m.spare && !kd.prop && (e.spawnflags & 2) != 0 && e.targetname.empty()) {
      s.console.push_back("triggered " + e.classname + " at " + q2_pos(e.origin) +
                          " has no targetname");
      if (s.cvars.find("g_fix_triggered")->integer() != 0) e.spawnflags &= ~2;
    }
    // jail5's flyers placed at height -104 are waited on by their target's name: the map gives
    // them a target where it meant a name.
    if (kd.classname == std::string_view("monster_flyer") && e.origin.z == -104 &&
        named_jail5(s.map_name)) {
      e.targetname = e.target;
      e.target.clear();
    }
    m.screen = kd.screen ? 100 : 0;
    m.shield = kd.shield_flag == 0 || (e.spawnflags & kd.shield_flag) != 0 ? kd.shield : 0;
    m.ambush = (e.spawnflags & 5) != 0;
    if (!m.spare) m.item = s.map->entities[size_t(e.block)].get_any_case("item");
    if (((e.spawnflags & 2) != 0 || m.spare) && !kd.prop) {  // waits hidden for a use
      e.hidden = true;
      e.box = false;
      m.waiting = true;
    }
    m.ideal_yaw = e.angles.y;
    m.corner = q2_find_named(s, e.target, "path_corner");
    const std::string combattarget =
        m.spare ? std::string() : s.map->entities[size_t(e.block)].get_any_case("combattarget");
    m.combat = q2_find_named(s, combattarget.empty() ? e.target : combattarget, "point_combat");
    if (m.combat < 0) m.lost_combat = combattarget;
    if (m.corner >= 0)
      e.angles.y = m.ideal_yaw = yaw_to(s.entities[size_t(m.corner)].origin - e.origin);
    if (kd.turret) m.gravity = 0;              // it rides its turret
    if ((e.spawnflags & 8) != 0 && kd.good) {  // crucified: hung in place, never falls
      e.mins = {-16, 0, 0};
      e.maxs = {16, 8, 32};
      m.gravity = 0;
    }
    gz_spawned(s, m);  // Ground Zero's kinds' own (q2_gz_monsters.cpp)
    lent_spawned(s, m);
    as_hard_as_told(s, m);
    if (e.gone) continue;
    s.monsters.push_back(m);
    if (!kd.prop && !kd.good && !m.spare) s.monsters_total++;
  }
  beams_spawn(s);
  for (Q2Monster& m : s.monsters) fit_where_placed(s, m);
  for (Q2Monster& m : s.monsters) reckoning_monster_spawn(s, m);
  // Walkers to the floor. One waiting hidden for a use is not: it keeps the place the map gave it
  // less the spawn frame's fall (8 units: 0.1 s of gravity from rest, or onto a floor nearer), and
  // falls from there when it appears (city1's soldiers dropping into the yard from 372). A swimmer
  // is not dropped but falls for the two frames before its first look at the water (8 units, then
  // 16), and sinks on from there at 160 a second, which the water wears off (fall): bunk1's fish on
  // the pool's floor, fact1's a few feet under where they were placed.
  for (Q2Monster& m : s.monsters) {
    if (!monster_kind(m.kind).swims || m.gravity == 0 || m.waiting || m.spare) continue;
    Q2Entity& e = s.entities[size_t(m.entity)];
    for (const float v : {-80.0f, -160.0f}) {
      const ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin + sh::Vec3f{0, 0, v * kStep});
      if (t.start_solid) break;
      e.origin = t.end;
      m.velocity.z = v;
      if (t.fraction < 1) {
        m.velocity = {};
        m.on_ground = t.normal.z > 0.7f;
        break;
      }
    }
    liquids_level(s, m);
  }
  for (Q2Monster& m : s.monsters) {
    if (afloat(monster_kind(m.kind)) || m.gravity == 0) continue;
    Q2Entity& e = s.entities[size_t(m.entity)];
    const float sky = m.gravity < 0 ? -1.0f : 1.0f;  // a ceiling's walker up to its ceiling
    if (m.waiting && !m.spare) {
      const ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin - sh::Vec3f{0, 0, 8 * sky});
      if (!t.start_solid) e.origin = t.end;
      // Footing only from a fall that ended on a floor: one placed touching it starts in it and
      // is left as placed, not standing.
      m.on_ground = !t.start_solid && t.fraction > 0 && t.fraction < 1;
      continue;
    }
    const ge::classic::Q2Trace t =
        sweep(s, m, e.origin + sh::Vec3f{0, 0, sky}, e.origin - sh::Vec3f{0, 0, 256 * sky});
    // Started in solid, it still drops: the brush it starts in does not stop the sweep (city3's
    // iron maiden, placed with her head in the ceiling). Only one wholly in solid stays.
    if (t.all_solid) {
      m.start_solid = true;
      continue;
    }
    e.origin = t.end;
    // Still stuck where it landed, it has no footing: hangar1's infantry in their crates.
    m.start_solid = sweep(s, m, e.origin, e.origin).start_solid;
    m.on_ground = t.fraction < 1 && !m.start_solid;
  }
  for (Q2Monster& m : s.monsters) {  // standing, where they were placed
    m.pose.last = s.entities[size_t(m.entity)].origin;
    const gc::SqMonsterPoses* t = gc::sq_monster_poses(looks_like(monster_kind(m.kind)));
    if (t != nullptr && !t->stand.none()) {  // its stand (or either), on a frame at random
      const gc::SqSpan stand = !t->stand2.none() && random01(s) > 0.5 ? t->stand2 : t->stand;
      m.pose.span = stand;
      const int frames = stand.last - stand.first + 1;
      m.pose.frame = stand.first + std::min(frames - 1, static_cast<int>(random01(s) * frames));
    }
  }
}

namespace {

// Monster `m` in liquid this think: its level (1 above its feet, then 26 and 22 higher), the
// sounds going in and out, lava's 10 a level every 0.2 s and slime's 4 a level every second, and
// drowning: 12 s of air under, then 2 more a second from 2 up to 15, at most once a second (by the
// pain's wait, which it shares). A swimmer drowns out of the water instead, after 9 s. Hurt by the
// world, with no push.
void liquids(Q2Server& s, Q2Monster& m) {
  liquids_level(s, m);
  const int level = m.water_level;
  const int type = m.water_type;
  const Kind& k = kind(m);
  const double now = s.level_time;
  if (k.amphibian || (k.swims ? level > 0 : level < 3)) m.air_until = now + (k.swims ? 9 : 12);
  if (now + 0.001 >= m.air_until && now + 0.001 >= m.pain_at + kPainEvery) {
    const int dmg = std::min(15, 2 + 2 * static_cast<int>(now - m.air_until));
    m.pain_at = now + 1 - kPainEvery;  // the next in a second, and no flinch for this one
    monster_damage(s, m.entity, -1, dmg, {}, true);
    if (m.dead || body(s, m).gone) return;
  }
  if (level == 0) {
    if (m.in_water) sound(s, m.entity, "player/watr_out.wav");
    m.in_water = false;
    return;
  }
  if (!m.in_water) {  // going in: the first burn on this think
    const bool lava = (type & sh::kSqLava) != 0;
    sound(s, m.entity,
          lava ? (random01(s) < 0.5 ? "player/lava1.wav" : "player/lava2.wav")
               : "player/watr_in.wav");
    m.in_water = true;
    m.liquid_hurt_at = 0;
  }
  if ((type & sh::kSqLava) != 0 && now + 0.001 >= m.liquid_hurt_at) {
    m.liquid_hurt_at = now + 0.2;
    monster_damage(s, m.entity, -1, 10 * level, {}, true);
  } else if ((type & sh::kSqSlime) != 0 && now + 0.001 >= m.liquid_hurt_at) {
    m.liquid_hurt_at = now + 1;
    monster_damage(s, m.entity, -1, 4 * level, {}, true);
  }
}

}  // namespace

void monster_frame(Q2Server& s) {
  if (s.monsters.empty()) return;
  trail_frame(s);
  // The frame's player in turn, for the monsters to look at.
  for (int k = 1; k <= sh::kMaxClients; k++) {
    const int slot = (s.sight_client + k) % sh::kMaxClients;
    if (targetable(s, slot)) {
      s.sight_client = slot;
      break;
    }
  }
  // What a monster's move can set off, listed once for the frame (`Q2Server::touch_listed`).
  targets_list_touch(s);
  map_list_touch(s);
  s.touch_upto = s.entities.size();
  s.touch_listed = true;
  for (size_t i = 0; i < s.monsters.size(); i++) {
    list_blockers(s);  // what his traces can meet, as the ones before him left it
    Q2Monster& m = s.monsters[i];
    if (kind(m).prop) {  // the commander's body: falls, and after a use slumps, frame by frame
      if (kind(m).keep && m.used_at >= 0 && s.level_time + 0.001 >= m.used_at + 2.2 &&
          s.level_time < m.used_at + 2.25)
        sound(s, m.entity, "tank/thud.wav");
      if (kind(m).keep && s.level_time >= 0.5) fall(s, m);
      continue;
    }
    if (m.dead) {
      lie(s, m);
      const int was = m.pose.frame;
      pose_monster(s, m);
      if (m.pose.frame != was) dying_shot(s, m);
      lay_down(s, m, was);
      monster_footstep(s, m);
      flies(s, m);
      continue;
    }
    if (m.waiting || body(s, m).gone) continue;
    think(s, m);
    if (!m.dead && !body(s, m).gone) liquids(s, m);
    pose_monster(s, m);
    monster_footstep(s, m);
  }
  s.touch_listed = false;
}

int monster_duck_frame(std::string_view classname) {
  for (const Duck& d : kDucks)
    if (classname == d.classname) return d.first + d.held;
  return -1;
}

}  // namespace shooters_edge::server
