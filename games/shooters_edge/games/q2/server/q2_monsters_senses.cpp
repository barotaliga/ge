// Quake II's monsters, how they find and reach a foe (q2_monsters.hpp states the rules): foes
// and their places, ranges and facing, liquids, the step move, falling, turning, going to a
// place, and noticing a player.
//
// ge:summary Quake II's monsters: foes, ranges, the step move, falls, turning, noticing a player
// ge:keywords q2 monsters find-target monster-step foe range sight in-dark notice
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server {

using namespace monster_ai;

namespace monster_ai {

int kind_of(const Q2Server& s, std::string_view classname) {
  const int lent = lent_kind_named(classname);
  return lent >= 0 ? lent : gc::roster::kind_named(classname, s.opt.pack);
}

bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }
int skill(const Q2Server& s) {
  return std::clamp(static_cast<int>(s.cvars.find("skill")->number), 0, 3);
}
double random01(Q2Server& s) { return ge::core::next(s.rng); }
float crandom(Q2Server& s) { return float(2 * (ge::core::next(s.rng) - 0.5)); }

sh::Vec3f unpack(const int32_t v[3]) {
  return {float(v[0]) * 0.125f, float(v[1]) * 0.125f, float(v[2]) * 0.125f};
}

void sound(Q2Server& s, int e, const char* sample, float reach) {
  if (sample == nullptr) return;
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = kEveryone;
  ev.ent = map_row(e);
  ev.level = 2;  // the voice
  ev.origin = s.entities[size_t(e)].origin;
  ev.values[0] = 255;
  ev.values[1] = reach;
  ev.text = sample;
  event(s, std::move(ev));
}

sh::Vec3f eye(const Q2Entity& e, const Kind& k) {
  return e.origin + sh::Vec3f{0, 0, k.eye > 0 ? k.eye : k.swims ? 10.0f : 25.0f};
}
sh::Vec3f player_eye(const Q2Player& p) {
  return unpack(p.move.origin) + sh::Vec3f{0, 0, p.view_height};
}
bool hunted(const Q2Server& s, int slot) {
  return slot >= 0 && slot < sh::kMaxClients && s.clients[slot].active &&
         !s.clients[slot].spectator && s.players[slot].alive;
}

// A player a monster may take up as its enemy by sight, by noise, by another's fight or by his
// trigger: hunted and not under `notarget` (q2_commands.hpp). A fight under way goes on.
bool targetable(const Q2Server& s, int slot) {
  if (!hunted(s, slot) || s.players[slot].notarget) return false;
  // Ground Zero's disguise: passed over, unless his shot gave him away this half second.
  return !s.players[slot].disguised || s.level_time < s.players[slot].violator_until;
}

// ---- Foes: a player's slot, or another monster as -2 - its entity (q2_server.hpp's `enemy`) ----

int foe_of_entity(int e) { return -2 - e; }
int foe_entity(int foe) { return foe <= -2 && foe > kFoeMissile ? -2 - foe : -1; }
const Q2Monster* foe_monster(const Q2Server& s, int foe) {
  const int e = foe_entity(foe);
  const int i = e >= 0 ? monster_index(s, e) : -1;
  return i >= 0 ? &s.monsters[size_t(i)] : nullptr;
}
// A foe still there to fight: a player hunted, or a monster alive.
bool foe_alive(const Q2Server& s, int foe) {
  if (foe >= 0) return hunted(s, foe);
  const Q2Monster* o = foe_monster(s, foe);
  if (o == nullptr && foe_missile(foe) >= 0) return gz_tesla_alive(s, foe_missile(foe));
  if (o == nullptr || o->dead) return o == nullptr && gz_anger_alive(s, foe_entity(foe));
  const Q2Entity& b = s.entities[size_t(o->entity)];
  return !b.gone && b.health > 0;
}
sh::Vec3f foe_at(const Q2Server& s, int foe) {
  if (foe >= 0) return unpack(s.players[foe].move.origin);
  const Q2Monster* o = foe_monster(s, foe);
  if (o == nullptr && foe_missile(foe) >= 0) return gz_tesla_at(s, foe_missile(foe), 0);
  return o != nullptr ? s.entities[size_t(o->entity)].origin : gz_anger_at(s, foe_entity(foe));
}
sh::Vec3f foe_velocity(const Q2Server& s, int foe) {
  if (foe >= 0) return unpack(s.players[foe].move.velocity);
  const Q2Monster* o = foe_monster(s, foe);
  return o != nullptr ? o->velocity : sh::Vec3f{};
}
sh::Vec3f foe_eye(const Q2Server& s, int foe) {
  if (foe >= 0) return player_eye(s.players[foe]);
  const Q2Monster* o = foe_monster(s, foe);
  if (o == nullptr && foe_missile(foe) >= 0) return gz_tesla_at(s, foe_missile(foe), 10);
  return o != nullptr ? eye(s.entities[size_t(o->entity)], monster_kind(o->kind))
                      : gz_anger_at(s, foe_entity(foe));
}
// The foe's box about its origin.
void foe_box(const Q2Server& s, int foe, sh::Vec3f& mins, sh::Vec3f& maxs) {
  if (foe >= 0) {
    mins = s.players[foe].mins;
    maxs = s.players[foe].maxs;
    return;
  }
  const Q2Monster* o = foe_monster(s, foe);
  if (o == nullptr && foe_missile(foe) >= 0) {  // a tesla: ±12 across, 0 to 20 high
    mins = {-12, -12, 0};
    maxs = {12, 12, 20};
    return;
  }
  if (o == nullptr) return gz_anger_box(s, foe_entity(foe), mins, maxs);
  mins = o != nullptr ? s.entities[size_t(o->entity)].mins : sh::Vec3f{};
  maxs = o != nullptr ? s.entities[size_t(o->entity)].maxs : sh::Vec3f{};
}

Range range_to(sh::Vec3f a, sh::Vec3f b) { return gc::q2_mind::range_of(sh::length(b - a)); }

sh::Vec3f forward_of(float yaw) { return sh::angle_vectors({0, yaw, 0}).forward; }

bool in_front(const Q2Entity& e, sh::Vec3f at) {
  sh::Vec3f to = at - e.origin;
  to.z = 0;
  if (sh::normalize(to) == 0) return true;
  const sh::Vec3f f = forward_of(e.angles.y);
  return gc::q2_mind::in_front(to.x, to.y, f.x, f.y);
}

float yaw_to(sh::Vec3f d) {
  constexpr double kDegrees = 180.0 / 3.14159265358979323846;
  if (d.x == 0 && d.y == 0) return 0;
  float y = static_cast<float>(ge::core::libm::atan2(double(d.y), double(d.x)) * kDegrees);
  return y < 0 ? y + 360 : y;
}

const Kind& kind(const Q2Monster& m) { return monster_kind(m.kind); }
bool named(const Q2Monster& m, std::string_view classname) {
  return kind(m).classname == classname;
}
Q2Entity& body(Q2Server& s, const Q2Monster& m) { return s.entities[size_t(m.entity)]; }

// Monster `m` thrown apart by a blow of `damage`: its pieces by its kind (q2_gibs.hpp).
void gib_monster(Q2Server& s, const Q2Monster& m, int damage) {
#if SE_BUILT_Q1
  if (quake_apart(s, m)) return;  // Quake's kinds: as Quake throws them
#endif
  const Q2Entity& e = s.entities[size_t(m.entity)];
  fight_gib(s, map_row(m.entity), e.origin,
            {e.origin + e.mins, e.origin + e.maxs, m.velocity, damage,
             ge::classic::q2_gibs::set_of(looks_like(monster_kind(m.kind)))});
}
bool afloat(const Kind& k) { return k.flies || k.swims; }

// Water (or slime or lava) at `p`.
bool wet(const Q2Server& s, sh::Vec3f p) { return (map_contents(s, p) & sh::kSqMaskWater) != 0; }
// The point 1 above the bottom of a box at `origin`.
sh::Vec3f foot(const Q2Entity& e, sh::Vec3f origin) {
  return origin + sh::Vec3f{0, 0, e.mins.z + 1};
}

// Monster `m`'s liquid where it stands: its level (1 above its feet, then 26 and 22 higher) and
// the liquid's kind.
void liquids_level(const Q2Server& s, Q2Monster& m) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  sh::Vec3f p = foot(e, e.origin);
  int level = 0;
  const int type = map_contents(s, p) & sh::kSqMaskWater;
  if (type != 0) {
    level = 1;
    p.z += 26;
    if ((map_contents(s, p) & sh::kSqMaskWater) != 0) {
      level = 2;
      p.z += 22;
      if ((map_contents(s, p) & sh::kSqMaskWater) != 0) level = 3;
    }
  }
  m.water_level = level;
  m.water_type = type;
}

