// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// WHAT A MAP WIRES TOGETHER IN QUAKE III ARENA'S RULES: the volumes a player walks into, the
// points that do something when used, and the few things that only stand somewhere.
//
// - **Volumes** are brush models nobody sees (but a jump pad and a teleporter, which a client
//   predicts): `trigger_multiple` uses its targets and waits, `trigger_push` throws a player to
//   the top of an arc that ends at its target, `trigger_teleport` moves him, `trigger_hurt`
//   takes health every frame (or second) he stays.
// - **Points** act when something uses them: give items, strip powers, wait, score, print, play
//   a sound, burn with a laser, teleport, pass the use on (to all targets or one drawn), kill,
//   push, shoot a missile.
// - **A wait with a variance** is `wait` seconds give or take up to `random`, one draw each
//   time; a variance not below the wait is cut to just under it when the map is read.
// - **A teleport** (`q3_teleport_player`) shows a flash at both ends, lands the player a unit
//   up facing the destination's way at 400 units a second with his move held for 160 ms, and
//   kills whoever stands there. A spectator is only moved.
// - **Places** (`target_position`, `info_notnull`, `info_camp`) only rest where the map put
//   them; `target_location` names a place, the names numbered in slot order 200 ms into the map.
//
// ge:summary Quake III Arena's rules' triggers, targets, teleports, portals and shooters
// ge:keywords q3 q3-triggers trigger-multiple trigger-push jump-pad trigger-teleport trigger-hurt
// ge:keywords func-timer target-give target-delay target-print target-speaker target-laser
// ge:keywords target-relay target-kill target-push target-location teleport-player portal-camera
// ge:keywords shooter wait-random aim-at-target
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_antilag.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

// What a map's spawn flags ask of each class.
constexpr int32_t kRedOnly = 1, kBlueOnly = 2;  // a trigger's and a relay's
constexpr int32_t kRelayToOne = 4;
constexpr int32_t kForSpectators = 1;  // a teleporter's
constexpr int32_t kHurtStartsOff = 1, kHurtToggles = 2, kHurtSilent = 4, kHurtAnyone = 8,
                  kHurtSlowly = 16;
constexpr int32_t kStartsOn = 1;  // a timer's and a laser's
constexpr int32_t kBouncePadNoise = 1;
constexpr int32_t kPrintToRed = 1, kPrintToBlue = 2, kPrintToTeams = kPrintToRed | kPrintToBlue,
                  kPrintToUser = 4;
constexpr int32_t kLoops = 3, kLoopsFromStart = 1, kHeardEverywhere = 4, kHeardAtUser = 8;
constexpr int32_t kCameraSlow = 1, kCameraFast = 2, kCameraStill = 4;

constexpr int32_t kAlwaysAfterMs = 300, kNamesAfterMs = 200, kShooterAimsAfterMs = 500;
constexpr int32_t kWindEveryMs = 1500;
constexpr int32_t kHurtSlowMs = 1000;
constexpr float kLaserReach = 2048;
constexpr float kPushSpeed = 1000;
constexpr float kThrowSpeed = 400;
constexpr int32_t kThrowHoldMs = 160;
constexpr size_t kPathChars = 64;
constexpr std::string_view kPadSound = "sound/world/jumppad.wav";

sh::Vec3f place_of(const Q3Ent& e) { return gc::q3_vec(e.s.origin); }

// `wait` seconds from now give or take up to `random`, as a level time: one draw.
int32_t after_wait(Q3Game& g, const Q3Ent& e) {
  const float seconds = e.wait + e.random * q3_crandom(g);
  return static_cast<int32_t>(static_cast<float>(g.level.time) + seconds * 1000.0f);
}

// A variance not below its wait is cut to under it (by a frame's length taken as seconds).
void tame_variance(Q3Game& g, Q3Ent& e) {
  e.random = e.wait - static_cast<float>(kQ3FrameMs);
  q3_print(g, "A " + std::string(e.class_name) + " varies its wait by the whole wait or more.\n");
}

