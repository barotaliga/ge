// Quake II runner's damage (q2_fight.hpp; the rules in q2_server.hpp and q2_combat.hpp):
// sounds, flashes and effects of a fight, the shot's line, damage through the armour, midair,
// radius damage and what it can reach, missiles and their explosions.
//
// ge:summary Quake II runner's damage: hurt through armour, radius damage, can-damage, explosions
// ge:keywords q2 fight radius-damage can-damage armour knockback midair explosion gib muzzle-flash
// ge:skill shooter
// ge:test tests/shooters_edge_q2_fight_test.cpp
#include "shooter/antilag.hpp"
#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_fight;

namespace detail::q2_fight {

void sound(Q2Server& s, int ent, sh::Vec3f at, const char* sample, float volume) {
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = kEveryone;
  ev.ent = ent;
  ev.level = 1;  // the weapon's channel
  ev.origin = at;
  ev.values[0] = 255 * volume;
  ev.values[1] = 1;
  ev.text = sample;
  event(s, std::move(ev));
}

// A player's muzzle flash `value` (games/q2/server/q2_flash.hpp, the silenced bit in it) at his
// origin.
void muzzle_flash(Q2Server& s, int slot, sh::Vec3f origin, int value) {
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = kEveryone;
  ev.ent = slot + 1;
  ev.origin = origin;
  ev.values[0] = static_cast<float>(value);
  ev.text = "q2_flash";
  event(s, std::move(ev));
}

// A sound from player `slot`'s body on `channel`.
void body_sound(Q2Server& s, int slot, int channel, const std::string& sample) {
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = kEveryone;
  ev.ent = slot + 1;
  ev.level = channel;
  ev.origin = unpack(s.players[slot].move.origin);
  ev.values[0] = 255;
  ev.values[1] = 1;
  ev.text = sample;
  event(s, std::move(ev));
}

// One of `n` variants for `slot`'s sound this frame, off a stream of its own (the rules' stream
// is left as it was, so the shots and the items fall as before).
int variant(const Q2Server& s, int slot, uint32_t salt, int n) {
  ge::core::Rng r = ge::core::make_rng(static_cast<uint32_t>(s.frame_number) * 64u +
                                       static_cast<uint32_t>(slot) + salt * 4096u + 0x50u);
  return ge::core::int_in(r, 0, n - 1);
}

// A point effect `name` at `at` thrown along `way` (the surface's normal at a hit; none: up).
void effect(Q2Server& s, const char* name, sh::Vec3f at, sh::Vec3f way) {
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = kEveryone;
  ev.origin = at;
  ev.values[0] = way.x;
  ev.values[1] = way.y;
  ev.values[2] = way.z;
  ev.text = name;
  event(s, std::move(ev));
}

// A line effect `name` from `from` to `to` (a rail's): the start in `origin`, the end in `values`.
void line_effect(Q2Server& s, const char* name, sh::Vec3f from, sh::Vec3f to, int ent) {
  NetEvent ev;
  ev.kind = EventKind::trail_effect;
  ev.to = kEveryone;
  ev.ent = ent;
  ev.origin = from;
  ev.values[0] = to.x;
  ev.values[1] = to.y;
  ev.values[2] = to.z;
  ev.text = name;
  event(s, std::move(ev));
}

void print_to(Q2Server& s, int slot, std::string text) {
  NetEvent ev;
  ev.kind = EventKind::print;
  ev.to = 1u << slot;
  ev.reliable = true;
  ev.level = 2;
  ev.text = std::move(text);
  event(s, std::move(ev));
}

// A body thrown apart at `at`: its sound from entity `ent`, the blood and its pieces (`t`).
void gib(Q2Server& s, int ent, sh::Vec3f at, const SqGibThrow& t) {
  gibs_throw(s, t);
  sound(s, ent, at, kGib);
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = kEveryone;
  ev.origin = at;
  ev.values[3] = 32;
  ev.text = "te_blood";
  event(s, std::move(ev));
}

void print_all(Q2Server& s, std::string text, int level) {
  NetEvent ev;
  ev.kind = EventKind::print;
  ev.to = kEveryone;
  ev.reliable = true;
  ev.level = level;
  ev.text = std::move(text);
  event(s, std::move(ev));
}

// Whether the walls hide player `p`, where he is now, from a line's start.
static bool covered(const Q2Server& s, sh::Vec3f from, const Q2Player& p, int skip_entity) {
  const sh::AntilagPlace at{unpack(p.move.origin), p.mins, p.maxs};
  for (int i = 0; i < sh::kAntilagSeenPoints; i++)
    if (map_trace(s, from, {}, {}, sh::antilag_seen_at(at, i), kWorldMask, skip_entity).fraction >=
        1)
      return false;
  return true;
}

// A line from `from` to `to` through the walls and the living players (not those in `skip`, a
// bit per slot).
// (lag compensation, q2_server.hpp's lag_place: each met where the shooter saw him; with
// `lag_cover`, one met there who has reached cover since is not hit, and the line is drawn again
// with everyone where he is.)
constexpr float kStandingTop = 32;  // a standing player's box over his place
Line shoot_line(Q2Server& s, sh::Vec3f from, sh::Vec3f to, uint32_t skip, int skip_entity) {
  Line out;
  const gc::Q2Trace t = map_trace(s, from, {}, {}, to, kShotMask, skip_entity);
  // One that starts inside a wall comes out of it (a laser set into one: jail1's four, which stood
  // where they started); only a line that never leaves it goes nowhere.
  out.fraction = t.all_solid ? 0 : t.fraction;
  out.normal = t.normal;
  bool met_then = false;  // the player it met was put where the shooter saw him
  out.sky = t.fraction < 1 && (t.surface_flags & kSurfSky) != 0;
  if (t.fraction < 1) out.mover = map_entity_of_row(s, t.entity);
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (((skip >> i) & 1) != 0 || !fightable(s, i)) continue;
    const Q2Player& p = s.players[i];
    sh::Vec3f at = unpack(p.move.origin), mins = p.mins, maxs = p.maxs;
    bool moved = false;
    if (s.lag_shooter >= 0 && s.lag_place != nullptr) {  // where the shooter saw him
      sh::Vec3f then, lo, hi;
      if (s.lag_place(s.lag_ctx, s.lag_shooter, i, then, lo, hi)) {
        moved = true;
        at = then;
        mins = lo;
        maxs = hi;
      }
    }
    float f = -1;
    if (s.line_hits == nullptr) {
      f = sq_enter_box(from, to, at + mins, at + maxs);
    } else {  // another game's weapon: its set's box, its skin short
      const sh::HitBox box = sh::shot_box(*s.line_hits, at, maxs.z < kStandingTop, maxs.z);
      if (const sh::ShotMeet met = sh::shot_meets(*s.line_hits, from, to, box); met.hit())
        f = met.fraction;
    }
    if (f >= 0 && f < out.fraction) {
      out.fraction = f;
      out.player = i;
      out.sky = false;
      met_then = moved;
    }
  }
  if (met_then && s.lag_cover && covered(s, from, s.players[out.player], skip_entity)) {
    const int shooter = std::exchange(s.lag_shooter, -1);
    const Line now = shoot_line(s, from, to, skip, skip_entity);
    s.lag_shooter = shooter;
    return now;
  }
  if (out.player >= 0) {  // a body: the hit faces back along the line
    out.mover = -1;
    out.normal = from - to;
    sh::normalize(out.normal);
  }
  out.end = from + (to - from) * out.fraction;
  return out;
}

