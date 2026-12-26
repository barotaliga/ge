// Quake II's other single-player entities (q2_targets.hpp states the rules; the numbers are
// the clean-room note's, porting/shooters-edge/q2-campaign.md): each one spawned, the frame, a
// monster's touch, turrets and the rows sent. The things at work are in q2_targets_things.cpp.
//
// ge:summary Quake II's other entities: spawned, the frame, turrets and the world's rows
// ge:keywords q2 trigger-key earthquake-shake light-ramp target-spawn turret
// ge:skill shooter
// ge:test tests/shooters_edge_q2_targets_test.cpp
#include "shooters_edge/q2/server/q2_targets_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_targets;

bool targets_spawn(Q2Server& s, int i) {
  if (reckoning_spawn(s, i) || gz_brain_spawn(s, i) || gz_hint_spawn(s, i) ||
      gz_thing_spawn(s, i) || ctf_banner_spawn(s, i))
    return true;
  Q2Entity& e = s.entities[size_t(i)];
  const Kind k = kind_of(e);
  if (k == kNone) return false;
  if (e.model.size() > 1 && e.model[0] == '*' && e.modelindex > 0 &&
      size_t(e.modelindex) < s.map->models.size()) {
    const ge::brush::Model& m = s.map->models[size_t(e.modelindex)];
    e.mins = sh::Vec3f{m.mins[0], m.mins[1], m.mins[2]};
    e.maxs = sh::Vec3f{m.maxs[0], m.maxs[1], m.maxs[2]};
  }
  e.message = map_text(key(s, e, "message"));
  e.killtarget = key(s, e, "killtarget");  // a counter or a relay removes what it names
  e.dmg = static_cast<int>(number(s, e, "dmg", 0));
  e.speed = number(s, e, "speed", 0);
  e.delay = number(s, e, "delay", 0);
  e.health = static_cast<int>(number(s, e, "health", 0));
  e.count = static_cast<int>(number(s, e, "count", 0));
  e.sounds = static_cast<int>(number(s, e, "sounds", 0));  // a splash's colour
  e.team = key(s, e, "team");
  switch (k) {
    case kClock: {
      const int flags = e.spawnflags;
      if (e.target.empty() || ((flags & 2) != 0 && e.count == 0)) {
        s.console.push_back(e.classname +
                            (e.target.empty() ? " with no target at " : " with no count at ") +
                            q2_pos(e.origin));
        e.gone = true;
        return true;
      }
      if ((flags & 1) != 0 && e.count == 0) e.count = 3600;
      e.frame = static_cast<int>(number(s, e, "style", 0));  // the text's style
      e.pathtarget = key(s, e, "pathtarget");
      e.message.clear();  // its own text is shown, never the map's
      clock_reset(e);
      e.aim = -1;
      if ((flags & 4) == 0) {  // it starts itself a second in
        e.on = true;
        e.tick_at = s.level_time + 1;
      }
      return true;
    }
    case kKey:
      e.needs = sq_item(key(s, e, "item"), s.opt.pack);
      if (e.needs < 0 || e.target.empty()) e.gone = true;  // said at load (q2_lines.cpp)
      add_sound(s, "misc/keytry.wav");
      add_sound(s, "misc/keyuse.wav");
      e.touched_at = -100;
      return true;
    case kCounter:
      if (e.count == 0) e.count = 2;
      return true;
    case kMonsterJump:
      if (e.speed == 0) e.speed = 200;
      e.random = number(s, e, "height", 200);
      if (e.angles.y == 0) e.angles.y = 360;
      return true;
    case kGravity:
      if (key(s, e, "gravity").empty()) e.gone = true;  // said at load (q2_lines.cpp)
      e.random = static_cast<float>(std::atoi(key(s, e, "gravity").c_str()));  // whole numbers
      gz_gravity_spawn(s, e);  // Ground Zero's: a fraction, and its flags
      return true;
    case kTempEntity:
      e.sounds = static_cast<int>(number(s, e, "style", 0));  // which effect
      return true;
    case kKillbox:
    case kString:
      return true;
    case kSplash:
      if (e.count == 0) e.count = 32;
      return true;
    case kBlaster:
      if (e.dmg == 0) e.dmg = 15;
      if (e.speed == 0) e.speed = 1000;
      add_sound(s, "weapons/laser2.wav");
      return true;
    case kShake:
      if (e.speed == 0) e.speed = 200;
      if (e.count == 0) e.count = 5;
      add_sound(s, kShakeSound);
      return true;
    case kExplosive:
      if (deathmatch(s)) {
        e.gone = true;
        return true;
      }
      if (e.health == 0) e.health = 100;
      e.count = static_cast<int>(number(s, e, "mass", 75));
      chunk_model(s, 1);
      chunk_model(s, 2);
      e.solid = (e.spawnflags & 1) == 0;  // flag 1: hidden until a use
      e.hidden = !e.solid;
      return true;
    case kBarrel: {
      if (deathmatch(s)) {
        e.gone = true;
        return true;
      }
      add_model(s, e, kBarrelModel);
      for (int n = 1; n <= 3; n++) chunk_model(s, n);
      e.mins = {-16, -16, 0};
      e.maxs = {16, 16, 40};
      e.box = true;
      if (e.health == 0) e.health = 10;
      if (e.dmg == 0) e.dmg = 150;
      e.count = static_cast<int>(number(s, e, "mass", 400));
      const ge::classic::Q2Trace t = map_trace(s, e.origin + sh::Vec3f{0, 0, 1}, e.mins, e.maxs,
                                               e.origin - sh::Vec3f{0, 0, 128}, kSolid, i);
      if (!t.start_solid) e.origin = t.end;
      return true;
    }
    case kLaser:
      e.until = s.level_time + 1;  // it sets itself up a second in
      e.on = false;
      if (e.dmg == 0) e.dmg = 1;
      e.mins = {-8, -8, -8};
      e.maxs = {8, 8, 8};
      e.frame = (e.spawnflags & 64) != 0 ? 16 : 4;  // the beam's width
      e.count = static_cast<int>(laser_colour(e.spawnflags));
      return true;
    case kMalLaser:  // aimed by its angles alone, set up at once; burns `dmg` (5) a pulse
      e.on = false;
      if (e.dmg == 0) e.dmg = 5;
      e.wait = number(s, e, "wait", 0.1f);
      e.delay = number(s, e, "delay", 0.1f);
      e.mins = {-8, -8, -8};
      e.maxs = {8, 8, 8};
      e.frame = (e.spawnflags & 64) != 0 ? 16 : 4;
      e.count = static_cast<int>(laser_colour(e.spawnflags));
      e.dir = way_of(e);
      if ((e.spawnflags & 1) != 0) {
        e.on = true;
        e.tick_at = s.level_time + double(e.wait + e.delay);
      }
      return true;
    case kLightRamp:
      if (deathmatch(s)) {
        e.gone = true;
        return true;
      }
      if (e.message.size() != 2 || e.message[0] < 'a' || e.message[0] > 'z' || e.message[1] < 'a' ||
          e.message[1] > 'z' || e.message[0] == e.message[1] || e.speed <= 0)
        e.gone = true;  // said at load (q2_lines.cpp)
      return true;
    case kConveyor:
      e.solid = true;
      if (e.speed == 0) e.speed = 100;
      e.on = (e.spawnflags & 1) != 0;
      return true;
    case kDeadSoldier: {
      if (deathmatch(s)) {
        e.gone = true;
        return true;
      }
      add_model(s, e, kBodyModel);
      e.mins = {-16, -16, 0};
      e.maxs = {16, 16, 16};
      e.box = true;
      const int f = e.spawnflags;
      e.frame = (f & 2) != 0    ? 1
                : (f & 4) != 0  ? 2
                : (f & 8) != 0  ? 3
                : (f & 16) != 0 ? 4
                : (f & 32) != 0 ? 5
                                : 0;
      return true;
    }
    case kFigure: {
      const Figure* fig = figure_of(e.classname);
      add_model(s, e, fig->model);
      e.mins = fig->mins;
      e.maxs = fig->maxs;
      e.box = fig->solid;
      e.frame = fig->first;
      if (e.classname == "misc_banner") e.state = static_cast<int>(ge::core::next(s.rng) * 16) % 16;
      if (e.classname == "misc_satellite_dish") e.state = -1;  // still until used
      if (e.classname == "viewthing") e.state = -4 - static_cast<int>(s.frame_number);
      return true;
    }
    case kGibPart:  // a body part placed on the map: it falls when the level starts
      gibs_part_model(s, gib_part(e.classname));
      return true;
    case kCharacter:
      e.solid = true;
      e.frame = 12;  // blank
      return true;
    case kObject:  // its box is its brush: a smaller one sinks into what it lands on, and a player
                   // it lands on is then inside it; with any flag, hidden until a use
      if (key(s, e, "dmg").empty()) e.dmg = 100;
      if (e.spawnflags == 0) {
        e.solid = true;
        e.until = s.level_time + 0.2;  // then it falls when nothing holds it
      } else {
        e.hidden = true;
      }
      return true;
    case kSpawner: {
      const std::string made = e.target;
      if (monster_class(made,
                        s.opt.pack)) {  // its monsters wait unseen, each a map entity of its own
        if (deathmatch(s)) return true;
        Q2Entity spare;
        spare.classname = made;
        spare.origin = e.origin;
        spare.angles = e.angles;
        spare.block = -2 - i;
        for (int n = 0; n < kSpares; n++) s.entities.push_back(spare);  // `e` may move
        return true;
      }
      if (gib_part(made) >= 0) {
        gibs_part_model(s, gib_part(made));
        return true;
      }
      return true;  // a class it cannot make: it makes nothing
    }
    case kBomb:
      add_model(s, e, kBombModel);
      e.hidden = true;
      e.mins = {-8, -8, -8};
      e.maxs = {8, 8, 8};
      if (e.dmg == 0) e.dmg = 1000;
      return true;
    case kBreach: {  // a gun that turns in pitch and yaw; 0 in a limit means its default
      e.solid = true;
      if (e.speed == 0) e.speed = 50;
      if (e.dmg == 0) e.dmg = 10;
      const float minpitch = number(s, e, "minpitch", 0), maxpitch = number(s, e, "maxpitch", 0);
      const float maxyaw = number(s, e, "maxyaw", 0);
      e.lip = minpitch == 0 ? -30 : minpitch;
      e.wait = maxpitch == 0 ? 30 : maxpitch;
      e.decel = number(s, e, "minyaw", 0);
      e.random = maxyaw == 0 ? 360 : maxyaw;
      e.open = e.angles;  // where it aims
      e.until = s.level_time + kStep;
      e.count = -1;  // its driver
      return true;   // with no target, said a frame on and firing from its middle
    }
    case kTurretBase:
      e.solid = true;
      return true;
    case kShip:
    case kNone:
      return false;
  }
  return false;
}