// A volume: the entity's own brushes, felt by what walks in and sent to nobody.
void become_volume(Q3Game& g, Q3Ent& e) {
  if (!(gc::q3_vec(e.s.angles) == sh::Vec3f{})) q3_take_facing(e, e.move_dir);
  if (e.r.mins == e.r.maxs)  // else a box of its own (`volume_mins`)
    q3_wear_inline_model(g, e);
  else
    q3_set_origin(e, gc::q3_vec(e.s.origin));
  e.r.contents = gc::kQ3Trigger;
  e.r.sv_flags = kQ3SvNoClient;
}

// A volume a client predicts is sent after all.
void show_volume(Q3Game& g, Q3Ent& e, int32_t kind, bool shown) {
  become_volume(g, e);
  if (shown && e.r.brush_model) e.r.sv_flags &= ~kQ3SvNoClient;
  q3_sound_index(g, kPadSound);
  e.s.type = kind;
}

// Whether the map lets `user` (a player, or null for anything else) set `e` off.
bool team_may_use(const Q3Ent& e, const Q3Client* user) {
  if (!user) return true;
  const int32_t team = user->sess.team;
  if ((e.spawn_flags & kRedOnly) && team != gc::kQ3TeamRed) return false;
  return !(e.spawn_flags & kBlueOnly) || team == gc::kQ3TeamBlue;
}

// Where a teleporter sends: one of its targets drawn, or null with a line for the console.
const Q3Ent* way_out(Q3Game& g, const Q3Ent& e) {
  const int32_t at = q3_pick_target(g, e.target);
  if (at >= 0) return &g.ents[at];
  q3_print(g, "A teleporter leads nowhere.\n");
  return nullptr;
}

void send_through(Q3Game& g, const Q3Ent& teleporter, Q3Ent& who) {
  if (const Q3Ent* out = way_out(g, teleporter))
    q3_teleport_player(g, who, place_of(*out), gc::q3_vec(out->s.angles));
}

// VOLUMES.

void set_off(Q3Game& g, Q3Ent& e, int32_t user) {
  e.activator = user;
  if (e.next_think || !team_may_use(e, q3_player(g, user))) return;
  q3_use_targets(g, e, user);
  if (e.wait > 0) {
    e.think = Q3Think::multi_wait;
    e.next_think = after_wait(g, e);
    return;
  }
  // Used up. It goes a frame from now: this may be a touch, in the middle of a walk over
  // everything a player stands in.
  e.touch = Q3Touch::none;
  e.think = Q3Think::free;
  e.next_think = g.level.time + kQ3FrameMs;
}

// A pad's launch: straight toward its target over the ground at the speed that arrives as the
// climb, started at `gravity` × the time to the top, runs out.
void aim_pad(Q3Game& g, Q3Ent& pad) {
  const int32_t at = q3_pick_target(g, pad.target);
  if (at < 0) return q3_free(g, pad);
  const sh::Vec3f from = (pad.r.absmin + pad.r.absmax) * 0.5f;
  const sh::Vec3f top = place_of(g.ents[at]);
  const float climb = sh::root_of((top.z - from.z) / (0.5f * g.set.gravity));
  if (climb == 0) return q3_free(g, pad);
  sh::Vec3f launch{top.x - from.x, top.y - from.y, 0};
  const float across = sh::normalize(launch);
  launch = launch * (across / climb);
  launch.z = climb * g.set.gravity;
  gc::q3_put(pad.s.origin2, launch);
}