// Whether a blast at `at` reaches a body at `o` (player `i`'s origin): a clear line to it, or to it
// moved 15 each way in x and y.
bool reaches(const Q2Server& s, sh::Vec3f at, sh::Vec3f o) {
  const sh::Vec3f tries[5] = {o, o + sh::Vec3f{15, 15, 0}, o + sh::Vec3f{15, -15, 0},
                              o + sh::Vec3f{-15, 15, 0}, o + sh::Vec3f{-15, -15, 0}};
  for (const sh::Vec3f& t : tries)
    if (map_trace(s, at, {}, {}, t, kWorldMask).fraction >= 1) return true;
  return false;
}
// A player as a blast meets him, and whether one at `at` finds a line to him clear by `hits`.
sh::HitBody body_of(const Q2Player& p) {
  const sh::Vec3f o = unpack(p.move.origin);
  return {o, o + p.mins, o + p.maxs, centre_of(p)};
}
bool can_damage(Q2Server& s, sh::Vec3f at, int i, const sh::HitRules& hits) {
  for (const sh::Vec3f& to : sh::blast_sight(hits, body_of(s.players[i])))
    if (map_trace(s, at, {}, {}, to, kWorldMask).fraction >= 1) return true;
  return false;
}
// The hit set a weapon brings (genres/shooter/hit_rules.hpp): Quake's weapons hit by Quake's
// rules, everything else by the game's own. And the speed a blow of `knockback` adds by it.
const sh::HitRules& hits_of(int weapon) {
  return *profiles::remix_hits("q2", sq_quake_weapon(weapon)   ? "q1"
                                     : sq_arena_weapon(weapon) ? "q3"
                                                               : "q2");
}
float push_of(int weapon, int knockback, bool own) {
  if (sq_quake_weapon(weapon) || sq_arena_weapon(weapon))
    return sh::blow_push(hits_of(weapon), float(knockback), own);
  return sq_knockback(knockback, kMass, own);
}

