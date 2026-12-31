// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later): a laser's palette colours.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake II's other single-player entities at work (q2_targets.hpp states the rules; the numbers
// are the clean-room note's, porting/shooters-edge/q2-campaign.md): telefrags, things that break,
// falling objects and bombs, clocks, lasers, the breach, and every entity's use and damage.
//
// ge:summary Quake II's other entities: telefrags, blows, falls, clocks, lasers, uses, damage
// ge:keywords q2 laser-beam explosive-brush barrel telefrag target-clock breach target-use
// ge:skill shooter
// ge:test tests/shooters_edge_q2_targets_test.cpp
#include "shooters_edge/games/q2/server/q2_targets_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_targets;

void targets_kill_inside(Q2Server& s, const Q2Entity& e) {
  const sh::Vec3f lo = e.origin + e.mins, hi = e.origin + e.maxs;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!alive(s, i)) continue;
    const sh::Vec3f at = unpack(s.players[i].move.origin);
    if (overlap(at + s.players[i].mins, at + s.players[i].maxs, lo, hi))
      fight_hurt(s, i, -1, {}, 100000, 0, kSqByTelefrag, 3);
  }
  for (const Q2Monster& m : s.monsters) {
    const Q2Entity& b = s.entities[size_t(m.entity)];
    if (m.dead || b.gone || !b.box) continue;
    if (overlap(b.origin + b.mins, b.origin + b.maxs, lo, hi))
      monster_damage(s, m.entity, -1, 100000, {});
  }
}

void targets_telefrag(Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  const sh::Vec3f at = unpack(p.move.origin);
  const sh::Vec3f lo = at + p.mins, hi = at + p.maxs;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (i == slot || !alive(s, i)) continue;
    const sh::Vec3f o = unpack(s.players[i].move.origin);
    if (overlap(o + s.players[i].mins, o + s.players[i].maxs, lo, hi))
      fight_hurt(s, i, slot, {}, 100000, 0, kSqByTelefrag, 3);
  }
  for (const Q2Monster& m : s.monsters) {
    const Q2Entity& b = s.entities[size_t(m.entity)];
    if (m.dead || b.gone || !b.box) continue;
    if (overlap(b.origin + b.mins, b.origin + b.maxs, lo, hi))
      monster_damage(s, m.entity, slot, 100000, {});
  }
}