void burn(Q3Game& g, Q3Ent& volume, Q3Ent& who) {
  if (!who.take_damage || volume.timestamp > g.level.time) return;
  const bool slowly = volume.spawn_flags & kHurtSlowly;
  volume.timestamp = g.level.time + (slowly ? kHurtSlowMs : kQ3FrameMs);
  if (!(volume.spawn_flags & kHurtSilent)) q3_sound(g, who, volume.noise);
  const int32_t self = q3_num(g, volume);
  q3_damage(g, who,
            {.damage = volume.damage,
             .means = gc::kQ3MeansTriggerHurt,
             .flags = volume.spawn_flags & kHurtAnyone ? kQ3DamageNoProtection : 0,
             .inflictor = self,
             .attacker = self});
}

// POINTS.

void tick(Q3Game& g, Q3Ent& timer) {
  q3_use_targets(g, timer, timer.activator);
  timer.next_think = after_wait(g, timer);
}

void hand_over(Q3Game& g, const Q3Ent& giver, Q3Ent& to) {
  if (!to.is_client || !q3_has(giver.target)) return;
  for (int32_t at = -1; (at = q3_find_target_name(g, at, giver.target)) >= 0;) {
    Q3Ent& gift = g.ents[at];
    if (!gift.item) continue;
    q3_touch_item(g, gift, to);
    // Given once: it neither comes back nor shows.
    gift.next_think = 0;
    q3_unlink(g.space, gift);
  }
}

void strip(Q3Game& g, Q3Client& c) {
  if (const int32_t flag = q3_carried_flag(c.ps)) q3_team_return_flag(g, q3_flag_team(flag));
  std::ranges::fill(c.ps.powerups, 0);
}

void shove(Q3Game& g, const Q3Ent& pusher, int32_t user) {
  Q3Client* const c = q3_player(g, user);
  if (!c || c->ps.move_type != gc::kQ3MoveNormal || c->ps.powerups[gc::kQ3PowerFlight]) return;
  std::ranges::copy(pusher.s.origin2, c->ps.velocity);
  Q3Ent& who = g.ents[user];
  if (who.fly_sound_debounce_time >= g.level.time) return;
  who.fly_sound_debounce_time = g.level.time + kWindEveryMs;
  q3_sound(g, who, pusher.noise);
}

void print_out(Q3Game& g, const Q3Ent& e, int32_t user) {
  const std::string text =
      "cp \"" + std::string(q3_has(e.message) ? e.message : std::string_view("(null)")) + "\"";
  if ((e.spawn_flags & kPrintToUser) && q3_player(g, user)) return q3_send(g, user, text);
  if (!(e.spawn_flags & kPrintToTeams)) return q3_send(g, -1, text);
  if (e.spawn_flags & kPrintToRed) q3_team_send(g, gc::kQ3TeamRed, text);
  if (e.spawn_flags & kPrintToBlue) q3_team_send(g, gc::kQ3TeamBlue, text);
}

void sound_out(Q3Game& g, Q3Ent& speaker, int32_t user) {
  if (speaker.spawn_flags & kLoops) {
    speaker.s.loop_sound = speaker.s.loop_sound ? 0 : speaker.noise;
    return;
  }
  if (!(speaker.spawn_flags & kHeardAtUser)) {
    const bool everywhere = speaker.spawn_flags & kHeardEverywhere;
    q3_add_event(g, speaker, everywhere ? gc::kQ3EvGlobalSound : gc::kQ3EvGeneralSound,
                 speaker.noise);
  } else if (user >= 0) {
    q3_add_event(g, g.ents[user], gc::kQ3EvGeneralSound, speaker.noise);
  }
}