void targets_frame(Q2Server& s) {
  reckoning_frame(s);
  gz_brains(s);
  gz_decoys_frame(s);
  gz_things_frame(s);
  for (size_t n = 0; n < s.entities.size(); n++) {
    Q2Entity& e = s.entities[n];
    const int i = static_cast<int>(n);
    if (e.gone) continue;
    switch (kind_of(e)) {
      case kGibPart:  // thrown into the gibs' pool, where it falls and lies 30 s
        gibs_part(s, gib_part(e.classname), e.origin, e.angles, {});
        e.gone = true;
        break;
      case kClock:
        if (e.on && e.tick_at > 0 && s.level_time + 0.001 >= e.tick_at) clock_think(s, i);
        break;
      case kBarrel:
        gz_barrel_liquids(s, i);  // Ground Zero's: lava sets it off
        if (e.tick_at > 0 && s.level_time + 0.001 >= e.tick_at) {
          e.tick_at = 0;
          blow(s, i, e.activator, kSqByBarrel);
        }
        break;
      case kShake: {
        if (e.tick_at <= 0 || s.level_time + 0.001 < e.tick_at) break;
        if (s.level_time > e.until + 0.001) {
          e.tick_at = 0;
          break;
        }
        if (s.level_time - e.touched_at > 0.5 + 0.001 && !gz_silent(s, e)) {
          e.touched_at = s.level_time;
          sound_at(s, i, e.origin, kShakeSound, true);
        }
        for (int p = 0; p < sh::kMaxClients; p++) {
          if (!alive(s, p) || !s.players[p].on_ground) continue;
          const sh::Vec3f v = unpack(s.players[p].move.velocity);
          const sh::Vec3f push{crandom(s) * 150, crandom(s) * 150, e.speed * 100 / 200 - v.z};
          fight_kick(s, p, push);
        }
        e.tick_at = s.level_time + kStep;
        break;
      }
      case kLaser: {
        if (e.until > 0 && s.level_time + 0.001 >= e.until) {  // set up: its aim, maybe on
          e.until = 0;
          if (!e.target.empty()) {
            for (size_t t = 0; t < s.entities.size(); t++)
              if (s.entities[t].targetname == e.target) e.aim = static_cast<int>(t);
            if (e.aim < 0)
              s.console.push_back(e.classname + " at " + q2_pos(e.origin) + ": " + e.target +
                                  " is a bad target");
          }
          e.dir = way_of(e);
          if ((e.spawnflags & 1) != 0) {
            e.on = true;
            e.state = 1;
          }
        }
        if (e.on && e.until <= 0) laser_think(s, i);
        break;
      }
      case kMalLaser:  // a pulse: the beam traced and burning, sparks every time
        if (e.on && e.tick_at > 0 && s.level_time + 0.001 >= e.tick_at) {
          e.state = 1;
          laser_think(s, i);
          e.tick_at = s.level_time + double(e.wait) + kStep;
        }
        break;
      case kObject:
        if (e.until > 0 && s.level_time + 0.001 >= e.until) fall_object(s, i);
        break;
      case kBreach:
        turn_breach(s, i);
        break;
      case kBomb:
        if (e.on) fly_bomb(s, i);
        break;
      case kLightRamp: {
        if (e.tick_at <= 0 || s.level_time + 0.001 < e.tick_at) break;
        const int light = e.aim;
        if (light < 0) {
          e.gone = true;
          break;
        }
        const int style = s.entities[size_t(light)].state;
        const int a = e.message[0] - 'a', b = e.message[1] - 'a';
        const double elapsed = s.level_time - e.until;
        const int frames = static_cast<int>(elapsed / kStep + 0.001);
        // The start plus the frames' steps, cut to a whole letter: a falling ramp is a letter on.
        const float step = float(b - a) / (e.speed / kStep);
        const int letter = static_cast<int>(float(a) + float(frames) * step);
        if (style >= 0 && style < kWorldLightStyles)
          s.world.lightstyles[style] = std::string(1, char('a' + std::clamp(letter, 0, 25)));
        if (elapsed + 0.001 >= double(e.speed)) {
          e.tick_at = 0;
          if ((e.spawnflags & 1) != 0) std::swap(e.message[0], e.message[1]);
        } else {
          e.tick_at = s.level_time + kStep;
        }
        break;
      }
      default:
        break;
    }
  }
}