// A box swept for monster `m` from `start` to `end`: the map, the movers, the other monsters and
// the players.
ge::classic::Q2Trace sweep(const Q2Server& s, const Q2Monster& m, sh::Vec3f start, sh::Vec3f end) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  ge::classic::Q2Trace t = map_trace(s, start, e.mins, e.maxs, end, kMonsterMask, m.entity);
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!hunted(s, i)) continue;
    const Q2Player& p = s.players[i];
    const sh::Vec3f at = unpack(p.move.origin);
    sh::Vec3f normal;
    const float f = sweep_box(start, end, e.mins, e.maxs, at + p.mins, at + p.maxs, normal);
    if (f >= 0 && f < t.fraction) {
      t.fraction = f;
      t.end = start + (end - start) * f;
      t.normal = normal;
      t.entity = i + 1;
    }
  }
  return t;
}

// A line from the monster's eye to the player's eye, through `mask`, reaches him.
bool reaches(const Q2Server& s, const Q2Monster& m, int foe, int32_t mask) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  ge::classic::Q2Trace t = map_trace(s, eye(e, kind(m)), {}, {}, foe_eye(s, foe), mask, m.entity);
  // A foe entity (a monster, an anger's wall): its own box is no wall.
  if (t.fraction < 1 && foe <= -2 && t.entity == map_row(foe_entity(foe))) return true;
  return t.fraction >= 1;
}