// A laser's frame: turned to its target's middle when it has one, it burns what its line ends
// on (but the player in slot 0, whom no line reports) and shows the line to there.
void beam(Q3Game& g, Q3Ent& laser) {
  const sh::Vec3f from = place_of(laser);
  if (laser.enemy >= 0) {
    const Q3Ent& aim = g.ents[laser.enemy];
    const sh::Vec3f middle = sh::mad(sh::mad(place_of(aim), 0.5f, aim.r.mins), 0.5f, aim.r.maxs);
    laser.move_dir = middle - from;
    sh::normalize(laser.move_dir);
  }
  const gc::Q3Trace line =
      q3_trace(g.space, g.ents, from, {}, {}, sh::mad(from, kLaserReach, laser.move_dir),
               laser.s.number, gc::kQ3MaskShot);
  if (line.entity)
    q3_damage(g, g.ents[line.entity],
              {.damage = laser.damage,
               .means = gc::kQ3MeansTargetLaser,
               .flags = kQ3DamageNoKnockback,
               .inflictor = q3_num(g, laser),
               .attacker = laser.activator,
               .dir = &laser.move_dir,
               .point = &line.end});
  gc::q3_put(laser.s.origin2, line.end);
  q3_link(g.space, laser);
  laser.next_think = g.level.time + kQ3FrameMs;
}

void switch_laser(Q3Game& g, Q3Ent& laser, bool on) {
  if (!on) {
    q3_unlink(g.space, laser);
    laser.next_think = 0;
    return;
  }
  if (laser.activator < 0) laser.activator = q3_num(g, laser);
  beam(g, laser);
}

// A laser a frame into the map, when what it may point at is there.
void ready_laser(Q3Game& g, Q3Ent& laser) {
  laser.s.type = gc::kQ3KindBeam;
  if (q3_has(laser.target)) {
    laser.enemy = q3_find_target_name(g, -1, laser.target);
    if (laser.enemy < 0)
      q3_print(g, "A laser points at " + std::string(laser.target) + ", which nothing is named.\n");
  } else {
    q3_take_facing(laser, laser.move_dir);
  }
  laser.use = Q3Use::laser;
  laser.think = Q3Think::laser;
  if (!laser.damage) laser.damage = 1;
  switch_laser(g, laser, laser.spawn_flags & kStartsOn);
}

void pass_on(Q3Game& g, Q3Ent& relay, int32_t user) {
  if (!team_may_use(relay, q3_player(g, user))) return;
  if (!(relay.spawn_flags & kRelayToOne)) return q3_use_targets(g, relay, user);
  const int32_t at = q3_pick_target(g, relay.target);
  if (at >= 0 && g.ents[at].use != Q3Use::none) q3_use(g, g.ents[at], user);
}

// The numbered names of the map's places, in slot order; the first call does it for all.
void number_places(Q3Game& g) {
  if (std::exchange(g.level.location_linked, true)) return;
  g.level.location_head = -1;
  q3_set_config(g, kQ3CsLocations, "unknown");
  int32_t number = 0;
  for (int32_t at = -1; (at = q3_find_class(g, at, "target_location")) >= 0;) {
    Q3Ent& place = g.ents[at];
    place.health = ++number;  // the place's number
    q3_set_config(g, kQ3CsLocations + number, std::string(place.message));
    place.next_train = std::exchange(g.level.location_head, at);
  }
}

// A portal's view: from its camera, along the camera's way (toward the camera's own target
// when it has one), sent as one byte.
void find_camera(Q3Game& g, Q3Ent& portal) {
  const int32_t at = q3_pick_target(g, portal.target);
  if (at < 0) {
    q3_print(g, "A portal's camera is missing.\n");
    return q3_free(g, portal);
  }
  Q3Ent& camera = g.ents[at];
  portal.r.owner = camera.s.number;
  if (const int32_t turn = camera.spawn_flags & (kCameraSlow | kCameraFast))
    portal.s.frame = turn & kCameraSlow ? 25 : 75;                // how fast it turns
  portal.s.powerups = camera.spawn_flags & kCameraStill ? 0 : 1;  // whether it swings
  portal.s.client = camera.s.client;                              // its roll
  std::ranges::copy(camera.s.origin, portal.s.origin2);
  sh::Vec3f way;
  if (const int32_t aim = q3_pick_target(g, camera.target); aim >= 0) {
    way = place_of(g.ents[aim]) - place_of(camera);
    sh::normalize(way);
  } else {
    q3_take_facing(camera, way);
  }
  portal.s.event_parm = q3_dir_byte(way);
}