void targets_list_touch(Q2Server& s) {
  s.touch_pads.clear();
  for (size_t i = 0; i < s.entities.size(); i++) {
    const Kind k = kind_of(s.entities[i]);
    if (k == kMonsterJump || k == kGravity) s.touch_pads.push_back(static_cast<int>(i));
  }
}

void targets_monster_touch(Q2Server& s, Q2Monster& m) {
  const Q2Entity& b = s.entities[size_t(m.entity)];
  const sh::Vec3f lo = b.origin + b.mins, hi = b.origin + b.maxs;
  const auto pad = [&](const Q2Entity& e) {
    if (e.gone) return;
    const Kind k = kind_of(e);
    if ((k != kMonsterJump && k != kGravity) || e.hidden) return;
    if (!overlap(lo, hi, e.origin + e.mins, e.origin + e.maxs)) return;
    if (k == kGravity) {
      m.gravity = e.random;
      return;
    }
    const sh::Vec3f w = way(e.angles.y);
    m.velocity.x = w.x * e.speed;
    m.velocity.y = w.y * e.speed;
    if (m.on_ground) {
      m.on_ground = false;
      m.velocity.z = e.random;
    }
  };
  if (!s.touch_listed) {
    for (const Q2Entity& e : s.entities) pad(e);
    return;
  }
  const size_t n = s.entities.size();
  for (const int i : s.touch_pads) pad(s.entities[size_t(i)]);
  for (size_t i = s.touch_upto; i < n; i++) pad(s.entities[i]);
}