// A blow on player `target` from `attacker` (a slot; -1 the world) along `dir`: pushed, shared
// with the armour, the rest off his health; at 0 he dies.
// Midair's level (`k_midair_minheight`, 0..4).
int midair_level(const Q2Server& s) {
  const auto* c = s.cvars.find("k_midair_minheight");
  return c != nullptr ? sh::midair_level(c->value) : sh::kMidairDefaultLevel;
}

// How far the bottom of player `i`'s box is above the floor straight under him (the world only).
float midair_height(const Q2Server& s, int i) {
  const Q2Player& p = s.players[i];
  const sh::Vec3f o = unpack(p.move.origin);
  const gc::Q2Trace t = map_trace(s, o, {}, {}, o - sh::Vec3f{0, 0, sh::kMidairProbe}, kWorldMask);
  return sh::midair_height(o.z, p.mins.z, t.end.z);
}

// A blow in midair (genres/shooter/midair.hpp): the push grown with the target's height and
// lifted on the floor, the armour worn as usual; then a counted rocket on another player kills
// (its frags kept for the obituary), drowning, lava, slime and a telefrag take what they take, and
// the rest takes no health.
void midair_hurt(Q2Server& s, int target, int attacker, sh::Vec3f dir, int damage, int knockback,
                 bool energy, int weapon, bool no_armour) {
  Q2Player& p = s.players[target];
  const float height = midair_height(s, target);
  const bool own = attacker == target;
  if (knockback > 0 && sh::normalize(dir) > 0) {
    const float push = push_of(weapon, knockback, own);
    const sh::MidairPush m = sh::midair_push(height, float(damage), own);
    sh::Vec3f v = unpack(p.move.velocity) + dir * (push * m.scale);
    v.z += dir.z * push * m.scale * m.lift;
    pack(p.move.velocity, v);
  }
  if (damage <= 0) return;
  const int saved = no_armour ? 0 : sq_armour_save(p.body, damage, energy);
  float take = 0;
  if (!std::isnan(s.rocket_from_z)) {
    if (attacker < 0 || own) return;
    const float rise = unpack(p.move.origin).z - s.rocket_from_z;
    const int frags = sh::midair_score(height, rise, midair_level(s));
    if (frags == 0) return;
    s.midair_frags = frags;
    s.midair_rise = rise;
    take = sh::kMidairKill;
  } else if (weapon == kSqByLava || weapon == kSqBySlime || weapon == kSqByWater ||
             weapon == kSqByTelefrag) {
    take = float(damage - saved);
  } else {
    return;
  }
  p.health -= take;
  if (p.health <= 0) {
    p.health = std::max(p.health, -999.0f);
    fight_kill(s, target, attacker, weapon);
  }
  s.midair_frags = 0;
}