// A shooter's shot: at its target (or its own way), thrown off by up to its variance twice.
void shoot(Q3Game& g, Q3Ent& shooter) {
  sh::Vec3f aim = shooter.move_dir;
  if (shooter.enemy >= 0) {
    aim = g.ents[shooter.enemy].r.origin - place_of(shooter);
    sh::normalize(aim);
  }
  const sh::Vec3f up = gc::q3_perpendicular(aim);
  const sh::Vec3f right = sh::cross(up, aim);
  for (const sh::Vec3f& off : {up, right}) aim = sh::mad(aim, q3_crandom(g) * shooter.random, off);
  sh::normalize(aim);
  q3_launch_missile(g, shooter, shooter.s.weapon, place_of(shooter), aim);
  q3_add_event(g, shooter, gc::kQ3EvFireWeapon, 0);
}

void make_shooter(Q3Game& g, Q3Ent& e, int32_t weapon) {
  e.use = Q3Use::shooter;
  e.s.weapon = weapon;
  q3_register_item(g, gc::q3_find_item(gc::kQ3ItemWeapon, weapon));
  q3_take_facing(e, e.move_dir);
  // Its variance, degrees in the map, kept as the sine.
  if (e.random == 0) e.random = 1;
  const float turn = gc::kQ3Pi * e.random / 180.0f;
  e.random = static_cast<float>(ge::core::libm::sin(static_cast<double>(turn)));
  if (q3_has(e.target)) {
    e.think = Q3Think::shooter_finish;
    e.next_think = g.level.time + kShooterAimsAfterMs;
  }
  q3_link(g.space, e);
}

void think_in(const Q3Game& g, Q3Ent& e, Q3Think what, int32_t ms) {
  e.think = what;
  e.next_think = g.level.time + ms;
}

}  // namespace

void q3_teleport_player(Q3Game& g, Q3Ent& player, sh::Vec3f origin, sh::Vec3f angles) {
  Q3Client& c = g.client_of(player);
  gc::Q3PlayerState& ps = c.ps;
  const bool plays = c.sess.team != gc::kQ3TeamSpectator;
  // Flashes of their own at both ends, which no later event of the player's can push out.
  if (plays)
    for (const auto& [where, event] : {std::pair{gc::q3_vec(ps.origin), gc::kQ3EvPlayerTeleportOut},
                                       std::pair{origin, gc::kQ3EvPlayerTeleportIn}})
      q3_temp_entity(g, where, event).s.client = player.s.client;
  q3_unlink(g.space, player);

  origin.z += 1;
  gc::q3_put(ps.origin, origin);
  const float facing[3] = {angles.x, angles.y, angles.z};
  gc::q3_put(ps.velocity, gc::q3_view_axes(facing).forward * kThrowSpeed);
  ps.move_time = kThrowHoldMs;
  ps.move_flags |= gc::kQ3MfTimeKnockback;
  ps.entity_flags ^= gc::kQ3EfTeleportBit;  // nothing draws him sliding there
  q3_set_view_angle(g, player, angles);
  if (plays) q3_kill_box(g, player);
  gc::q3_player_to_entity(ps, player.s, true);
  player.r.origin = origin;
  if (plays) q3_link(g.space, player);
  q3_lag_forget(g, q3_num(g, player));
}

bool q3_stand_player(Q3Game& g, Q3Ent& player, sh::Vec3f origin, sh::Vec3f angles,
                     sh::Vec3f velocity) {
  Q3Client& c = g.client_of(player);
  gc::Q3PlayerState& ps = c.ps;
  if (c.sess.team == gc::kQ3TeamSpectator || ps.move_type != gc::kQ3MoveNormal) return false;
  q3_unlink(g.space, player);
  gc::q3_put(ps.origin, origin);
  gc::q3_put(ps.velocity, velocity);
  ps.entity_flags ^= gc::kQ3EfTeleportBit;  // nothing draws him sliding there
  q3_set_view_angle(g, player, angles);
  gc::q3_player_to_entity(ps, player.s, true);
  player.r.origin = origin;
  q3_link(g.space, player);
  q3_lag_forget(g, q3_num(g, player));
  return true;
}