int targets_breach_of(const Q2Server& s, const Q2Entity& d) {
  int breach = -1;
  for (size_t t = 0; t < s.entities.size(); t++)
    if (!d.target.empty() && s.entities[t].targetname == d.target &&
        kind_of(s.entities[t]) == kBreach)
      breach = static_cast<int>(t);
  return breach;
}

sh::Vec3f targets_breach_muzzle(const Q2Server& s, int breach) {
  const Q2Entity& b = s.entities[size_t(breach)];
  const auto ax = sh::angle_vectors(b.angles);
  return b.origin + ax.forward * b.closed.x + ax.right * b.closed.y + ax.up * b.closed.z;
}

void targets_breach_aim(Q2Server& s, int breach, sh::Vec3f at) {
  Q2Entity& b = s.entities[size_t(breach)];
  const sh::Vec3f to = at - targets_breach_muzzle(s, breach);
  const double flat = double(sh::length(sh::Vec3f{to.x, to.y, 0}));
  float want_yaw = static_cast<float>(ge::core::libm::atan2(double(to.y), double(to.x)) * kDegrees);
  if (want_yaw < 0) want_yaw += 360;
  float want_pitch = static_cast<float>(-ge::core::libm::atan2(double(to.z), flat) * kDegrees);
  want_pitch = std::clamp(want_pitch, b.lip, b.wait);
  if (want_yaw < b.decel || want_yaw > b.random) {  // outside its arc: the nearer limit
    const float to_min = std::abs(wrap180(want_yaw - b.decel));
    const float to_max = std::abs(wrap180(want_yaw - b.random));
    want_yaw = to_min < to_max ? b.decel : b.random;
  }
  b.open = {want_pitch, want_yaw, 0};
}

