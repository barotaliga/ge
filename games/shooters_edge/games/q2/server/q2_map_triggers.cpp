// Quake II's triggers and uses: a trigger fired, teleporters, what a touch does, every use
// by class, and the targets a use fires (q2_map.hpp states the rules).
//
// ge:summary Quake II's triggers and uses: touches, teleporters, use by class, firing targets
// ge:keywords q2 trigger-multiple trigger-push trigger-hurt teleporter use-targets killtarget delay
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#include "shooters_edge/games/q2/server/q2_map_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_map;

namespace detail::q2_map {

// ---- Triggers ----

// A trigger fires: its targets used, then dead for `wait` (a trigger_once for good).
void trigger_fire(Q2Server& s, Q2Entity& e, int activator) {
  if (s.level_time + 0.001 < e.touched_at) return;  // still waiting
  map_use_targets(s, index_of(s, e), activator);
  if (class_of(e) == kTriggerOnce) {
    e.trigger = false;
    e.think_at = s.level_time + kStep;
    e.think = kRemove;
    return;
  }
  e.touched_at = s.level_time + e.wait;
}

namespace {

// The player's view turned to `angles`, whatever his own hand holds.
void face(Q2Player& p, sh::Vec3f angles) {
  const int16_t want[3] = {
      static_cast<int16_t>(num::to_int32(double(angles.x) * (65536.0 / 360.0))),
      static_cast<int16_t>(num::to_int32(double(angles.y) * (65536.0 / 360.0))), 0};
  turn_player(p, want);
  p.changed = true;
  p.view_angles = {angles.x, angles.y, 0};
}

}  // namespace

void place_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles) {
  Q2Player& p = s.players[slot];
  grapple_let_go(s, slot);
  pack(p.move.origin, origin + sh::Vec3f{0, 0, 10});
  for (int32_t& v : p.move.velocity) v = 0;
  p.move.flags |= ge::classic::kSqTimeTeleport;
  p.move.time = 20;  // 160 ms
  face(p, angles);
  p.ground = -1;
  targets_telefrag(s, slot);  // whoever stands there dies, monsters too
}

bool stand_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles, sh::Vec3f velocity) {
  if (slot < 0 || static_cast<size_t>(slot) >= std::size(s.players)) return false;
  Q2Player& p = s.players[slot];
  if (!p.alive) return false;
  grapple_let_go(s, slot);
  pack(p.move.origin, origin);
  pack(p.move.velocity, velocity);
  p.move.flags &= static_cast<uint16_t>(~ge::classic::kSqTimeTeleport);
  p.move.time = 0;
  // The client names this very view from here on: the offset stays the one he has been told, and no
  // turn is told (one told a step later would turn what he has done meanwhile).
  face(p, angles);
  for (int k = 0; k < 3; k++) {
    p.move.delta_angles[k] = p.told_delta[k];
    p.cmd_angles[k] = static_cast<int16_t>(p.forced_angles[k] - p.told_delta[k]);
  }
  p.forced = p.turned = false;
  p.ground = -1;  // the move finds the floor
  return true;
}

void teleport(Q2Server& s, Q2Entity& pad, int slot) {
  int dest = -1;
  for (size_t i = 0; i < s.entities.size() && dest < 0; i++)
    if (!pad.target.empty() && s.entities[i].targetname == pad.target) dest = static_cast<int>(i);
  if (dest < 0) return s.console.push_back("Couldn't find destination");  // each touch
  const Q2Entity& d = s.entities[size_t(dest)];
  effect(s, "te_teleport", pad.origin);
  effect(s, "te_teleport", d.origin);
  sound_at(s, map_row(index_of(s, pad)), pad.origin, kTeleSound, 1, 2, 1);  // idle, the weapon's
  // g_teleporter_nofreeze 1 (a match server's): the player leaves the exit at the speed he came in
  // along the ground, pointed the exit's way, with no hold; 0 stops him dead and holds him 160 ms.
  const ge::console::Cvar* nofreeze = s.cvars.find("g_teleporter_nofreeze");
  const bool keep = nofreeze != nullptr && nofreeze->on();
  const Q2Player& p = s.players[slot];
  const float speed =  // along the ground, eighths of a unit/s
      sh::length(sh::Vec3f{float(p.move.velocity[0]), float(p.move.velocity[1]), 0});
  place_player(s, slot, d.origin, d.angles);
  if (keep) {
    Q2Player& q = s.players[slot];
    const sh::Vec3f ahead = sh::angle_vectors({0, d.angles.y, 0}).forward;
    q.move.velocity[0] = num::to_int32(double(ahead.x * speed));
    q.move.velocity[1] = num::to_int32(double(ahead.y * speed));
    q.move.velocity[2] = 0;
    q.move.flags &= static_cast<uint16_t>(~ge::classic::kSqTimeTeleport);
    q.move.time = 0;
  }
  sound_at(s, slot + 1, unpack(p.move.origin), kTeleSound, 1, 2, 1);
}