namespace detail::q2_targets {

// A thing that breaks: its blast, its targets, and it is gone.
// The body part a spawner can throw (misc_gib_arm, misc_gib_leg, misc_gib_head; q2_gibs.hpp's
// parts), or -1.
int gib_part(std::string_view classname) {
  if (classname == "misc_gib_arm") return 0;
  if (classname == "misc_gib_leg") return 1;
  if (classname == "misc_gib_head") return 2;
  return -1;
}

// A chunk model's place on the model list (added while the map spawns, before the player's,
// which stays last).
int chunk_model(Q2Server& s, int n) {
  const std::string name = "models/objects/debris" + std::to_string(n) + "/tris.md2";
  const auto found = std::find(s.models.begin(), s.models.end(), name);
  if (found == s.models.end()) {
    s.models.push_back(name);
    return static_cast<int>(s.models.size()) - 1;
  }
  return static_cast<int>(found - s.models.begin());
}

float rnd1(Q2Server& s) { return static_cast<float>(ge::core::range(s.rng, -1, 1)); }

// Barrel or explosive `i` goes off (`from`: where the blow came from, the chunks flying away from
// it; none when used). A barrel: its blast from its foot, 2 big chunks, its 4 corners and 8 small
// ones thrown by its `dmg`, the ground's explosion (in the air, the rocket's). An explosive: its
// blast from its middle, big chunks (mass / 100 from 100, up to 8) and small ones (mass / 25, up
// to 16) inside its middle half, its targets, the explosion when it does harm.
void blow(Q2Server& s, int i, int attacker, int cause, const sh::Vec3f* from) {
  Q2Entity& e = s.entities[size_t(i)];
  const bool barrel = kind_of(e) == kBarrel;
  const sh::Vec3f mid = centre(e), size = e.maxs - e.mins;
  e.gone = true;
  e.solid = false;
  e.box = false;
  if (barrel) {
    fight_blast(s, e.origin, attacker, e.dmg, float(e.dmg) + 40, cause);
    const float d = float(e.dmg) / 200;
    for (int k = 0; k < 2; k++)
      gibs_debris(s, chunk_model(s, 1),
                  mid + sh::Vec3f{rnd1(s) * size.x, rnd1(s) * size.y, rnd1(s) * size.z}, {},
                  1.5f * d);
    const sh::Vec3f lo = e.origin + e.mins;
    const sh::Vec3f corners[4] = {lo, lo + sh::Vec3f{size.x, 0, 0}, lo + sh::Vec3f{0, size.y, 0},
                                  lo + sh::Vec3f{size.x, size.y, 0}};
    for (const sh::Vec3f& c : corners) gibs_debris(s, chunk_model(s, 3), c, {}, 1.75f * d);
    const int small = 2 * e.dmg / 200;  // whole: the small chunks fly by an integer's speed
    for (int k = 0; k < 8; k++)
      gibs_debris(s, chunk_model(s, 2),
                  mid + sh::Vec3f{rnd1(s) * size.x, rnd1(s) * size.y, rnd1(s) * size.z}, {},
                  static_cast<float>(small));
    const ge::classic::Q2Trace t =
        map_trace(s, e.origin, e.mins, e.maxs, e.origin - sh::Vec3f{0, 0, 1}, kSolid, i);
    fight_effect(s, t.fraction < 1 ? "te_explosion2" : "te_explosion1", e.origin);
    map_use_targets(s, i, attacker);
    return;
  }
  if (e.dmg > 0) fight_blast(s, mid, attacker, e.dmg, float(e.dmg) + 40, cause);
  sh::Vec3f away{};
  if (from != nullptr) {
    away = mid - *from;
    sh::normalize(away);
    away = away * 150.0f;
  }
  const int mass = e.count;
  const sh::Vec3f quarter = size * 0.25f;
  const int big = mass >= 100 ? std::min(mass / 100, 8) : 0;
  for (int k = 0; k < big; k++)
    gibs_debris(s, chunk_model(s, 1),
                mid + sh::Vec3f{rnd1(s) * quarter.x, rnd1(s) * quarter.y, rnd1(s) * quarter.z},
                away, 1);
  for (int k = 0; k < std::min(mass / 25, 16); k++)
    gibs_debris(s, chunk_model(s, 2),
                mid + sh::Vec3f{rnd1(s) * quarter.x, rnd1(s) * quarter.y, rnd1(s) * quarter.z},
                away, 2);
  map_use_targets(s, i, attacker);
  if (e.dmg > 0) fight_effect(s, "te_explosion1", mid);
}

// The first living player whose box `lo`..`hi` overlaps, or -1.
int player_in(const Q2Server& s, sh::Vec3f lo, sh::Vec3f hi) {
  for (int p = 0; p < sh::kMaxClients; p++) {
    if (!alive(s, p)) continue;
    const sh::Vec3f at = unpack(s.players[p].move.origin);
    if (overlap(at + s.players[p].mins, at + s.players[p].maxs, lo, hi)) return p;
  }
  return -1;
}

float gravity(const Q2Server& s) { return static_cast<float>(s.cvars.find("sv_gravity")->number); }

// A falling object's frame: straight down under gravity until something holds it up; landing on
// a player or a monster from above deals its `dmg` (a crush).
void fall_object(Q2Server& s, int i) {
  Q2Entity& e = s.entities[size_t(i)];
  e.now_speed += gravity(s) * kStep;  // its fall speed (units/s, down)
  const sh::Vec3f to = e.origin - sh::Vec3f{0, 0, e.now_speed * kStep};
  const ge::classic::Q2Trace t =
      map_trace(s, e.origin, e.mins, e.maxs, to, kSolid | sh::kSqMonster, i);
  const int p = player_in(s, t.end + e.mins, t.end + e.maxs);
  // A landing after a fall of more than a frame; a settle of a few units is no blow.
  const bool falling = e.count > 1;
  if (p < 0) {
    e.origin = t.end;
  } else {  // down onto the player's head, the trace's own hair of air between the two
    // Touching it exactly, the player starts inside the brush and never walks out from under it.
    constexpr float kAir = 1.0f / 32;
    const float head = float(s.players[p].move.origin[2]) * 0.125f + s.players[p].maxs.z + kAir;
    e.origin.z = std::clamp(head - e.mins.z, t.end.z, e.origin.z);
  }
  if (t.fraction >= 1 && p < 0) {
    e.count++;
    return;
  }
  if (falling && p >= 0) {
    fight_hurt(s, p, -1, {0, 0, -1}, e.dmg, 1, kSqByCrush);
  } else if (falling && t.normal.z > 0.7f && t.entity > 0) {
    const int hit = map_entity_of_row(s, t.entity);
    if (hit >= 0 && monster_index(s, hit) >= 0) monster_damage(s, hit, -1, e.dmg, {0, 0, -1});
  }
  e.count = 0;  // at rest on what holds it
  e.now_speed = 0;
  e.until = s.level_time + kStep;  // rests, and falls again if what held it goes
}

// A bomb's frame: thrown on, falling, its nose down over its first second and rolling; anything
// it touches sets it off.
void fly_bomb(Q2Server& s, int i) {
  Q2Entity& e = s.entities[size_t(i)];
  q2_hold_speed(s, e.velocity);
  e.velocity.z -= gravity(s) * kStep;
  const float since = static_cast<float>(s.level_time - e.tick_at);
  e.angles.x = std::min(since, 1.0f) * 90;
  e.angles.z += 10;
  const sh::Vec3f to = e.origin + e.velocity * kStep;
  const ge::classic::Q2Trace t =
      map_trace(s, e.origin, e.mins, e.maxs, to, kSolid | sh::kSqMonster, i);
  e.origin = t.end;
  if (t.fraction >= 1 && player_in(s, e.origin + e.mins, e.origin + e.maxs) < 0) return;
  e.on = false;
  e.gone = true;
  map_use_targets(s, i, e.activator);
  fight_blast(s, e.origin, e.activator, e.dmg, float(e.dmg) + 40, kSqByExplosion);
  fight_effect(s, "te_explosion2", e.origin);  // the grenade-look blast
}

// An angle brought into -180..180.
float wrap180(float a) {
  while (a > 180) a -= 360;
  while (a < -180) a += 360;
  return a;
}

// A breach's frame: once set up (its muzzle's place taken 0.1 s in), it turns toward the angles
// its driver asks for (`open`), at most `speed` degrees a second on each axis, its base with it;
// with its driver dead it levels.
// A clock's count set back: up from 0 to `count`, or down from `count` to 0 (its value in
// `state`); no one has started it.
void clock_reset(Q2Entity& e) {
  e.state = (e.spawnflags & 2) != 0 ? e.count : 0;
  e.activator = -1;
}

// A number right-aligned in two places with spaces ("5" " 5", "42", "3600").
std::string two(int v) {
  std::string t = std::to_string(v);
  if (t.size() < 2) t.insert(0, 2 - t.size(), ' ');
  return t;
}

// The text a clock shows for `seconds` in `style` (0 the seconds, 1 minutes:seconds, 2
// hours:minutes:seconds): each field two places with spaces, the tens of the later fields filled
// with a '0' at their fixed places (3, and 6), which a field grown wider pushes aside.
std::string clock_text(int seconds, int style) {
  std::string t;
  if (style == 0) return two(seconds);
  if (style == 1) {
    t = two(seconds / 60) + ":" + two(seconds % 60);
  } else if (style == 2) {
    t = two(seconds / 3600) + ":" + two(seconds / 60 % 60) + ":" + two(seconds % 60);
    if (t.size() > 6 && t[6] == ' ') t[6] = '0';
  } else {
    return {};
  }
  if (t.size() > 3 && t[3] == ' ') t[3] = '0';
  return t;
}

// Clock `i`'s second: its text onto its target_string (found the first time; none, and it is
// dead), its count stepped; past the end its pathtarget fires (after its `delay`), then it stops,
// or with MULTI_USE (8) starts over (waiting for a use again when it starts off, 4). A clock that
// neither counts up (1) nor down (2) shows the time of day, the level's own clock from midnight
// (the same in every replay of the level).
void clock_think(Q2Server& s, int i) {
  Q2Entity& e = s.entities[size_t(i)];
  e.tick_at = 0;
  if (e.aim < 0) {
    for (size_t t = 0; t < s.entities.size() && e.aim < 0; t++)
      if (s.entities[t].targetname == e.target) e.aim = static_cast<int>(t);
    if (e.aim < 0) {  // silently stopped
      e.on = false;
      return;
    }
  }
  const bool up = (e.spawnflags & 1) != 0, down = (e.spawnflags & 2) != 0;
  std::string text;
  if (up || down) {
    text = clock_text(e.state, e.frame);
    e.state += up ? 1 : -1;
  } else {
    text = clock_text(static_cast<int>(s.level_time) % 86400, 2);
  }
  if (!text.empty()) e.message = text;  // its own text (another style keeps the last)
  s.entities[size_t(e.aim)].message = e.message;
  targets_use(s, e.aim, e.activator);
  if ((up && e.state > e.count) || (down && e.state < 0)) {
    if (!e.pathtarget.empty()) {  // its path target's, nothing printed
      const std::string target = e.target, text_was = e.message;
      e.target = e.pathtarget;
      e.message.clear();
      // A clock that started itself has no user at all to hand on.
      map_use_targets(s, i, (e.spawnflags & 4) != 0 ? e.activator : kNoActivator);
      s.entities[size_t(i)].target = target;
      s.entities[size_t(i)].message = text_was;
    }
    Q2Entity& c = s.entities[size_t(i)];
    if ((c.spawnflags & 8) == 0) {
      c.on = false;
      return;
    }
    clock_reset(c);
    if ((c.spawnflags & 4) != 0) {
      c.on = false;
      return;
    }
  }
  s.entities[size_t(i)].tick_at = s.level_time + 1;
}

// THE LASERS' COLOURS, the game's own: the spawn flag that picks each (red, green, blue, yellow,
// orange) and its four palette indices, low byte first.
struct LaserColour {
  int flag;
  uint32_t shades;
};
constexpr LaserColour kLaserColours[] = {
    {2, 0xF2F2F0F0u}, {4, 0xD0D1D2D3u}, {8, 0xF3F3F1F1u}, {16, 0xDCDDDEDFu}, {32, 0xE0E1E2E3u}};

// A laser's colour by its spawn flags (the first of red, green, blue, yellow, orange): four
// palette indices, low byte first, one of which a viewer draws each frame; 0 with none.
uint32_t laser_colour(int spawnflags) {
  for (const LaserColour& c : kLaserColours)
    if ((spawnflags & c.flag) != 0) return c.shades;
  return 0;
}

// Laser `i`'s tenth while on: its line from its origin 2048 units toward its aim's centre (or
// along its angle), burning what is on it; sparks where it lands when it was just turned on (8)
// or its aim moved (4), in the low byte's colour along the face's normal.
void laser_think(Q2Server& s, int i) {
  Q2Entity& e = s.entities[size_t(i)];
  const int count = e.state != 0 ? 8 : 4;
  if (e.aim >= 0) {
    sh::Vec3f d = centre(s.entities[size_t(e.aim)]) - e.origin;
    sh::normalize(d);
    if (d.x != e.dir.x || d.y != e.dir.y || d.z != e.dir.z) e.state = 1;
    e.dir = d;
  }
  const LaserEnd end = fight_laser(s, e.origin, e.origin + e.dir * 2048.0f, e.dmg, e.activator, i);
  e.dest = end.at;
  if (e.state == 0) return;
  e.state = 0;
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = kEveryone;
  ev.origin = end.at;
  ev.values[0] = end.normal.x;
  ev.values[1] = end.normal.y;
  ev.values[2] = end.normal.z;
  ev.values[3] = static_cast<float>(count);
  ev.level = e.count & 0xff;
  ev.text = "te_laser_sparks";
  event(s, std::move(ev));
}

void turn_breach(Q2Server& s, int i) {
  Q2Entity& e = s.entities[size_t(i)];
  if (e.until > 0 && s.level_time + 0.001 >= e.until) {  // the muzzle, from its marker
    e.until = 0;
    e.aim = -1;
    for (size_t t = 0; t < s.entities.size(); t++)
      if (!e.target.empty() && s.entities[t].targetname == e.target) e.aim = static_cast<int>(t);
    if (e.aim < 0) {
      if (e.target.empty())
        s.console.push_back(e.classname + " at " + q2_pos(e.origin) + " needs a target");
      else
        q2_pick_missing(s, e.target);
    } else {
      Q2Entity& mark = s.entities[size_t(e.aim)];
      const sh::Vec3f off = mark.origin - e.origin;
      const auto ax = sh::angle_vectors(e.angles);
      e.closed = {sh::dot(off, ax.forward), sh::dot(off, ax.right), sh::dot(off, ax.up)};
      mark.gone = true;
    }
  }
  if (e.count >= 0) {  // its driver's death levels the gun
    const int m = monster_index(s, e.count);
    if (m < 0 || s.monsters[size_t(m)].dead) e.open.x = 0;
  }
  const float step = e.speed * kStep;
  sh::Vec3f turn{std::clamp(wrap180(e.open.x - e.angles.x), -step, step),
                 std::clamp(wrap180(e.open.y - e.angles.y), -step, step), 0};
  e.avelocity = turn * (1 / kStep);
  for (Q2Entity& b : s.entities)
    if (kind_of(b) == kTurretBase && !e.team.empty() && b.team == e.team)
      b.avelocity = {0, e.avelocity.y, 0};
}

}  // namespace detail::q2_targets