// Its floor under it, or, under a reversed gravity (Ground Zero's stalker on a ceiling), its
// ceiling above it.
bool on_floor(const Q2Server& s, const Q2Monster& m) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const float up = m.gravity < 0 ? -1.0f : 1.0f;
  const ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin - sh::Vec3f{0, 0, 0.25f * up});
  // One stuck in solid stands on nothing, though the floor under it stops the probe (hangar1's
  // infantry in their crates).
  return !t.start_solid && t.fraction < 1 && t.normal.z * up > 0.7f;
}

// A walker's step of `move` along the floor: up a step of 18 when blocked, never off a ledge
// higher than a step, never into water from dry land. A flier never flies into water; a swimmer
// never swims out of it. False when it could not go.
bool step(Q2Server& s, Q2Monster& m, sh::Vec3f move) {
  if (gz_bad_area_refuses(s, m, move)) return false;  // Ground Zero's tesla's ground
  Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
  const bool was_wet = wet(s, foot(e, e.origin));
  if (afloat(k) || m.swimming) {
    const ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin + move);
    if (t.start_solid || t.fraction < 1) return false;
    const bool will_be_wet = wet(s, foot(e, t.end));
    if (k.flies && !was_wet && will_be_wet) return false;
    if ((k.swims || m.swimming) && was_wet && !will_be_wet) return false;
    e.origin = t.end;
    return true;
  }
  move.z = 0;
  const float sky = m.gravity < 0 ? -1.0f : 1.0f;  // down is up on a ceiling
  const sh::Vec3f up{0, 0, kStepUp * sky};
  sh::Vec3f to;
  ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin + move);
  if (t.start_solid) return false;
  if (t.fraction >= 1) {
    to = t.end;
  } else {  // up a step, along, then down onto it
    const ge::classic::Q2Trace rise = sweep(s, m, e.origin, e.origin + up);
    const ge::classic::Q2Trace along = sweep(s, m, rise.end, rise.end + move);
    if (along.fraction < 1 || along.start_solid) return false;
    const ge::classic::Q2Trace down = sweep(s, m, along.end, along.end - up);
    if (down.fraction >= 1 || down.normal.z * sky <= 0.7f) return false;
    to = down.end;
  }
  if (m.on_ground) {  // never off a ledge
    const ge::classic::Q2Trace below = sweep(s, m, to, to - sh::Vec3f{0, 0, (kStepUp + 1) * sky});
    if (below.fraction >= 1) return false;
    to = below.fraction > 0 ? below.end : to;
  }
  if (!was_wet && wet(s, foot(e, to))) return false;
  e.origin = to;
  return true;
}