// A blow the status bar shows for the frame (q2_bar.hpp): `bit` 1 to health, 2 to armour.
void mark_hit(const Q2Server& s, Q2Player& p, int bit, int points) {
  if (p.hit_frame != s.frame_number) p.hit_bits = 0;  // a new frame's blows
  p.hit_frame = s.frame_number;
  p.hit_bits |= bit;
  p.blow_parts[bit - 1] += points;  // blood (1) or armour (2): the screen's flash
}

void hurt(Q2Server& s, int target, int attacker, sh::Vec3f dir, int damage, int knockback,
          bool energy, int weapon, bool no_armour, bool past_invulnerable) {
  if (!fightable(s, target) || damage <= 0) return;
  // A teammate's blow does nothing with `dmflags` 256 (no friendly fire) but push.
  if (attacker >= 0 && attacker != target && fight_skin_mates(s, attacker, target) &&
      fight_anyflag(s, 256))
    damage = 0;
  if (damage > 0) damage = q2_mods_damage(s, target, attacker, damage);  // the push still lands
  if (damage > 0) {  // Ground Zero's tag: a blow the holder has no part in is a quarter less
    damage = gz_tag_damage(s, target, attacker, damage);
    if (damage == 0) return;  // and one that comes to nothing does not push either
  }
  if (fight_midair(s)) {
    midair_hurt(s, target, attacker, dir, damage, knockback, energy, weapon, no_armour);
    return;
  }
  Q2Player& p = s.players[target];
  if (!deathmatch(s) && skill(s) == 0) damage = std::max(1, damage / 2);
  const bool along = sh::normalize(dir) > 0;
  if (knockback > 0 && along) {
    const float push = push_of(weapon, knockback, attacker == target);
    pack(p.move.velocity, unpack(p.move.velocity) + dir * push);
  }
  if (attacker < 0) damage = monster_harm(s, s.blow_from, damage);
  if (damage == 0) return;  // the push lands
  damage = tech_harm_done(s, attacker, damage);
  // Ground Zero's spheres: a defender halves the blow before anything else saves any of it.
  const int by = attacker >= 0 ? attacker : s.blow_from >= 0 ? -2 - s.blow_from : -1;
  if (s.opt.pack == gc::Q2Pack::ground_zero) damage = gz_sphere_hurt(s, target, by, damage);
  if (p.invulnerable_until > s.level_time && !past_invulnerable) {  // the push lands
    if (s.level_time >= p.pain_sound_at + 2) {  // the blow turned aside, heard every 2 s at most
      p.pain_sound_at = s.level_time;
      body_sound(s, target, kItemChannel, "items/protect4.wav");
    }
    return;
  }
  if (p.god && !past_invulnerable) {  // `god` (q2_commands.hpp): sparks, no harm, no pain
    effect(s, "te_sparks", centre_of(p));
    if (weapon == kSqByCrush) p.crush_spared_at = s.level_time;
    return;
  }
  // Capture the flag: a mate's blow pushes and wears the armour (not with `dmflags` 262144), no
  // more.
  const bool mates = !past_invulnerable && attacker != target && ctf_mates(s, attacker, target);
  // What he sees of it: its points and push kick the view toward where it came from.
  if (!mates) gc::q2_view_blow(p.view, damage, along ? knockback : 0, dir * -1.0f);
  int saved = 0;
  if (!no_armour && !(mates && fight_anyflag(s, 262144))) {
    if (along) saved += fight_power_save(s, target, dir, damage);
    const int armour = sq_armour_save(p.body, damage - saved, energy);
    saved += armour;
    if (armour > 0) mark_hit(s, p, 2, armour);
  }
  if (mates) return;
  const int felt = tech_harm_felt(s, target, damage - saved);
  if (felt > 0) mark_hit(s, p, 1, felt);
  fight_dealt(s, attacker, target + 1, damage);
  stats_blow(s, attacker, target, weapon, damage);
  ctf_struck(s, attacker, target);
  p.health -= float(felt);
  p.struck_by = attacker < 0 ? s.blow_from : -1;
  if (p.health <= 0) {
    p.health = std::max(p.health, -999.0f);
    p.killing_blow = damage;
    fight_kill(s, target, attacker, weapon);
    return;
  }
  if (s.opt.pack == gc::Q2Pack::ground_zero) gz_sphere_hit(s, target, by);
  p.frame_damage += damage;  // the frame's pain cry hears it, the armour's share too
}