bool targets_use(Q2Server& s, int i, int activator) {
  if (reckoning_use(s, i, activator) || gz_brain_use(s, i, activator) || gz_gravity_use(s, i))
    return true;
  Q2Entity& e = s.entities[size_t(i)];
  const Kind k = kind_of(e);
  if (k == kNone) return false;
  if (e.gone && k != kExplosive) return true;
  switch (k) {
    case kKey: {
      if (!alive(s, activator)) return true;
      Q2Player& p = s.players[activator];
      if (p.body.counts[e.needs] <= 0) {
        if (s.level_time + 0.001 < e.touched_at + 5) return true;
        e.touched_at = s.level_time;
        centre_to(s, activator, std::string("You need the ") + kSqItems[e.needs].pickup);
        sound_at(s, i, unpack(p.move.origin), "misc/keytry.wav");
        return true;
      }
      sound_at(s, i, e.origin, "misc/keyuse.wav");
      if (coop(s) && std::string_view(kSqItems[e.needs].classname) == "key_power_cube") {
        int bit = 0;  // the lowest cube he holds: everyone holding that one gives it up
        while (bit < 8 && (p.body.cubes & (1 << bit)) == 0) bit++;
        for (Q2Player& o : s.players)
          if ((o.body.cubes & (1 << bit)) != 0) {
            o.body.counts[e.needs]--;
            o.body.cubes &= ~(1 << bit);
          }
      } else if (coop(s)) {
        for (Q2Player& o : s.players) o.body.counts[e.needs] = 0;
      } else {
        p.body.counts[e.needs]--;
      }
      map_use_targets(s, i, activator);
      e.gone = true;
      return true;
    }
    case kCounter:
      if (e.count <= 0) return true;
      e.count--;
      if (e.count > 0) {
        if ((e.spawnflags & 1) == 0) {
          centre_to(s, activator, std::to_string(e.count) + " more to go...");
          if (alive(s, activator))
            sound_at(s, i, unpack(s.players[activator].move.origin), "misc/talk1.wav");
        }
        return true;
      }
      if ((e.spawnflags & 1) == 0) {
        centre_to(s, activator, "Sequence completed!");
        if (alive(s, activator))
          sound_at(s, i, unpack(s.players[activator].move.origin), "misc/talk1.wav");
      }
      map_use_targets(s, i, activator);
      e.gone = true;
      return true;
    case kKillbox:
      targets_kill_inside(s, e);
      return true;
    case kSplash: {
      const sh::Vec3f at = e.origin;
      static const char* const kSplashes[] = {
          "te_splash",       "te_splash_sparks", "te_splash_water", "te_splash_mud",
          "te_splash_slime", "te_splash_lava",   "te_splash_blood"};
      NetEvent ev;  // `count` specks along its angle
      ev.kind = EventKind::point_effect;
      ev.to = kEveryone;
      ev.origin = at;
      const sh::Vec3f along = way_of(e);
      ev.values[0] = along.x;
      ev.values[1] = along.y;
      ev.values[2] = along.z;
      ev.values[3] = static_cast<float>(std::clamp(e.count, 1, 255));
      ev.text = kSplashes[std::clamp(e.sounds, 0, 6)];
      event(s, std::move(ev));
      if (e.dmg > 0) fight_blast(s, at, activator, e.dmg, float(e.dmg) + 40, kSqByExplosion);
      return true;
    }
    case kBlaster:
      sound_at(s, i, e.origin, "weapons/laser2.wav");
      fight_monster_launch(s, i, SqShot::bolt, e.origin, way_of(e), e.dmg, e.speed,
                           int(SqWeapon::hyperblaster));
      return true;
    case kShake:
      e.until = s.level_time + double(e.count);
      e.tick_at = s.level_time + kStep;
      e.touched_at = -100;  // the rumble's last play
      return true;
    case kTempEntity:
      if (const std::string name = q2_temp_entity_name(e.sounds); !name.empty())
        fight_effect(s, name.c_str(), e.origin);
      return true;
    case kExplosive:
      if (e.hidden) {  // it appears, killing what stands in its place, and can now be shot
        e.hidden = false;
        e.gone = false;
        e.solid = true;
        targets_kill_inside(s, e);
        return true;
      }
      if (e.gone) return true;
      blow(s, i, activator, kSqByExplosion);
      return true;
    case kLaser:
      e.on = !e.on;
      e.activator = activator;
      if (e.on) {  // sparks where it first lands, and it burns at once
        e.state = 1;
        if (e.until <= 0) laser_think(s, i);
      }
      return true;
    case kMalLaser:  // on: its first pulse `wait` + `delay` on
      e.on = !e.on;
      e.activator = activator;
      e.tick_at = e.on ? s.level_time + double(e.wait + e.delay) : 0;
      return true;
    case kLightRamp:
      if (e.aim < 0) e.aim = q2_ramp_light(s, i);  // its light, found at the first use
      if (e.aim < 0) return true;
      e.until = s.level_time;  // the ramp starts now
      e.tick_at = s.level_time;
      e.activator = activator;
      return true;
    case kConveyor:
      e.on = !e.on;
      if ((e.spawnflags & 2) == 0) e.speed = 0;  // without the toggle flag, forgotten after once
      return true;
    case kClock:
      // Started by itself, running, or used once already without MULTI_USE (8): no use.
      if ((e.spawnflags & 4) == 0 || e.on || (e.spawnflags & 0x10000) != 0) return true;
      e.on = true;
      e.activator = activator;
      if ((e.spawnflags & 8) == 0) e.spawnflags |= 0x10000;
      clock_think(s, i);  // its first text at once
      return true;
    case kString: {
      for (Q2Entity& c : s.entities) {
        if (kind_of(c) != kCharacter || c.team != e.team || c.count <= 0) continue;
        const size_t at = size_t(c.count - 1);
        const char ch = at < e.message.size() ? e.message[at] : ' ';
        c.frame = ch >= '0' && ch <= '9' ? ch - '0' : ch == '-' ? 10 : ch == ':' ? 11 : 12;
      }
      return true;
    }
    case kFigure:
      if (e.classname == "misc_blackhole") e.gone = true;
      if (e.classname == "misc_satellite_dish") e.state = static_cast<int>(s.frame_number);
      return true;
    case kObject:
      if (!e.hidden) return true;
      e.hidden = false;
      e.solid = true;
      targets_kill_inside(s, e);
      e.until = s.level_time;  // and it falls
      return true;
    case kSpawner: {
      // With a speed, what it makes is thrown along its angles (its pitch, -1 up, -2 down) and
      // faces yaw 0; without, it faces the spawner's way and keeps still.
      const sh::Vec3f velocity = e.speed != 0 ? way_of(e) * e.speed : sh::Vec3f{};
      const sh::Vec3f facing = e.speed != 0 ? sh::Vec3f{} : e.angles;
      if (const int part = gib_part(e.target); part >= 0) {
        gibs_part(s, part, e.origin, facing, velocity);
        return true;
      }
      if (monster_class(e.target, s.opt.pack)) {
        if (!monster_bring_spare(s, -2 - i, e.origin, facing, velocity, activator))
          s.console.push_back("A spawner of '" + e.target + "' has made all " +
                              std::to_string(kSpares) + " it can.");
        return true;
      }
      if (sq_item(e.target, s.things) >= 0) fight_place_at(s, e.origin, e.target, velocity);
      return true;
    }
    case kBomb: {
      if (!e.hidden || e.on) return true;
      e.hidden = false;
      e.on = true;  // falling
      e.activator = activator;
      e.angles = {};
      for (const Q2Entity& v : s.entities)
        if (v.classname == "misc_viper") {
          e.velocity = v.velocity;
          break;
        }
      e.tick_at = s.level_time;  // its fall began
      return true;
    }
    default:
      return true;
  }
}