// The monster's fall under gravity (a walker off the floor, a leaper, a dead flier); a leaper's
// strike on what it meets fast.
void fall(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
  if (k.flies && !m.dead) {  // no gravity: a blow's push, worn off by friction (a third upright)
    if (m.velocity.x == 0 && m.velocity.y == 0 && m.velocity.z == 0) return;
    const auto wear = [](float speed, float friction) {
      const float drop = std::max(speed, 100.0f) * friction * kStep;
      return speed > 0 ? std::max(0.0f, speed - drop) / speed : 0.0f;
    };
    const float flat = sh::length(sh::Vec3f{m.velocity.x, m.velocity.y, 0});
    const float hs = wear(flat, 6), vs = wear(std::abs(m.velocity.z), 2);
    m.velocity = {m.velocity.x * hs, m.velocity.y * hs, m.velocity.z * vs};
    const ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin + m.velocity * kStep);
    e.origin = t.end;
    if (t.fraction < 1) m.velocity = {};
    return;
  }
  if (k.swims && !m.dead && m.water_level > 0 && m.velocity.z != 0) {
    // A swimmer still sinking from its spawn (below): no gravity in the water, its sink worn off
    // by the water, 100 a second at least, times its level (1 to 3) each 0.1 s.
    const float speed = std::abs(m.velocity.z);
    const float slower =
        std::max(0.0f, speed - kStep * std::max(speed, 100.0f) * static_cast<float>(m.water_level));
    m.velocity.z *= slower / speed;
    const ge::classic::Q2Trace t =
        sweep(s, m, e.origin, e.origin + sh::Vec3f{0, 0, m.velocity.z * kStep});
    if (t.all_solid) {
      m.velocity = {};
      return;
    }
    e.origin = t.end;
    if (t.fraction < 1) {
      m.velocity = {};
      m.on_ground = t.normal.z > 0.7f;
    }
    return;
  }
  if ((k.swims || m.swimming) && wet(s, foot(e, e.origin))) return;
  if (m.gravity == 0 && !m.dead && (k.good || k.turret)) {  // hung up, or riding a turret
    m.velocity = {};
    return;
  }
  const float sky = m.gravity < 0 ? -1.0f : 1.0f;  // a ceiling's walker falls up
  m.on_ground = m.velocity.z * sky <= 0 && on_floor(s, m);
  if (m.on_ground) {
    m.velocity = {};
    return;
  }
  q2_hold_speed(s, m.velocity);
  m.velocity.z -= static_cast<float>(s.cvars.find("sv_gravity")->number) * m.gravity * kStep;
  const ge::classic::Q2Trace t = sweep(s, m, e.origin, e.origin + m.velocity * kStep);
  // Caught in solid (a monster a trigger brings in where its box overlaps a wall: two of xswamp's
  // soldiers): it stays where it was put. Moved to the trace's end it sank through the floor, out
  // of every shot's reach, and a player hunting it waited over it for good.
  if (t.all_solid) {
    m.velocity = {};
    return;
  }
#if SE_BUILT_Q1
  if (q1_mind::runs(k.model)) {
    if (m.leaping && !m.struck && t.fraction < 1 && t.entity >= 1 && t.entity <= sh::kMaxClients)
      quake_lands_on(s, m, t.entity - 1);
  } else
#endif
      if (m.leaping && !m.struck && t.fraction < 1 && t.entity >= 1 &&
          t.entity <= sh::kMaxClients &&
          sh::length(m.velocity) > (lent_kind(m.kind) ? 200.0f : 400.0f)) {  // it lands on someone
    if (lent_kind(m.kind)) {
      m.struck = true;
      lent_lands(s, m, t.entity - 1);
      return;
    }
    const Attack& a = k.missile[0];
    const int dmg = a.damage + static_cast<int>(random01(s) * (a.damage_max - a.damage + 1));
    const FightBlowFrom by(s, m.entity);
    fight_hurt(s, t.entity - 1, -1, m.velocity, dmg, dmg, cause_of(m));
    m.struck = true;
  }
  e.origin = t.end;
  // One of Quake's leaps lodged against a player (its box in his, no step made: Quake's hound leaps
  // from 80): it drops off him as if landed, rather than hanging there for good. (Quake II's own
  // leapers keep their landing; the Reckoning's gekk can lodge the same way,
  // se-reckoning-monsters.)
  const bool lodged = m.leaping && (q1_mind::runs(k.model) || lent_kind(m.kind)) &&
                      t.fraction <= 0 && t.entity >= 1 && t.entity <= sh::kMaxClients;
  if ((t.fraction < 1 && t.normal.z * sky > 0.7f) || lodged) {
    m.on_ground = true;
    m.velocity = {};
    if (m.leaping) {  // down again: the thud, and free to attack
      m.leaping = false;
#if SE_BUILT_Q1
      if (q1_mind::runs(k.model)) {
        quake_landed(s, m);
        return;
      }
#endif
      m.busy_until = s.level_time + double(k.missile[0].recover);
      m.attack_finished = s.level_time;
    }
  }
}