void q3_triggers_touch(Q3Game& g, Q3Ent& self, Q3Ent& other) {
  if (self.touch == Q3Touch::hurt) return burn(g, self, other);
  if (!other.is_client) return;
  Q3Client& c = g.client_of(other);
  switch (self.touch) {
    case Q3Touch::multi:
      return set_off(g, self, other.s.number);
    case Q3Touch::push:
      return gc::q3_touch_jump_pad(c.ps, self.s.number, gc::q3_vec(self.s.origin2));
    case Q3Touch::teleport: {
      const bool barred =
          (self.spawn_flags & kForSpectators) && c.sess.team != gc::kQ3TeamSpectator;
      if (c.ps.move_type != gc::kQ3MoveDead && !barred) send_through(g, self, other);
      return;
    }
    default:
      return;
  }
}

void q3_triggers_use(Q3Game& g, Q3Ent& self, int32_t activator) {
  Q3Client* const user = q3_player(g, activator);
  switch (self.use) {
    case Q3Use::multi:
      return set_off(g, self, activator);
    case Q3Use::hurt:
      return self.r.linked ? q3_unlink(g.space, self) : q3_link(g.space, self);
    case Q3Use::timer:
      self.activator = activator;
      if (std::exchange(self.next_think, 0) == 0) tick(g, self);
      return;
    case Q3Use::push:
      return shove(g, self, activator);
    case Q3Use::give:
      if (activator >= 0) hand_over(g, self, g.ents[activator]);
      return;
    case Q3Use::remove_powerups:
      if (user) strip(g, *user);
      return;
    case Q3Use::delay:
      self.next_think = after_wait(g, self);
      self.think = Q3Think::delay;
      self.activator = activator;
      return;
    case Q3Use::score:
      if (activator >= 0) q3_add_score(g, g.ents[activator], self.r.origin, self.count);
      return;
    case Q3Use::print:
      return print_out(g, self, activator);
    case Q3Use::speaker:
      return sound_out(g, self, activator);
    case Q3Use::laser:
      self.activator = activator;
      return switch_laser(g, self, self.next_think <= 0);
    case Q3Use::teleporter:
      if (user) send_through(g, self, g.ents[activator]);
      return;
    case Q3Use::relay:
      return pass_on(g, self, activator);
    case Q3Use::kill:
      if (activator >= 0)
        q3_damage(
            g, g.ents[activator],
            {.damage = 100000, .means = gc::kQ3MeansTelefrag, .flags = kQ3DamageNoProtection});
      return;
    case Q3Use::shooter:
      return shoot(g, self);
    default:
      return;
  }
}

void q3_triggers_think(Q3Game& g, Q3Ent& e) {
  switch (e.think) {
    case Q3Think::multi_wait:
      e.next_think = 0;  // it may be set off again
      return;
    case Q3Think::always_fire:
      q3_use_targets(g, e, q3_num(g, e));
      return q3_free(g, e);
    case Q3Think::aim_at_target:
      return aim_pad(g, e);
    case Q3Think::timer:
      return tick(g, e);
    case Q3Think::delay:
      return q3_use_targets(g, e, e.activator);
    case Q3Think::laser_start:
      return ready_laser(g, e);
    case Q3Think::laser:
      return beam(g, e);
    case Q3Think::location_link:
      return number_places(g);
    case Q3Think::portal_locate:
      return find_camera(g, e);
    case Q3Think::shooter_finish:
      e.enemy = q3_pick_target(g, e.target);
      e.think = Q3Think::none;
      e.next_think = 0;
      return;
    default:
      return;
  }
}

// WHAT THE MAP'S CLASSES MAKE.