// Quake's teleporter on one of its maps: the far end its `target` names (-1 none, said once a
// touch), and whether it takes anyone now (a named one only just after a use).
int quake_teleport_dest(Q2Server& s, const Q2Entity& e) {
  if (!e.targetname.empty() && s.level_time >= e.touched_at) return -1;
  for (size_t i = 0; i < s.entities.size(); i++)
    if (s.entities[i].targetname == e.target) return static_cast<int>(i);
  s.console.push_back("Couldn't find destination");
  return -1;
}

void quake_teleport(Q2Server& s, const Q2Entity& e, int slot) {
  const int dest = quake_teleport_dest(s, e);
  if (dest < 0) return;
  const Q2Entity& d = s.entities[size_t(dest)];
  const sh::Vec3f ahead = sh::angle_vectors(d.angles).forward;
  const sh::Vec3f to = d.origin + sh::Vec3f{0, 0, ge::classic::kQ1TeleportRise};
  const sh::Vec3f from = unpack(s.players[slot].move.origin);
  effect(s, "te_teleport", from);
  effect(s, "te_teleport", to + ahead * 32);
  sound_at(s, map_row(index_of(s, e)), from, kTeleSound, 1, 2, 1);
  // place_player puts him 10 over the place it is given and holds him; this one does neither.
  place_player(s, slot, to - sh::Vec3f{0, 0, 10}, d.angles);
  Q2Player& p = s.players[slot];
  pack(p.move.velocity, ahead * ge::classic::kQ1TeleportSpeed);
  p.move.flags &= static_cast<uint16_t>(~ge::classic::kSqTimeTeleport);
  p.move.time = 0;
  p.old_fall = ahead.z * ge::classic::kQ1TeleportSpeed;
  sound_at(s, slot + 1, to, kTeleSound, 1, 2, 1);
}

void touch(Q2Server& s, Q2Entity& e, int slot) {
  Q2Player& p = s.players[slot];
  switch (class_of(e)) {
    case kTriggerOnce:
    case kTriggerMultiple:
      if ((e.spawnflags & 2) != 0) return;  // not by players
      if (e.dir.x == 0.0f && e.dir.y == 0.0f && e.dir.z == 0.0f) {
        trigger_fire(s, e, slot);
        return;
      }
      if (sh::dot(sh::angle_vectors(p.view_angles).forward, e.dir) >= 0) trigger_fire(s, e, slot);
      return;
    case kPush: {
      const sh::Vec3f v = e.dir * (e.speed * 10);
      const sh::Vec3f held{std::clamp(v.x, -4095.0f, 4095.0f), std::clamp(v.y, -4095.0f, 4095.0f),
                           std::clamp(v.z, -4095.0f, 4095.0f)};
      pack(p.move.velocity, held);
      p.old_fall = held.z;  // no fall from the push
      p.ground = -1;
      if (!gz_push_silent(s, e) && s.level_time + 0.001 >= p.windfly_at + 1.5) {
        p.windfly_at = s.level_time;
        sound_at(s, slot + 1, unpack(p.move.origin), kWindfly);
      }
      if ((e.spawnflags & 1) != 0) {  // pushes once
        e.trigger = false;
        e.gone = true;
      }
      return;
    }
    case kHurt: {
      const double hold = (e.spawnflags & 16) != 0 ? 1 : kStep;
      if (s.level_time + 0.001 < e.touched_at + hold) return;
      e.touched_at = s.level_time;
      if ((e.spawnflags & 4) == 0 && s.frame_number % 10 == 0)
        sound_at(s, slot + 1, unpack(p.move.origin), kElectro);
      fight_hurt(s, slot, -1, {}, e.dmg, e.dmg, kSqByHurt, (e.spawnflags & 8) != 0 ? 2 : 0);
      return;
    }
    case kTeleporter:
      teleport(s, e, slot);
      return;
    case kQuakeTeleporter:
      quake_teleport(s, e, slot);
      return;
    case kDoorField: {
      if (s.level_time + 0.001 < e.touched_at + 1) return;
      e.touched_at = s.level_time;
      if (e.owner >= 0) door_use(s, s.entities[size_t(e.owner)], slot);
      return;
    }
    case kPlatField: {
      if (e.owner < 0) return;
      Q2Entity& plat = s.entities[size_t(e.owner)];
      if (plat.state == kAtFirst) {
        // In coop the plat waits `coop_elevator_delay` from the first step for the others.
        const double wait = !deathmatch(s) && s.cvars.find("coop")->on()
                                ? s.cvars.find("coop_elevator_delay")->number
                                : 0;
        if (wait <= 0) {
          plat_go_up(s, plat);
        } else if (plat.think != kPlatUp || plat.think_at <= 0) {
          plat.think = kPlatUp;
          plat.think_at = s.level_time + wait;
        }
      } else if (plat.state == kAtSecond)
        plat.think_at = s.level_time + 1;  // held up while someone stands there
      return;
    }
    case kPlat2Field:
      return gz_plat2_touch(s, e, unpack(p.move.origin).z);
    case kRotating:  // touch pain while it spins
      if ((e.spawnflags & 16) == 0 || e.dmg <= 0) return;
      if (e.avelocity.x == 0 && e.avelocity.y == 0 && e.avelocity.z == 0) return;
      fight_hurt(s, slot, -1, {}, e.dmg, 1, kSqByCrush);
      return;
    case kDoor:  // leaning on a named door with a message (shown until it is used)
    case kDoorRotating:
    case kSecretDoor:
      if (e.message.empty() || e.targetname.empty()) return;
      if (class_of(e) == kDoor && e.max_health > 0) return;
      if (s.level_time + 0.001 < e.touched_at + 5) return;
      e.touched_at = s.level_time;
      centre_to(s, slot, e.message);
      sound_at(s, slot + 1, unpack(p.move.origin), kTalk);
      return;
    case kButton:
      if (e.health > 0 || e.max_health > 0 || !e.targetname.empty()) return;
      button_press(s, e, slot);
      return;
    default:
      gz_thing_touch(s, index_of(s, e), slot);  // Ground Zero's disguise
      return;
  }
}