// Turns toward the ideal yaw by the kind's turning speed.
void turn(Q2Entity& e, const Kind& k, float ideal) {
  const float most = k.yaw_speed > 0 ? k.yaw_speed : afloat(k) ? 10.0f : 20.0f;
  float d = ideal - e.angles.y;
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  d = std::clamp(d, -most, most);
  e.angles.y += d;
  if (e.angles.y < 0) e.angles.y += 360;
  if (e.angles.y >= 360) e.angles.y -= 360;
}

// Goes toward `goal` at `speed` a second, turning to it; around an obstacle by a side step.
void go_to(Q2Server& s, Q2Monster& m, sh::Vec3f goal, float speed) {
  Q2Entity& e = body(s, m);
  sh::Vec3f d = goal - e.origin;
  if (!afloat(kind(m)) && !m.swimming) d.z = 0;
  const float dist = sh::length(d);
  if (dist < 1) return;
  m.ideal_yaw = yaw_to(d);
  turn(e, kind(m), m.ideal_yaw);
  sh::Vec3f way = d * (1 / dist);
  const float len = std::min(speed * kStep, dist);
  if (step(s, m, way * len)) return;
  if (gz_ledge_jump(s, m)) return;    // Ground Zero's: down or up a ledge toward its enemy
  if (gz_base_blocked(s, m)) return;  // Ground Zero's parasite drains instead
  if (!afloat(kind(m)) && gz_plat_ride(s, m, way * len)) return;  // or brings a plat
  // Blocked: a step to one side, then the other.
  const sh::Vec3f side = sh::angle_vectors({0, m.ideal_yaw, 0}).right;
  const float sign = random01(s) < 0.5 ? 1.0f : -1.0f;
  if (!step(s, m, side * (len * sign))) step(s, m, side * (-len * sign));
}

// ---- Noticing ----

// The monster turns on `foe` (seen when `saw`).
void found(Q2Server& s, Q2Monster& m, int foe, bool saw) {
  if (kind(m).good && !named(m, "misc_actor")) return;  // a good guy hunts no one
  m.enemy = foe;
  if (foe >= 0 && foe < sh::kMaxClients) s.players[foe].disguised = false;  // seen through
  if (!m.lost_combat.empty()) q2_lost_combat(s, m);
  m.seen_at = s.level_time;
  m.last_sight = foe_at(s, foe);
  if (!m.hold) m.attack_finished = s.level_time + 1;  // a second before its first shot
  m.sound_target = false;
  m.lost = m.on_trail = false;
  m.trail_time = s.level_time;
  m.search_time = 0;
  lent_wakes(s, m, saw);
  if (saw) {
    s.sight_entity = m.entity;
    s.sight_frame = s.frame_number;
    if (lent_kind(m.kind)) return;  // its cry was its own
    const bool soldier_kind =
        kind(m).sight != nullptr && std::string_view(kind(m).sight) == "soldier/solsght1.wav";
    sound(s, m.entity, soldier_kind && random01(s) < 0.5 ? "soldier/solsrch1.wav" : kind(m).sight);
    // A soldier 500 or more off, above the easiest skill: half the time it fires on the run
    // (Ground Zero's rule in q2_gz_base_monsters.cpp).
    const float off = sh::length(foe_at(s, foe) - s.entities[size_t(m.entity)].origin);
    if (const int gz = gz_base_sight_run(s, m, off); gz >= 0) {
      if (gz == 1) m.run_shoot = 0;
    } else if (gc::q2_mind::runs_and_shoots(soldier_kind, skill(s), off, draw(s))) {
      kind(m).missile[0].fire == Fire::laser ? begin_attack(s, m, 2) : void(m.run_shoot = 0);
    }
  }
}

// Whether player `slot` stands in the dark: his light (150 times the brightest channel of the
// baked light on the floor under his eye) 5 or less, and no muzzle's flash on him (a shot in the
// last fifth of a second). A map with no lightmaps is lit.
bool in_dark(const Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  if (s.light == nullptr || s.map == nullptr || s.light->tris.empty()) return false;
  if (s.level_time < p.hostile_until - 0.8) return false;
  const sh::Vec3f eye = player_eye(p);
  const float at[3] = {eye.x, eye.y, eye.z};
  float rgb[3] = {1, 1, 1};
  if (!ge::bsp::light_below(*s.light, *s.map, at, rgb)) return false;
  return 150.0f * std::max({rgb[0], rgb[1], rgb[2]}) <= 5.0f;
}