void q3_sp_nothing(Q3Game&, Q3Ent&) {}
void q3_sp_removed(Q3Game& g, Q3Ent& e) { q3_free(g, e); }
void q3_sp_place(Q3Game&, Q3Ent& e) { q3_set_origin(e, place_of(e)); }

void q3_sp_trigger_multiple(Q3Game& g, Q3Ent& e) {
  q3_spawn_float(g, "wait", "0.5", e.wait);
  q3_spawn_float(g, "random", "0", e.random);
  if (e.wait >= 0 && e.random >= e.wait) tame_variance(g, e);
  e.touch = Q3Touch::multi;
  e.use = Q3Use::multi;
  become_volume(g, e);
  q3_link(g.space, e);
}

void q3_sp_trigger_always(Q3Game& g, Q3Ent& e) {
  // Late enough that what it uses is there.
  think_in(g, e, Q3Think::always_fire, kAlwaysAfterMs);
}

void q3_sp_trigger_push(Q3Game& g, Q3Ent& e) {
  show_volume(g, e, gc::kQ3KindPushTrigger, true);
  e.touch = Q3Touch::push;
  think_in(g, e, Q3Think::aim_at_target, kQ3FrameMs);
  q3_link(g.space, e);
}

void q3_sp_target_push(Q3Game& g, Q3Ent& e) {
  if (e.speed == 0) e.speed = kPushSpeed;
  sh::Vec3f way;
  q3_take_facing(e, way);
  gc::q3_put(e.s.origin2, way * e.speed);
  const bool pad = e.spawn_flags & kBouncePadNoise;
  e.noise = q3_sound_index(g, pad ? kPadSound : "sound/misc/windfly.wav");
  if (q3_has(e.target)) {
    // Aimed like a pad, from the point it stands at.
    e.r.absmin = e.r.absmax = place_of(e);
    think_in(g, e, Q3Think::aim_at_target, kQ3FrameMs);
  }
  e.use = Q3Use::push;
}

void q3_sp_trigger_teleport(Q3Game& g, Q3Ent& e) {
  // One for spectators alone (the doors' own, made beside them) is never sent.
  show_volume(g, e, gc::kQ3KindTeleportTrigger, !(e.spawn_flags & kForSpectators));
  e.touch = Q3Touch::teleport;
  q3_link(g.space, e);
}

void q3_sp_trigger_hurt(Q3Game& g, Q3Ent& e) {
  become_volume(g, e);
  e.noise = q3_sound_index(g, "sound/world/electro.wav");
  e.touch = Q3Touch::hurt;
  if (!e.damage) e.damage = 5;
  if (e.spawn_flags & kHurtToggles) e.use = Q3Use::hurt;
  if (!(e.spawn_flags & kHurtStartsOff)) q3_link(g.space, e);
}

void q3_sp_timer(Q3Game& g, Q3Ent& e) {
  q3_spawn_float(g, "random", "1", e.random);
  q3_spawn_float(g, "wait", "1", e.wait);
  e.use = Q3Use::timer;
  e.think = Q3Think::timer;
  if (e.random >= e.wait) tame_variance(g, e);
  if (e.spawn_flags & kStartsOn) {
    e.next_think = g.level.time + kQ3FrameMs;
    e.activator = q3_num(g, e);
  }
  e.r.sv_flags = kQ3SvNoClient;
}

void q3_sp_target_give(Q3Game&, Q3Ent& e) { e.use = Q3Use::give; }
void q3_sp_target_remove_powerups(Q3Game&, Q3Ent& e) { e.use = Q3Use::remove_powerups; }
void q3_sp_target_print(Q3Game&, Q3Ent& e) { e.use = Q3Use::print; }
void q3_sp_target_relay(Q3Game&, Q3Ent& e) { e.use = Q3Use::relay; }
void q3_sp_target_kill(Q3Game&, Q3Ent& e) { e.use = Q3Use::kill; }