// A use of entity `target` by `activator`.

// A target_explosion goes off: the flash, its blast (`dmg`) and its targets at once.
void explosion(Q2Server& s, int i, int activator, int depth) {
  const Q2Entity& e = s.entities[size_t(i)];
  effect(s, "te_explosion", e.origin);
  fight_blast(s, e.origin, activator, e.dmg, float(e.dmg) + 40, kSqByExplosion);
  if (depth < kMaxUseDepth) fire_targets(s, i, activator, depth + 1);
}

void use(Q2Server& s, int target, int activator, int depth, int other) {
  Q2Entity& e = s.entities[size_t(target)];
  if ((e.gone && class_of(e) != kWall) || gz_push_use(s, e)) return;
  if (s.opt.pack == gc::Q2Pack::ground_zero && gz_used(s, e)) return;  // its toggles (q2_gz.hpp)
  switch (class_of(e)) {
    case kDoor:
    case kDoorRotating:
      door_use(s, e, activator);
      return;
    case kButton:
      button_press(s, e, activator);
      return;
    case kSecretDoor:
      secret_use(s, e);
      return;
    case kRotating:  // toggles: stops at once, or starts at full speed
      if (gz_fan_use(s, e, activator)) return;
      if (e.avelocity.x != 0 || e.avelocity.y != 0 || e.avelocity.z != 0)
        e.avelocity = {};
      else
        e.avelocity = e.axis * e.speed;
      return;
    case kAreaPortal:
      e.on = !e.on;  // its own bit toggles and sets the portal (a door sets it apart from this)
      if (e.state >= 0 && size_t(e.state) < s.portals.size()) s.portals[size_t(e.state)] = e.on;
      return;
    case kLight:
      e.spawnflags ^= 1;  // bit 1: off
      s.world.lightstyles[e.state] = (e.spawnflags & 1) != 0 ? "a" : "m";
      return;
    case kPlat:
      if (!e.moved && e.state == kGoing && e.arrive == kNoAct) plat_go_down(s, e);
      return;
    case kPlat2:
      return gz_plat2_use(s, e, activator);
    case kTrain:
      if (e.hidden && is_transport(e)) {  // already on its way: it shows itself where it is
        e.hidden = false;
        return;
      }
      if (e.hidden) {  // a ship shows itself and sets off
        e.hidden = false;
        e.spawnflags |= 1;
        e.activator = activator;
        train_next(s, e);
        return;
      }
      // Once running (START_ON, 1) only a toggle train (2) hears a use: it stops where it is and
      // can be started again. Another, stopped at a wait -1 corner, never moves again.
      if ((e.spawnflags & 1) != 0) {
        if ((e.spawnflags & 2) != 0) {
          e.spawnflags &= ~1;
          e.velocity = {};
          e.arrive = kNoAct;
          e.think_at = 0;
          e.think = kNoAct;
          e.state = kAtFirst;
        }
        return;
      }
      e.spawnflags |= 1;
      e.activator = activator;
      if (e.moved && (e.origin.x != e.dest.x || e.origin.y != e.dest.y || e.origin.z != e.dest.z)) {
        begin_move(e, e.dest, kTrainCorner);  // on toward the corner it was heading for
        return;
      }
      train_next(s, e);
      return;
    case kWall: {
      if ((e.spawnflags & 7) == 0) return;  // a plain wall
      const bool appear = !e.solid;
      e.solid = appear;
      e.gone = !appear;
      if (appear) targets_kill_inside(s, e);            // whoever is inside dies, monsters too
      if ((e.spawnflags & 2) == 0) e.spawnflags &= ~7;  // one use, then a plain wall
      return;
    }
    case kElevator: {
      // Its train is sent to the corner the caller's pathtarget names (a floor's button), unless
      // the train is on its way or waiting to be: straight there, without a word, its next
      // corner and its wait as they were.
      int train = -1;
      for (size_t t = 0; t < s.entities.size() && train < 0; t++)
        if (s.entities[t].targetname == e.target && class_of(s.entities[t]) == kTrain)
          train = static_cast<int>(t);
      if (train < 0) return;  // said once, a frame after the load (q2_lines.cpp)
      Q2Entity& t = s.entities[size_t(train)];
      if (t.think_at > 0 || t.arrive != kNoAct) return;  // busy
      const std::string floor =
          other >= 0 ? key(s, s.entities[size_t(other)], "pathtarget") : std::string();
      const int c = corner_named(s, floor);
      if (c < 0) {
        if (!floor.empty()) q2_pick_missing(s, floor);
        s.console.push_back(floor.empty() ? std::string("elevator used with no pathtarget")
                                          : "elevator used with bad pathtarget: " + floor);
        return;
      }
      const Q2Entity& corner = s.entities[size_t(c)];
      t.owner = c;
      t.pathtarget = key(s, corner, "pathtarget");
      t.spawnflags |= 1;
      t.state = kGoing;
      begin_move(t, corner.origin - t.mins, kTrainCorner);
      return;
    }
    case kTimer:
      if (e.think == kTimerFire) {
        e.think_at = 0;
        e.think = kNoAct;
        return;
      }
      e.activator = activator;
      e.think_at = s.level_time + double(e.delay);
      e.think = kTimerFire;
      if (e.delay <= 0) think(s, e);  // at once, then every wait ± random
      return;
    case kTriggerOnce:
    case kTriggerMultiple:
      if (!e.trigger && e.state == 0 && (e.spawnflags & 4) != 0) {
        e.trigger = true;  // the first use makes it live
        e.state = 1;
        return;
      }
      trigger_fire(s, e, activator);
      return;
    case kRelay:
      if (depth < kMaxUseDepth) map_use_targets(s, target, activator);
      return;
    case kHurt:
      if ((e.spawnflags & 2) != 0) e.trigger = !e.trigger;
      return;
    case kQuakeTeleporter:
      e.touched_at = s.level_time + 0.2;  // a named one takes whoever is in it until then
      return;
    case kChangeLevel: {
      if (s.intermission_at > 0 || !s.pending_map.empty() || s.game_over) return;
      std::string to = e.map;
      if (s.map_name == "fact1" && to == "fact3") to = "fact3$secret1";  // the secret exit's spot
      const ge::classic::LevelString next = ge::classic::level_string(to);
      s.next_spawn = next.spawn;
      s.next_unit = next.unit;
      if (s.next_unit) s.cross_bits = 0;  // a new unit
      if (deathmatch(s)) {
        if (!fight_dmflag(s, 4096)) {  // no exit in this match: it kills its toucher
          if (activator >= 0 && activator < sh::kMaxClients)
            fight_hurt(s, activator, -1, {}, 10 * s.players[activator].body.max_health, 1000,
                       kSqByExit);
          return;
        }
        print_all(s, name_of(s, activator) + " exited the level.\n");
        s.next_map = next.map;
        s.exit_now = true;
        return;
      }
      if (activator >= 0 && !s.players[activator].alive) return;
      s.next_cinematic = next.shows;
      if (to.find('*') != std::string::npos) {
        s.next_map = next.map;
        s.exit_now = true;  // a new unit: the intermission first
        return;
      }
      s.pending_map = next.map;  // "" after the game's last movie: nothing follows
      s.cinematic = next.shows;
      s.game_over = next.map.empty();
      s.pending_change = MapChange::change_level;
      return;
    }
    case kSpeaker: {  // a one-shot sounds once, at its volume and reach; a loop is turned on or off
      if ((e.spawnflags & 3) == 0) {
        const float volume = number(s, e, "volume", 1);
        const float reach = number(s, e, "attenuation", 1);  // -1 heard everywhere: no fall-off
        sound_at(s, map_row(target), e.origin, e.noise, volume > 0 ? volume : 1,
                 reach == -1 ? 0.0f
                 : reach > 0 ? reach
                             : 1.0f);
      } else {
        e.on = !e.on;
      }
      return;
    }
    case kExplosion:  // after its `delay`, the blast and its targets together
      if (e.delay > 0) {
        s.delayed.push_back({target, s.level_time + double(e.delay), activator, true});
        return;
      }
      explosion(s, target, activator, depth);
      return;
    case kNone:
      if (e.item >= 0) {  // an item hidden until used appears, as a thing once
        q2_item_used(s, size_t(target));
        return;
      }
      if (gz_thing_use(s, target, activator, other) || targets_use(s, target, activator)) return;
      monster_use(s, target, activator);
      return;
    case kHelp:  // the first or the second help message, and the news of it
      s.help[(e.spawnflags & 1) != 0 ? 0 : 1] = e.message.substr(0, 511);
      s.help_changed++;
      return;
    case kCrossTrigger:
      s.cross_bits |= uint32_t(e.spawnflags) & 255u;
      e.gone = true;
      return;
    case kSecret:
    case kGoal: {
      const bool secret = class_of(e) == kSecret;
      if (activator >= 0)  // its noise at whoever found it
        sound_at(s, activator + 1, unpack(s.players[activator].move.origin), e.noise);
      (secret ? s.secrets_found : s.goals_found)++;
      if (!secret && s.goals_found == s.goals) s.world.cd_track = "0";  // the last: music stops
      const float saved = e.delay;
      e.delay = 0;
      map_use_targets(s, target, activator);
      e.delay = saved;
      e.gone = true;
      return;
    }
    default:
      return;
  }
}