// Radius damage from `at`: each living player within `radius` of his box takes `damage` less half
// the distance to his box's centre (halved for the attacker), when the blast can reach him.
// Who a monster hears hurt it: a player's slot, else the monster that fired (`from`, a map
// entity) as -2 - its entity (q2_monsters.hpp's infighting), else -1.
int monster_hurt_by(int attacker, int from) {
  return attacker >= 0 ? attacker : from >= 0 ? -2 - from : -1;
}

void blast(Q2Server& s, sh::Vec3f at, int attacker, int damage, float radius, int ignore,
           int weapon, bool energy, int ignore_entity, int from, uint32_t skip) {
  const FightBlowFrom by(s, from);
  const sh::HitRules& hits = hits_of(weapon);
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (i == ignore || ((skip >> i) & 1u) != 0 || !fightable(s, i)) continue;
    // Whom it reaches, with how much, along which lines and which way are the weapon's hit
    // set's; the half on oneself is this game's.
    const sh::HitBody body = body_of(s.players[i]);
    float points = sh::blast_points(hits, at, float(damage), radius, body);
    if (points < 0) continue;
    if (i == attacker) points *= 0.5f;
    if (!can_damage(s, at, i, hits)) continue;
    const BlowHow how(s, kSqHowBlast);
    hurt(s, i, attacker, sh::blast_push_way(hits, at, body), static_cast<int>(points),
         static_cast<int>(points), energy, weapon);
  }
  // The map's shootable movers (a door or button with health) and the monsters: less half the
  // distance to the middle of its box, when within the radius; a monster only when the blast
  // reaches it past the walls (to its origin, or that moved 15 each way).
  for (size_t e = 0; e < s.entities.size(); e++) {
    const Q2Entity& m = s.entities[e];
    if (m.gone || (m.health <= 0 && !m.corpse) || static_cast<int>(e) == ignore_entity) continue;
    const sh::Vec3f mid = m.origin + (m.mins + m.maxs) * 0.5f;
    const float points = float(damage) - 0.5f * sh::length(mid - at);
    if (points <= 0) continue;
    const bool monster = monster_index(s, static_cast<int>(e)) >= 0;
    if (monster && !reaches(s, at, m.origin)) continue;
    map_damage(s, static_cast<int>(e), monster ? monster_hurt_by(attacker, from) : attacker,
               static_cast<int>(points), mid - at, true);
  }
  // The bodies left behind: thrown apart under −40.
  for (Q2Body& b : s.bodies) {
    if (!b.live) continue;
    const float points = float(damage) - 0.5f * sh::length(b.origin - at);
    if (points <= 0) continue;
    b.health -= points;
    if (b.health < kGibHealth) {
      b.live = false;
      gib(s, 0, b.origin,
          {b.origin + sh::Vec3f{-16, -16, -24},
           b.origin + sh::Vec3f{16, 16, -8},
           {},
           static_cast<int>(points),
           SqGibSet::corpse});
    }
  }
}

Q2Missile* new_missile(Q2Server& s) {
  for (Q2Missile& m : s.missiles)
    if (!m.live) return &m;
  return nullptr;  // every row in flight: the shot is lost
}