void targets_breach_fire(Q2Server& s, int breach, int from, int cause) {
  const Q2Entity& b = s.entities[size_t(breach)];
  const sh::Vec3f muzzle = targets_breach_muzzle(s, breach);
  const int skill = std::clamp(static_cast<int>(s.cvars.find("skill")->number), 0, 3);
  const int damage = 100 + static_cast<int>(ge::core::next(s.rng) * 50);
  sound_at(s, from, muzzle, "weapons/rocklf1a.wav");
  fight_monster_launch(s, from, SqShot::rocket, muzzle, sh::angle_vectors(b.angles).forward, damage,
                       550.0f + 50.0f * float(skill), cause);
}

void targets_turret(Q2Server& s, Q2Monster& m, int enemy) {
  Q2Entity& d = s.entities[size_t(m.entity)];
  const int breach = targets_breach_of(s, d);
  if (breach < 0) return;
  Q2Entity& b = s.entities[size_t(breach)];
  if (b.count < 0) {  // first: its seat, kept at its offset as the breach turns
    b.count = m.entity;
    d.closed = d.origin - b.origin;
    d.lip = b.angles.y;
  }
  // Ride: the seat turned with the breach's yaw, snapped to 1/8 unit.
  const float yaw = static_cast<float>((b.angles.y - d.lip) / kDegrees);
  const float c = static_cast<float>(ge::core::libm::cos(double(yaw)));
  const float sn = static_cast<float>(ge::core::libm::sin(double(yaw)));
  const sh::Vec3f seat{d.closed.x * c - d.closed.y * sn, d.closed.x * sn + d.closed.y * c,
                       d.closed.z};
  d.origin = b.origin + seat;
  for (float* v : {&d.origin.x, &d.origin.y, &d.origin.z})
    *v = static_cast<float>(static_cast<int>(*v * 8 + (*v < 0 ? -0.5f : 0.5f))) / 8;
  d.angles.y = b.angles.y;
  if (enemy < 0) {  // out of sight: the aim stops where it is
    m.fire_at = -1;
    b.open = b.angles;
    return;
  }
  const Q2Player& p = s.players[enemy];
  targets_breach_aim(s, breach, unpack(p.move.origin) + sh::Vec3f{0, 0, p.view_height});
  // Fire once it has seen him for (3 - skill) s, then every (3 - skill) + 1 s.
  const int skill = std::clamp(static_cast<int>(s.cvars.find("skill")->number), 0, 3);
  if (m.fire_at < 0) m.fire_at = s.level_time;
  if (s.level_time + 0.001 < m.fire_at + (3 - skill) || s.level_time + 0.001 < m.attack_finished)
    return;
  m.attack_finished = s.level_time + (3 - skill) + 1;
  targets_breach_fire(s, breach, m.entity, kSqByMonster + m.kind);
}