void q3_sp_target_delay(Q3Game& g, Q3Ent& e) {
  // `delay` is the key's older name.
  if (!q3_spawn_float(g, "delay", "0", e.wait)) q3_spawn_float(g, "wait", "1", e.wait);
  if (e.wait == 0) e.wait = 1;
  e.use = Q3Use::delay;
}

void q3_sp_target_score(Q3Game&, Q3Ent& e) {
  if (!e.count) e.count = 1;
  e.use = Q3Use::score;
}

void q3_sp_target_speaker(Q3Game& g, Q3Ent& e) {
  q3_spawn_float(g, "wait", "0", e.wait);
  q3_spawn_float(g, "random", "0", e.random);
  std::string_view noise;
  if (!q3_spawn_text(g, "noise", "NOSOUND", noise))
    return q3_fault(g, "a target_speaker in the map names no sound (its noise key is missing)");
  // A sound of the player's own model is played on whoever sets the speaker off.
  if (noise.starts_with('*')) e.spawn_flags |= kHeardAtUser;
  std::string file(noise);
  if (file.find(".wav") == std::string::npos) file += ".wav";
  file.resize(std::min(file.size(), kPathChars - 1));
  e.noise = q3_sound_index(g, file);
  // A speaker that repeats is all the client's: the sound, the wait and its variance in tenths.
  e.s.type = gc::kQ3KindSpeaker;
  e.s.event_parm = e.noise;
  e.s.frame = static_cast<int32_t>(e.wait * 10.0f);
  e.s.client = static_cast<int32_t>(e.random * 10.0f);
  if (e.spawn_flags & kLoopsFromStart) e.s.loop_sound = e.noise;
  e.use = Q3Use::speaker;
  if (e.spawn_flags & kHeardEverywhere) e.r.sv_flags |= kQ3SvBroadcast;
  std::ranges::copy(e.s.origin, e.s.pos.base);
  q3_link(g.space, e);  // so the server knows who is near enough to be told
}

void q3_sp_target_laser(Q3Game& g, Q3Ent& e) { think_in(g, e, Q3Think::laser_start, kQ3FrameMs); }

void q3_sp_target_teleporter(Q3Game& g, Q3Ent& e) {
  if (!q3_has(e.target_name)) q3_print(g, "Nothing in the map can use one of its teleporters.\n");
  e.use = Q3Use::teleporter;
}

void q3_sp_target_location(Q3Game& g, Q3Ent& e) {
  think_in(g, e, Q3Think::location_link, kNamesAfterMs);
  q3_set_origin(e, place_of(e));
}

void q3_sp_portal_surface(Q3Game& g, Q3Ent& e) {
  e.r.mins = e.r.maxs = {};
  q3_link(g.space, e);
  e.r.sv_flags = kQ3SvPortal;
  e.s.type = gc::kQ3KindPortal;
  if (q3_has(e.target))
    think_in(g, e, Q3Think::portal_locate, kQ3FrameMs);
  else
    std::ranges::copy(e.s.origin, e.s.origin2);  // a mirror
}

void q3_sp_portal_camera(Q3Game& g, Q3Ent& e) {
  e.r.mins = e.r.maxs = {};
  q3_link(g.space, e);
  float roll = 0;
  q3_spawn_float(g, "roll", "0", roll);
  e.s.client = static_cast<int32_t>(roll / gc::kQ3Turn * 256.0f);
}

void q3_sp_shooter_rocket(Q3Game& g, Q3Ent& e) { make_shooter(g, e, gc::kQ3RocketLauncher); }
void q3_sp_shooter_grenade(Q3Game& g, Q3Ent& e) { make_shooter(g, e, gc::kQ3GrenadeLauncher); }
void q3_sp_shooter_plasma(Q3Game& g, Q3Ent& e) { make_shooter(g, e, gc::kQ3PlasmaGun); }

}  // namespace shooters_edge::server