size_t missile_row(const Q2Server& s, const Q2Missile& m) {
  return fight_first_row(s) + size_t(&m - s.missiles);
}

// Which way missile `m`'s burst at `at` faces: off the wall just ahead of it, up when it went off
// by its clock, nowhere (0) on the body it hit (`ignore`, `ignore_entity`).
static sh::Vec3f burst_facing(const Q2Server& s, const Q2Missile& m, sh::Vec3f at, int ignore,
                              int ignore_entity) {
  constexpr float kAhead = 32;  // units past it its wall is looked for
  if (ignore >= 0 || ignore_entity >= 0) return {};
  sh::Vec3f way = m.velocity;
  if (sh::normalize(way) <= 0) return {0, 0, 1};
  const gc::Q2Trace t = map_trace(s, at, {}, {}, at + way * kAhead, kWorldMask);
  return t.fraction < 1 ? t.normal : sh::Vec3f{0, 0, 1};
}

// A missile explodes at `at`: its radius damage (the one it hit directly left out), the sound and
// the flash; the BFG's ball also strikes everything within 1000 it and its owner can both reach.
void explode(Q2Server& s, Q2Missile& m, sh::Vec3f at, int ignore, int ignore_entity) {
  m.live = false;
  if (m.owner >= 0) monster_noise(s, m.owner, at, true);  // a player's: monsters may hear it
  const RocketBlow blow(s, m);
  sound(s, int(missile_row(s, m)), at, grenade(m.kind) ? kGrenadeBoom : kBoom);
  const std::string told = sq_lent_told(s.lent, m.owner >= 0 ? m.weapon : -1, gc::ShotEnd::burst);
  if (!told.empty())
    effect(s, told.c_str(), at, burst_facing(s, m, at, ignore, ignore_entity));
  else if (m.kind == SqShot::plasma)  // drawn 0.02 s of its flight back
    effect(s, "te_plasma_explosion", at - m.velocity * 0.02f);
  else
    effect(s, m.kind == SqShot::bfg ? "te_bfg_bigexplosion" : "te_explosion", at);
  blast(s, at, m.owner, m.radius_damage, m.radius, ignore, m.weapon, m.kind == SqShot::bfg,
        ignore_entity, m.from);
  if (m.kind != SqShot::bfg || (s.worn_ours && m.owner >= 0)) return;  // ours only bursts
  const float strength = float(m.burst > 0 ? m.burst : m.damage);
  const sh::Vec3f from = m.owner >= 0 ? unpack(s.players[m.owner].move.origin) : at;
  for (size_t e = 0; e < s.entities.size(); e++) {  // the monsters it and its owner both see
    const Q2Entity& t = s.entities[e];
    if (t.gone || t.health <= 0 || monster_index(s, static_cast<int>(e)) < 0) continue;
    const float d = sh::length(t.origin - at);
    if (d > m.reach || !reaches(s, at, t.origin) || !reaches(s, from, t.origin)) continue;
    map_damage(s, static_cast<int>(e), monster_hurt_by(m.owner, m.from),
               static_cast<int>(strength * (1 - sh::root_of(d / m.reach))), t.origin - at, true);
  }
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (i == m.owner || !fightable(s, i)) continue;
    const float d = sh::length(unpack(s.players[i].move.origin) - at);
    if (d > m.reach || !can_damage(s, at, i)) continue;
    if (m.owner >= 0 && !can_damage(s, unpack(s.players[m.owner].move.origin), i)) continue;
    const float points = strength * (1 - sh::root_of(d / m.reach));
    const BlowHow how(s, kSqHowBurst);
    hurt(s, i, m.owner, unpack(s.players[i].move.origin) - at, static_cast<int>(points), 0, true,
         m.weapon);
  }
}

// A bullet or a pellet from `start` along the axes, spread `h` right and `v` up.

}  // namespace detail::q2_fight

}  // namespace shooters_edge::server