// Whether monster `m` sees `foe` now. One of Quake's (classic remix's `cr_monsters q1`) by Quake's
// sight (q1_monster_mind.hpp): eye to eye, in front a cosine above 0.3 over the whole line.
bool sees(const Q2Server& s, const Q2Monster& m, int foe) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const sh::Vec3f at = foe_at(s, foe);
#if SE_BUILT_Q1
  if (q1_mind::runs(kind(m).model)) {
    q1_mind::Sighting look;
    look.range = q1_mind::range_of(sh::length(foe_eye(s, foe) - eye(e, kind(m))));
    look.clear = look.range != q1_mind::Range::far && reaches(s, m, foe, kOpaque);
    look.fired = foe >= 0 && s.level_time < s.players[foe].hostile_until;
    sh::Vec3f to = at - e.origin;
    look.ahead = sh::normalize(to) == 0 || sh::dot(to, forward_of(e.angles.y)) > q1_mind::kInFront;
    return q1_mind::sees(look);
  }
#endif
  gc::q2_mind::Sighting look;
  look.range = range_to(e.origin, at);
  if (look.range == Range::far) return false;  // (no line traced that far)
  look.clear = reaches(s, m, foe, kOpaque);
  if (!look.clear) return false;
  look.hunted = m.enemy == foe;
  look.fired = foe >= 0 && s.level_time < s.players[foe].hostile_until;
  look.ahead = in_front(e, at);
  return gc::q2_mind::sees(look);
}

void notice(Q2Server& s, Q2Monster& m) {
  if (kind(m).good) return;  // a good guy looks for no one (an actor is set on its foes)
  // 1. a monster that saw a player this frame or the last.
  if (!m.ambush && s.sight_entity >= 0 && s.sight_entity != m.entity &&
      s.sight_frame >= s.frame_number - 1) {
    const int other = monster_index(s, s.sight_entity);
    if (other >= 0) {
      const int slot = s.monsters[size_t(other)].enemy;
      if (targetable(s, slot) && slot != m.enemy) {
        found(s, m, slot, false);
        return;
      }
    }
  }
  // 2. a player's noise heard (hearable, through open doors; an ambusher must see where), within
  // 1000; 3. his shot's impact, by one with no enemy and no ambush. It goes to where it was.
  const Q2Entity& e = body(s, m);
  // One of Quake's hears nothing, nor does a lent one: its own rule knows of his shots.
  bool heard = q1_mind::runs(kind(m).model) || lent_kind(m.kind);
  for (int pass = 0; pass < 2 && !heard; pass++) {
    if (pass == 1 && !gc::q2_mind::hears_impact(m.ambush, m.enemy != -1)) break;
    for (int i = 0; i < sh::kMaxClients; i++) {
      if (!targetable(s, i)) continue;
      const Q2Player& p = s.players[i];
      if ((pass == 0 ? p.noise_frame : p.impact_frame) < s.frame_number - 1) continue;
      const sh::Vec3f at = pass == 0 ? p.noise_at : p.impact_at;
      if (m.ambush ? map_trace(s, eye(e, kind(m)), {}, {}, at, kOpaque, m.entity).fraction < 1
                   : !map_hears(s, e.origin, at))
        continue;
      if (sh::length(at - e.origin) > kHear || !map_areas_connected(s, e.origin, at)) continue;
      if (m.enemy == -1) {
        m.sound_target = true;
        m.sound_at = at;
        m.sound_time = s.level_time;
        m.ideal_yaw = yaw_to(at - e.origin);  // turned to the sound
        if (!m.hold) m.attack_finished = s.level_time + 1;
      }
      heard = true;
      break;
    }
  }
  // 4. the frame's player in turn, seen (not in the dark).
  const int slot = s.sight_client;
  if (lent_kind(m.kind)) {  // by its own game's rule
    if (targetable(s, slot) && lent_notices(s, m, slot)) found(s, m, slot, true);
    return;
  }
  if (targetable(s, slot) && sees(s, m, slot) &&
      (q1_mind::runs(kind(m).model) || !in_dark(s, slot)))
    found(s, m, slot, true);  // (Quake's see him in the dark too)
}

}  // namespace monster_ai

}  // namespace shooters_edge::server