bool targets_damage(Q2Server& s, int i, int attacker, int damage) {
  if (reckoning_damage(s, i, damage) || gz_decoy_damage(s, i, attacker, damage)) return true;
  Q2Entity& e = s.entities[size_t(i)];
  const Kind k = kind_of(e);
  if (e.gone || damage <= 0) return false;
  switch (k) {
    case kExplosive:  // shootable unless only named (then a use blows it)
      if (e.hidden || ((e.spawnflags & (1 | kGzWoken)) == 0 && !e.targetname.empty())) return false;
      e.health -= damage;
      if (e.health <= 0) {  // its chunks fly away from who broke it
        const bool player = attacker >= 0 && attacker < sh::kMaxClients;
        const sh::Vec3f from = player ? unpack(s.players[attacker].move.origin) : sh::Vec3f{};
        blow(s, i, attacker, kSqByExplosion, player ? &from : nullptr);
      }
      return true;
    case kBarrel:
      if (e.health <= 0) return true;  // already lit
      e.health -= damage;
      if (e.health <= 0) {
        e.tick_at = s.level_time + 0.2;
        e.activator = attacker;
      }
      return true;
    case kDeadSoldier:
      e.health -= damage;
      if (e.health <= -80) {
        e.gone = true;
        e.box = false;
        fight_gib(s, map_row(i), e.origin,
                  {e.origin + sh::Vec3f{-16, -16, 0},
                   e.origin + sh::Vec3f{16, 16, 16},
                   {},
                   damage,
                   SqGibSet::corpse});
      }
      return true;
    default:
      return false;
  }
}

}  // namespace shooters_edge::server