void targets_rows(Q2Server& s) {
  reckoning_rows(s);
  gz_decoy_rows(s);
  gz_things_rows(s);
  RulesWorld& w = s.world;
  for (size_t n = 0; n < s.entities.size(); n++) {
    const Q2Entity& e = s.entities[n];
    const Kind k = kind_of(e);
    if (k != kBarrel && k != kDeadSoldier && k != kFigure && k != kCharacter && k != kExplosive &&
        k != kObject && k != kBomb && k != kShip && k != kLaser && k != kMalLaser)
      continue;
    const size_t row = size_t(map_row(static_cast<int>(n)));
    if (row >= w.entities.size()) continue;
    WorldEntity& r = w.entities[row];
    if (k == kLaser || k == kMalLaser) {  // a beam to where it landed, seen through, while on
      r.free = e.gone || !e.on || e.until > 0;
      r.origin = e.origin;
      r.modelindex = 0;
      r.render_fx = kSqBeamRender | kSqTranslucentRender;
      r.frame = e.frame;
      r.skin = e.count;
      r.beam_end = e.dest;
      r.mins = e.mins;
      r.maxs = e.maxs;
      continue;
    }
    r.free = e.gone || e.hidden;
    r.origin = e.origin;
    r.angles = e.angles;
    r.modelindex = e.modelindex;
    r.mins = e.mins;
    r.maxs = e.maxs;
    r.frame = e.frame;
    if (k == kObject || k == kExplosive)  // its textures turning: twice a second, or ten times
      r.effects = (e.spawnflags & 2) != 0 ? 0x1000 : (e.spawnflags & 4) != 0 ? 0x2000 : 0;
    if (k == kBomb && e.on) r.effects = kSqRocketEffect;  // a rocket's trail and glow as it falls
    if (e.classname == "misc_blackhole") r.render_fx = kSqTranslucentRender;
    if (k == kFigure) {  // its frames on a loop
      const Figure* f = figure_of(e.classname);
      const int count = f->last - f->first + 1;
      const int64_t at = static_cast<int64_t>(s.frame_number) + e.state;
      r.frame = f->first + static_cast<int>(std::max<int64_t>(at, 0) % count);
      if (e.classname == "misc_satellite_dish")
        r.frame = e.state < 0 ? 0 : std::min(kDishLast, int(s.frame_number) - e.state);
    }
    // Under classic remix, the other game's piece where it has one (`sv_wear`: its model's skin,
    // place and frame; profiles/remix_arsenal.hpp's set pieces).
    sq_dress(s, r);
    const size_t model = size_t(std::max(r.modelindex, 0));
    const profiles::Look* l = model < s.model_looks.size() ? s.model_looks[model] : nullptr;
    if (l != nullptr && r.frame >= 0 && size_t(r.frame) < l->frames.size())
      r.frame = l->frames[size_t(r.frame)];
  }
}

}  // namespace shooters_edge::server