// `late`: a delayed use's copy, which keeps only the message and the targets: it says talk1, and
// it uses a door's area portals too. A user removed by its own use stops there; one already going
// (an explosive blown, an item taken) still fires every target, as it is removed only after its
// use.
void fire_targets(Q2Server& s, int ent, int activator, int depth, bool late) {
  const Q2Entity& e = s.entities[size_t(ent)];
  const bool going = e.gone;
  if (!e.message.empty()) {
    centre_to(s, activator, e.message);
    const int sounds = late ? 0 : e.sounds;
    const char* sample = sounds == 1   ? "misc/secret.wav"
                         : sounds == 2 ? "misc/talk.wav"
                         : sounds == 3 ? "misc/trigger1.wav"
                                       : kTalk;
    // A secret or a goal sounds its own noise at the finder instead (its use plays it).
    const bool own = !late && (class_of(e) == kSecret || class_of(e) == kGoal);
    if (activator >= 0 && !own)
      sound_at(s, activator + 1, unpack(s.players[activator].move.origin), sample);
  }
  if (!e.killtarget.empty()) {
    for (Q2Entity& k : s.entities)
      if (k.targetname == e.killtarget) {
        k.gone = true;
        k.solid = k.trigger = false;
        k.velocity = {};
        k.arrive = kNoAct;
        k.think_at = 0;
      }
    if (!going && s.entities[size_t(ent)].gone)
      return s.console.push_back("entity was removed while using killtargets");
  }
  const std::string target = e.target;
  if (target.empty() || depth >= kMaxUseDepth) return;
  const bool door = !late && is_door(class_of(e));
  for (size_t i = 0; i < s.entities.size(); i++) {
    if (s.entities[i].targetname != target) continue;
    if (int(i) == ent) s.console.push_back("WARNING: Entity used itself.");
    if (int(i) == ent) continue;
    if (door && class_of(s.entities[i]) == kAreaPortal) continue;  // the door sets those itself
    use(s, static_cast<int>(i), activator, depth + 1, ent);
    if (!going && s.entities[size_t(ent)].gone)
      return s.console.push_back("entity was removed while using targets");
  }
}

}  // namespace detail::q2_map

}  // namespace shooters_edge::server
