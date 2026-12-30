// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// WHAT MOVES IN A QUAKE III ARENA MAP: doors, lifts, buttons, trains, and the brushes that turn,
// bob and swing.
//
// - **A frame's move** (`q3_run_mover`). A team's lead moves the whole team (the members do
//   nothing by themselves). Each part goes to where its trajectories put it this frame, and
//   takes along what rides it and shoves what is in its way: items, players and whatever falls.
//   Something that will not give way stops the whole team: everything moved this frame is put
//   back, every part's trajectory starts a frame later, and the lead's `blocked` is told what
//   was in the way. A part that swings or bobs is never stopped: it crushes instead. A move
//   that ran its time out calls the part's `reached`.
// - **Carried or shoved** (the kit's push, `gen3/push.hpp`, over `Q3Pushes`): moved by the part's
// own move plus the shift its turn gives a
//   point at that arm; a player's view turns with it. If the new place is inside something, it
//   is put back, and that is fine too when the old place is free.
// - **Two ends** (`Q3MoverAt`): a door, a lift and a button rest at `pos1`, go to `pos2` when
//   used, wait there, and go back. A whole team changes state together. Used on its way back it
//   turns round as far from its end as it had come. A door's own field of touch is made a frame
//   into the map, round its whole team, 120 units deeper along its thinnest side; a spectator
//   who touches it is put through a shut door.
// - **A train** goes from corner to corner (`path_corner`), each naming the next among what it
//   targets, at the corner's speed or its own, waiting at a corner that says so.
// - **A secret door** (another game's map's, `q3_foreign_map.hpp`): shut and still until it is
//   shot (or used, when it has a name), it goes aside by its own width, or down by its height,
//   rests, goes along its facing by its own length, waits there, and comes back the way it went.
//   What is in its way is hurt, and it presses on.
// - **A mover starts** (`init_mover`) linked at `pos1`, which only the two-ended classes set: the
//   others are put at their map place afterwards without being linked again, as the rules always
//   did.
// - **Area portals**: a door's lead opening and shutting is put in `Q3Game::portals` for the
//   server, which owns what areas see each other.
//
// ge:summary Quake III Arena's movers: the team push, doors, lifts, buttons, trains, turners
// ge:keywords q3 q3-movers mover-push mover-team blocked crush binary-mover door plat button train
// ge:keywords path-corner rotating bobbing pendulum static door-trigger plat-trigger area-portal
// ge:keywords constant-light mover-state match-team reached func_door_secret secret-door
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>

#include "gen3/push.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kDoorStartsOpen = 1, kDoorCrushes = 4, kTrainStopsWhenBlocked = 4;
constexpr int32_t kTurnsOnRoll = 4, kTurnsOnPitch = 8, kBobsOnX = 1, kBobsOnY = 2;
constexpr int32_t kUseLeadMs = 50;       // a used mover starts this far on
constexpr int32_t kLiftHeldMs = 1000;    // a living rider keeps a lift up this much longer
constexpr int32_t kCrushDamage = 99999;  // what a swinging or bobbing part does to what blocks it
// A secret door's: aside to the left, aside by going down, shot open though it has a name.
constexpr int32_t kSecretShotToo = 1, kSecretLeft = 2, kSecretDown = 4;
constexpr int32_t kSecretRestMs = 1000;  // between its two ways
constexpr float kSecretSpeed = 50;
constexpr float kDoorFieldDepth = 120, kPastDoor = 10;
constexpr float kLiftFieldInset = 33, kLiftFieldAbove = 8;
constexpr int kYaw = 1;

constexpr float mag(float v) { return v < 0 ? -v : v; }
std::string where(sh::Vec3f v) {
  const auto whole = [](float f) { return std::to_string(static_cast<int32_t>(f)); };
  return "(" + whole(v.x) + " " + whole(v.y) + " " + whole(v.z) + ")";
}

template <class Fn>
void each_part(Q3Game& g, Q3Ent& lead, Fn&& fn) {
  for (int32_t n = q3_num(g, lead); n >= 0; n = g.ents[n].team_chain) fn(g.ents[n]);
}
// A team's lead, or a mover on no team.
bool leads(const Q3Game& g, const Q3Ent& e) {
  return e.team_master < 0 || e.team_master == q3_num(g, e);
}
void sound(Q3Game& g, Q3Ent& e, int32_t index) {
  if (index) q3_add_event(g, e, gc::kQ3EvGeneralSound, index);
}
void crush(Q3Game& g, Q3Ent& victim, const Q3Ent& by, int32_t damage) {
  const int32_t n = q3_num(g, by);
  q3_damage(g, victim,
            {.damage = damage, .means = gc::kQ3MeansCrush, .inflictor = n, .attacker = n});
}

// THE PUSH: the kit's (gen3/push.hpp), over the rules' places.

void door_blocked(Q3Game& g, Q3Ent& door, Q3Ent& other);

struct Q3Pushes {
  Q3Game& g;
  static float* place(Q3Game& g, Q3Ent& e) {
    return e.is_client ? g.client_of(e).ps.origin : e.s.pos.base;
  }
  bool pushable(Q3Ent& check, const Q3Ent& pusher, sh::Vec3f by) {
    if (q3_mine_meets_mover(g, check, pusher, by)) return false;
    const int32_t kind = check.s.type;
    return check.physics_object || kind == gc::kQ3KindPlayer || kind == gc::kQ3KindItem;
  }
  sh::Vec3f body_at(const Q3Ent& e) const {
    return gc::q3_vec(e.is_client ? g.client_of(e).ps.origin : e.s.pos.base);
  }
  void body_push(Q3Ent& e, sh::Vec3f move, sh::Vec3f shift) {
    const sh::Vec3f from = body_at(e);
    gc::q3_put(e.s.pos.base, gc::q3_vec(e.s.pos.base) + move + shift);
    if (e.is_client) gc::q3_put(g.client_of(e).ps.origin, from + move + shift);
  }
  void body_put(Q3Ent& e, sh::Vec3f at) {
    gc::q3_put(e.s.pos.base, at);
    if (e.is_client) gc::q3_put(g.client_of(e).ps.origin, at);
  }
  int32_t turn_view(Q3Ent& e, float yaw) {
    if (!e.is_client) return 0;
    int32_t& turn = g.client_of(e).ps.delta_angles[kYaw];
    const int32_t was = turn;
    turn += gc::q3_angle_to_short(yaw);  // his view turns with it
    return was;
  }
  void set_view_turn(Q3Ent& e, int32_t turn) {
    if (e.is_client) g.client_of(e).ps.delta_angles[kYaw] = turn;
  }
  static int32_t clip_mask(const Q3Ent& e) { return e.clip_mask ? e.clip_mask : gc::kQ3MaskSolid; }
  static int32_t ground_of(const Q3Ent& e) { return e.s.ground_entity; }
  static void lose_ground(Q3Ent& e) { e.s.ground_entity = -1; }
  static bool stops(const Q3Ent& pusher) { return (pusher.s.flags & gc::kQ3EfMoverStop) != 0; }
  // A part that swings or bobs is never stopped.
  static bool crushes(const Q3Ent& pusher) {
    return pusher.s.pos.kind == gc::kQ3TrSine || pusher.s.apos.kind == gc::kQ3TrSine;
  }
  void crush(Q3Ent& victim, Q3Ent& by) { server::crush(g, victim, by, kCrushDamage); }
  void fault(const char* what) { q3_fault(g, what); }
  int32_t next_part(const Q3Ent& e) const { return e.team_chain; }
  void part_move(const Q3Ent& part, sh::Vec3f& move, sh::Vec3f& amove) const {
    amove = gc::q3_at(part.s.apos, g.level.time) - part.r.angles;
    move = gc::q3_at(part.s.pos, g.level.time) - part.r.origin;
  }
  // The whole team loses the frame.
  void lose_frame(Q3Ent& part) {
    const int32_t lost = g.level.time - g.level.previous_time;
    for (gc::Q3Trajectory* path : {&part.s.pos, &part.s.apos}) path->time += lost;
    part.r.angles = gc::q3_at(part.s.apos, g.level.time);
    part.r.origin = gc::q3_at(part.s.pos, g.level.time);
    q3_link(g.space, part);
  }
  void blocked(Q3Ent& lead, Q3Ent& obstacle) {
    if (lead.blocked == Q3Blocked::door) door_blocked(g, lead, obstacle);
  }
};
using Q3Push = ge::gen3::Push<Q3SpaceGame, Q3Pushes>;

// TWO ENDS.

// Puts `e` in state `at` as of `since`: at rest at an end, or on its way from one to the other
// in its path's duration.
void set_state(Q3Game& g, Q3Ent& e, Q3MoverAt at, int32_t since) {
  const bool resting = at == Q3MoverAt::first || at == Q3MoverAt::second;
  const bool from_first = at == Q3MoverAt::first || at == Q3MoverAt::to_second;
  const sh::Vec3f from = from_first ? e.pos1 : e.pos2;
  gc::Q3Trajectory& path = e.s.pos;
  e.mover_at = at;
  path.kind = resting ? gc::kQ3TrStationary : gc::kQ3TrLinearStop;
  path.time = since;
  gc::q3_put(path.base, from);
  if (!resting) {
    const float per_second = 1000.0f / static_cast<float>(path.duration);
    gc::q3_put(path.delta, ((from_first ? e.pos2 : e.pos1) - from) * per_second);
  }
  e.r.origin = gc::q3_at(path, g.level.time);
  q3_link(g.space, e);
}

void match_team(Q3Game& g, Q3Ent& lead, Q3MoverAt at, int32_t since) {
  each_part(g, lead, [&](Q3Ent& part) { set_state(g, part, at, since); });
}

int32_t after_wait(const Q3Game& g, const Q3Ent& e) {
  return static_cast<int32_t>(static_cast<float>(g.level.time) + e.wait);
}

void use_mover(Q3Game& g, Q3Ent& used, int32_t activator) {
  Q3Ent& e = used.flags & kQ3FlTeamSlave ? g.ents[used.team_master] : used;
  const int32_t now = g.level.time;
  e.activator = activator;
  switch (e.mover_at) {
    case Q3MoverAt::first:
      match_team(g, e, Q3MoverAt::to_second, now + kUseLeadMs);
      sound(g, e, e.sound_to_second);
      e.s.loop_sound = e.sound_loop;
      if (leads(g, e)) g.portals.push_back({q3_num(g, e), true});
      return;
    case Q3MoverAt::second:
      e.next_think = after_wait(g, e);  // it stays a while longer
      return;
    case Q3MoverAt::to_first:
    case Q3MoverAt::to_second: {
      // Turned round: as far from the end it now makes for as it had come from it.
      const bool was_returning = e.mover_at == Q3MoverAt::to_first;
      const int32_t whole = e.s.pos.duration;
      const int32_t left = whole - std::min(now - e.s.pos.time, whole);
      match_team(g, e, was_returning ? Q3MoverAt::to_second : Q3MoverAt::to_first, now - left);
      return sound(g, e, was_returning ? e.sound_to_second : e.sound_to_first);
    }
  }
}

// A two-ended mover's move ran out: it rests at the end it made for.
void arrive(Q3Game& g, Q3Ent& e) {
  e.s.loop_sound = e.sound_loop;
  switch (e.mover_at) {
    case Q3MoverAt::to_second:
      set_state(g, e, Q3MoverAt::second, g.level.time);
      sound(g, e, e.sound_second);
      e.think = Q3Think::mover_return;
      e.next_think = after_wait(g, e);
      if (e.activator < 0) e.activator = q3_num(g, e);
      return q3_use_targets(g, e, e.activator);
    case Q3MoverAt::to_first:
      set_state(g, e, Q3MoverAt::first, g.level.time);
      sound(g, e, e.sound_first);
      if (leads(g, e)) g.portals.push_back({q3_num(g, e), false});
      return;
    default:
      return q3_fault(g, "a mover of class " + std::string(e.class_name) +
                             " arrived while at rest: the rules are broken");
  }
}

// A SECRET DOOR.

// Its ways, counted in `count`: at home, aside, along, back beside its place, home again.
enum SecretWay : int32_t { kSecretHome, kSecretAside, kSecretAlong, kSecretBack, kSecretIn };

// It sets off on its next way: from where it rests to that way's end.
void secret_leg(Q3Game& g, Q3Ent& e) {
  const int32_t way = ++e.count;
  const sh::Vec3f from = gc::q3_vec(e.s.pos.base);
  const sh::Vec3f to = way == kSecretAlong ? e.pos3 : way == kSecretIn ? e.pos1 : e.pos2;
  gc::Q3Trajectory& path = e.s.pos;
  path.kind = gc::kQ3TrLinearStop;
  path.time = g.level.time;
  path.duration = std::max(1, static_cast<int32_t>(sh::length(to - from) * 1000 / e.speed));
  gc::q3_put(path.delta, (to - from) * (1000.0f / static_cast<float>(path.duration)));
  sound(g, e, e.sound_to_second);
}

void secret_use(Q3Game& g, Q3Ent& e, int32_t activator) {
  if (e.count != kSecretHome) return;
  e.activator = activator;
  e.mover_at = Q3MoverAt::to_second;
  q3_use_targets(g, e, activator);
  secret_leg(g, e);
}

// A way's end: it rests, for good where its wait says so, and at home may be shot again.
void secret_arrive(Q3Game& g, Q3Ent& e) {
  gc::Q3Trajectory& path = e.s.pos;
  gc::q3_put(path.base, e.count == kSecretAlong ? e.pos3
                        : e.count == kSecretIn  ? e.pos1
                                                : e.pos2);
  path.kind = gc::kQ3TrStationary;
  path.time = g.level.time;
  e.r.origin = gc::q3_vec(path.base);
  q3_link(g.space, e);
  sound(g, e, e.sound_second);
  if (e.count == kSecretIn) {
    e.count = kSecretHome;
    e.mover_at = Q3MoverAt::first;
    return;
  }
  if (e.count == kSecretAlong && e.wait < 0) return;
  e.think = Q3Think::secret_next;
  e.next_think = e.count == kSecretAlong ? after_wait(g, e) : g.level.time + kSecretRestMs;
}

// A TRAIN.

// The train is at a corner: it sets off for the next one, or stops where the track ends.
void next_leg(Q3Game& g, Q3Ent& train) {
  if (train.next_train < 0) return;
  Q3Ent& corner = g.ents[train.next_train];
  const int32_t onward = corner.next_train;
  if (onward < 0) return;
  q3_use_targets(g, corner, -1);
  train.next_train = onward;
  train.pos2 = gc::q3_vec(g.ents[onward].s.origin);
  train.pos1 = gc::q3_vec(corner.s.origin);
  const float speed = std::max(corner.speed != 0 ? corner.speed : train.speed, 1.0f);
  const float way = sh::length(train.pos2 - train.pos1);
  train.s.loop_sound = corner.sound_loop;
  train.s.pos.duration = static_cast<int32_t>(way * 1000 / speed);
  set_state(g, train, Q3MoverAt::to_second, g.level.time);
  if (corner.wait == 0) return;
  // It waits at the corner first.
  train.s.pos.kind = gc::kQ3TrStationary;
  train.think = Q3Think::train_next;
  train.next_think = static_cast<int32_t>(static_cast<float>(g.level.time) + corner.wait * 1000);
}

// A frame into the map: every corner of the train's track is given its next, the first path
// corner among what it targets, until the track closes: at its first corner, or at a later one it
// comes round to (a run-in to a loop), or at one another train's track has laid.
void lay_track(Q3Game& g, Q3Ent& train) {
  const int32_t first = q3_find_target_name(g, -1, train.target);
  train.next_train = first;
  if (first < 0)
    return q3_print(g, "The train at " + where(train.r.absmin) + " makes for " +
                           std::string(train.target) + ", which nothing is named.\n");
  int32_t at = first;
  while (g.ents[at].next_train < 0) {
    Q3Ent& corner = g.ents[at];
    const std::string here = "The train corner at " + where(gc::q3_vec(corner.s.origin));
    if (!q3_has(corner.target)) return q3_print(g, here + " names no next corner.\n");
    int32_t next = -1;
    do {
      next = q3_find_target_name(g, next, corner.target);
      if (next < 0) return q3_print(g, here + " targets nothing that is a path corner.\n");
    } while (g.ents[next].class_name != "path_corner");
    at = corner.next_train = next;
  }
  next_leg(g, train);
}

// DOORS AND LIFTS.

// What a door or a lift does to what will not give way: a flag goes home, another thing is
// removed, a player is hurt, and the door (unless it crushes) goes back the way it came.
void door_blocked(Q3Game& g, Q3Ent& door, Q3Ent& other) {
  if (other.is_client) {
    if (door.damage) crush(g, other, door, door.damage);
    if (!(door.spawn_flags & kDoorCrushes)) use_mover(g, door, other.s.number);
    return;
  }
  const bool flag =
      other.s.type == gc::kQ3KindItem && gc::q3_items(true)[other.item].kind == gc::kQ3ItemTeam;
  if (flag) return q3_team_flag_home(g, other);
  q3_temp_entity(g, gc::q3_vec(other.s.origin), gc::kQ3EvItemPop);
  q3_free(g, other);
}

// A door's team is all there: its field of touch is made round all of it, deeper along its
// thinnest side, and every part can be shot.
void make_door_field(Q3Game& g, Q3Ent& door) {
  sh::Vec3f mins = door.r.absmin, maxs = door.r.absmax;
  each_part(g, door, [&](Q3Ent& part) {
    part.take_damage = true;
    for (int i = 0; i < 3; ++i) {
      mins[i] = std::min({mins[i], part.r.absmin[i], part.r.absmax[i]});
      maxs[i] = std::max({maxs[i], part.r.absmin[i], part.r.absmax[i]});
    }
  });
  int thin = 0;
  for (int i = 1; i < 3; ++i)
    if (maxs[i] - mins[i] < maxs[thin] - mins[thin]) thin = i;
  mins[thin] -= kDoorFieldDepth;
  maxs[thin] += kDoorFieldDepth;

  Q3Ent& field = q3_spawn(g);
  field.class_name = "door_trigger";
  field.touch = Q3Touch::door_trigger;
  field.parent = q3_num(g, door);
  field.count = thin;
  field.r.contents = gc::kQ3Trigger;
  field.r.mins = mins;
  field.r.maxs = maxs;
  q3_link(g.space, field);
  match_team(g, door, door.mover_at, g.level.time);
}

// A spectator at a shut door's field is put just past its other side, facing on.
void pass_spectator(Q3Game& g, const Q3Ent& field, Q3Ent& who) {
  const sh::Vec3f lo = field.r.absmin, hi = field.r.absmax;
  const int across = field.count;
  const float at = who.s.origin[across];
  const bool from_low = !(mag(at - hi[across]) < mag(at - lo[across]));
  sh::Vec3f to = (lo + hi) * 0.5f, facing;
  facing[across] = from_low ? 1.0f : -1.0f;
  to[across] = from_low ? hi[across] + kPastDoor : lo[across] - kPastDoor;
  q3_teleport_player(g, who, to, gc::q3_to_angles(facing));
}

// A lift without a name gets a field through its low place that sends it up.
void make_lift_field(Q3Game& g, Q3Ent& lift) {
  const sh::Vec3f low = lift.pos1 + lift.r.mins, high = lift.pos1 + lift.r.maxs;
  sh::Vec3f mins = {low.x + kLiftFieldInset, low.y + kLiftFieldInset, low.z};
  sh::Vec3f maxs = {high.x - kLiftFieldInset, high.y - kLiftFieldInset, high.z + kLiftFieldAbove};
  for (int i = 0; i < 2; ++i) {
    if (maxs[i] > mins[i]) continue;
    // Too narrow for the inset: a unit at its middle.
    mins[i] = lift.pos1[i] + (lift.r.mins[i] + lift.r.maxs[i]) * 0.5f;
    maxs[i] = mins[i] + 1;
  }
  Q3Ent& field = q3_spawn(g);
  field.class_name = "plat_trigger";
  field.parent = q3_num(g, lift);
  field.touch = Q3Touch::plat_center;
  field.r.maxs = maxs;
  field.r.mins = mins;
  field.r.contents = gc::kQ3Trigger;
  q3_link(g.space, field);
}

// WHAT A MAP'S MOVER STARTS AS.

// A mover may glow: the map's `color` (0 to 1 a part) and `light` (kept as a quarter), each cut
// to a whole number of at most 255 and packed a byte each.
void glow(Q3Game& g, Q3Ent& e) {
  float light = 0, colour[3] = {};
  std::string_view colour_text;
  const bool lit = q3_spawn_float(g, "light", "100", light);
  const bool tinted = q3_spawn_text(g, "color", "1 1 1", colour_text);
  if (!lit && !tinted) return;
  ge::gen3::scan_floats(colour_text, colour);
  uint32_t packed = 0;
  int shift = 0;
  for (const float part : {colour[0] * 255, colour[1] * 255, colour[2] * 255, light / 4}) {
    packed |= static_cast<uint32_t>(std::min(static_cast<int32_t>(part), 255)) << shift;
    shift += 8;
  }
  e.s.constant_light = static_cast<int32_t>(packed);
}

// Every mover's start: at rest at `pos1` and linked there, its way to `pos2` timed by its
// speed, used and arriving as a two-ended mover until its class says otherwise.
void init_mover(Q3Game& g, Q3Ent& e) {
  gc::Q3EntityState& s = e.s;
  if (q3_has(e.model2)) s.model2 = q3_model_index(g, e.model2);
  if (std::string_view noise; q3_spawn_text(g, "noise", "100", noise))
    s.loop_sound = q3_sound_index(g, noise);
  glow(g, e);
  e.mover_at = Q3MoverAt::first;
  e.reached = Q3Reached::mover;
  e.use = Q3Use::mover;
  s.type = gc::kQ3KindMover;
  e.r.sv_flags = kQ3SvUseCurrentOrigin;
  e.r.origin = e.pos1;
  q3_link(g.space, e);

  if (e.speed == 0) e.speed = 100;
  const sh::Vec3f way = e.pos2 - e.pos1;
  gc::Q3Trajectory& path = s.pos;
  path.kind = gc::kQ3TrStationary;
  path.duration = std::max(1, static_cast<int32_t>(sh::length(way) * 1000 / e.speed));
  gc::q3_put(path.delta, way * e.speed);
  gc::q3_put(path.base, e.pos1);
}

// A mover with no two ends stays at its map place (not linked again here).
void rest_at_map_place(Q3Ent& e) {
  e.r.origin = gc::q3_vec(e.s.origin);
  std::ranges::copy(e.s.origin, e.s.pos.base);
}

void wear_sounds(Q3Game& g, Q3Ent& e, std::string_view moving, std::string_view stopping) {
  e.sound_to_second = e.sound_to_first = q3_sound_index(g, moving);
  e.sound_first = e.sound_second = q3_sound_index(g, stopping);
}

// A door's or a button's two ends: its map place, and its own depth along its facing, less
// `lip`, on from there.
void slide_ends(Q3Game& g, Q3Ent& e, std::string_view usual_lip) {
  float lip = 0;
  q3_spawn_float(g, "lip", usual_lip, lip);
  q3_wear_inline_model(g, e);
  q3_take_facing(e, e.move_dir);
  const sh::Vec3f size = e.r.maxs - e.r.mins;
  const sh::Vec3f& way = e.move_dir;
  const float depth = mag(way.x) * size.x + mag(way.y) * size.y + mag(way.z) * size.z - lip;
  e.pos1 = gc::q3_vec(e.s.origin);
  e.pos2 = sh::mad(e.pos1, depth, way);
}

void default_to(float& value, float usual) {
  if (value == 0) value = usual;
}

}  // namespace

void q3_run_mover(Q3Game& g, Q3Ent& lead) {
  if (lead.flags & kQ3FlTeamSlave) return;
  const Q3Level& level = g.level;
  const auto at_rest = [](const Q3Ent& e) {
    return e.s.pos.kind == gc::kQ3TrStationary && e.s.apos.kind == gc::kQ3TrStationary;
  };
  if (!at_rest(lead)) {
    // Every part must be able to move before any `reached` runs.
    Q3Pushes pushes{g};
    Q3Push push(g.space, g.ents, pushes);
    if (ge::gen3::push_team(push, lead)) {
      each_part(g, lead, [&](Q3Ent& part) {
        const gc::Q3Trajectory& path = part.s.pos;
        if (path.kind != gc::kQ3TrLinearStop || level.time < path.time + path.duration) return;
        if (part.reached == Q3Reached::mover) arrive(g, part);
        if (part.reached == Q3Reached::train) next_leg(g, part);
        if (part.reached == Q3Reached::secret_door) secret_arrive(g, part);
      });
    }
  }
  q3_run_think(g, lead);
}

void q3_movers_use(Q3Game& g, Q3Ent& self, int32_t activator) {
  if (self.use == Q3Use::secret_door) return secret_use(g, self, activator);
  use_mover(g, self, activator);
}

void q3_movers_think(Q3Game& g, Q3Ent& e) {
  switch (e.think) {
    case Q3Think::mover_return:
      match_team(g, e, Q3MoverAt::to_first, g.level.time);
      e.s.loop_sound = e.sound_loop;
      return sound(g, e, e.sound_to_first);
    case Q3Think::mover_match_team:
      return match_team(g, e, e.mover_at, g.level.time);
    case Q3Think::mover_spawn_trigger:
      return make_door_field(g, e);
    case Q3Think::train_setup:
      return lay_track(g, e);
    case Q3Think::secret_next:
      return secret_leg(g, e);
    case Q3Think::train_next:  // the wait at a corner is over
      e.s.pos.kind = gc::kQ3TrLinearStop;
      e.s.pos.time = g.level.time;
      return;
    default:
      return;
  }
}

void q3_movers_touch(Q3Game& g, Q3Ent& self, Q3Ent& other) {
  const Q3Client* who = other.is_client ? &g.client_of(other) : nullptr;
  const int32_t by = other.s.number;
  switch (self.touch) {
    case Q3Touch::door_trigger: {
      Q3Ent& door = g.ents[self.parent];
      const bool opening = door.mover_at == Q3MoverAt::to_second;
      if (!who || who->sess.team != gc::kQ3TeamSpectator) {
        if (!opening) use_mover(g, door, by);
      } else if (!opening && door.mover_at != Q3MoverAt::second) {
        pass_spectator(g, self, other);
      }
      return;
    }
    case Q3Touch::plat_center:
      if (Q3Ent& lift = g.ents[self.parent]; who && lift.mover_at == Q3MoverAt::first)
        use_mover(g, lift, by);
      return;
    case Q3Touch::plat:
      if (who && who->ps.stats[gc::kQ3StatHealth] > 0 && self.mover_at == Q3MoverAt::second)
        self.next_think = g.level.time + kLiftHeldMs;
      return;
    case Q3Touch::button:
      if (who && self.mover_at == Q3MoverAt::first) use_mover(g, self, by);
      return;
    default:
      return;
  }
}

void q3_sp_door(Q3Game& g, Q3Ent& e) {
  wear_sounds(g, e, "sound/movers/doors/dr1_strt.wav", "sound/movers/doors/dr1_end.wav");
  default_to(e.speed, 400);
  default_to(e.wait, 2);
  e.wait *= 1000;
  e.blocked = Q3Blocked::door;
  q3_spawn_int(g, "dmg", "2", e.damage);
  slide_ends(g, e, "8");
  if (e.spawn_flags & kDoorStartsOpen) std::swap(e.pos1, e.pos2);
  init_mover(g, e);
  e.next_think = g.level.time + kQ3FrameMs;
  if (e.flags & kQ3FlTeamSlave) return;
  e.take_damage |= e.health != 0;
  // One the map names, or that must be shot open, gets no field of touch.
  const bool own_field = !q3_has(e.target_name) && !e.health;
  e.think = own_field ? Q3Think::mover_spawn_trigger : Q3Think::mover_match_team;
}

void q3_sp_secret_door(Q3Game& g, Q3Ent& e) {
  wear_sounds(g, e, "sound/movers/doors/dr1_strt.wav", "sound/movers/doors/dr1_end.wav");
  const int32_t flags = e.spawn_flags;
  e.speed = kSecretSpeed;
  default_to(e.wait, 5);
  if (e.wait > 0) e.wait *= 1000;
  if (!e.damage) e.damage = 2;
  const sh::ViewAxes faces = gc::q3_view_axes(e.s.angles);
  gc::q3_put(e.s.angles, {});
  q3_wear_inline_model(g, e);
  const sh::Vec3f size = e.r.maxs - e.r.mins;
  const auto deep = [&size](const sh::Vec3f& way) {
    return mag(way.x) * size.x + mag(way.y) * size.y + mag(way.z) * size.z;
  };
  const sh::Vec3f aside = flags & kSecretDown   ? faces.up * -1.0f
                          : flags & kSecretLeft ? faces.right * -1.0f
                                                : faces.right;
  float width = 0, length = 0;
  if (!q3_spawn_float(g, "t_width", "0", width) || width == 0) width = deep(aside);
  if (!q3_spawn_float(g, "t_length", "0", length) || length == 0) length = deep(faces.forward);
  e.pos1 = gc::q3_vec(e.s.origin);
  e.pos2 = sh::mad(e.pos1, width, aside);
  e.pos3 = sh::mad(e.pos2, length, faces.forward);
  init_mover(g, e);
  e.use = Q3Use::secret_door;
  e.reached = Q3Reached::secret_door;
  e.blocked = Q3Blocked::door;
  e.spawn_flags = kDoorCrushes;  // it never turns round
  e.take_damage = !q3_has(e.target_name) || (flags & kSecretShotToo) != 0;
}

void q3_sp_plat(Q3Game& g, Q3Ent& e) {
  wear_sounds(g, e, "sound/movers/plats/pt1_strt.wav", "sound/movers/plats/pt1_end.wav");
  float lip = 0, height = 0;
  q3_spawn_float(g, "lip", "8", lip);
  q3_spawn_float(g, "speed", "200", e.speed);
  q3_spawn_int(g, "dmg", "2", e.damage);
  e.wait = 1000;
  gc::q3_put(e.s.angles, {});
  q3_wear_inline_model(g, e);
  if (!q3_spawn_float(g, "height", "0", height)) height = (e.r.maxs.z - e.r.mins.z) - lip;
  // It is drawn up: it rests `height` below its map place.
  e.pos1 = e.pos2 = gc::q3_vec(e.s.origin);
  e.pos1.z -= height;
  init_mover(g, e);
  e.parent = q3_num(g, e);
  e.blocked = Q3Blocked::door;
  e.touch = Q3Touch::plat;
  if (!q3_has(e.target_name)) make_lift_field(g, e);
}

void q3_sp_button(Q3Game& g, Q3Ent& e) {
  e.sound_to_second = q3_sound_index(g, "sound/movers/switches/butn2.wav");
  default_to(e.wait, 1);
  default_to(e.speed, 40);
  e.wait *= 1000;
  slide_ends(g, e, "4");
  // Pressed by a touch, or by a shot when it has health.
  if (e.health)
    e.take_damage = true;
  else
    e.touch = Q3Touch::button;
  init_mover(g, e);
}

void q3_sp_path_corner(Q3Game& g, Q3Ent& e) {
  if (q3_has(e.target_name)) return;
  q3_print(
      g, "The path corner at " + where(gc::q3_vec(e.s.origin)) + " has no name: it is removed.\n");
  q3_free(g, e);
}

void q3_sp_train(Q3Game& g, Q3Ent& e) {
  gc::q3_put(e.s.angles, {});
  default_to(e.speed, 100);
  if (e.spawn_flags & kTrainStopsWhenBlocked)
    e.damage = 0;
  else if (!e.damage)
    e.damage = 2;
  if (!q3_has(e.target)) {
    q3_print(g, "The train at " + where(e.r.absmin) + " has no target: it is removed.\n");
    return q3_free(g, e);
  }
  q3_wear_inline_model(g, e);
  init_mover(g, e);
  e.reached = Q3Reached::train;
  // Its corners are found a frame into the map, when they are all there.
  e.think = Q3Think::train_setup;
  e.next_think = g.level.time + kQ3FrameMs;
}

void q3_sp_static(Q3Game& g, Q3Ent& e) {
  q3_wear_inline_model(g, e);
  init_mover(g, e);
  rest_at_map_place(e);
}

void q3_sp_rotating(Q3Game& g, Q3Ent& e) {
  default_to(e.speed, 100);
  if (!e.damage) e.damage = 2;
  const int32_t flags = e.spawn_flags;
  gc::Q3Trajectory& turn = e.s.apos;
  turn.kind = gc::kQ3TrLinear;
  turn.delta[flags & kTurnsOnRoll ? 2 : flags & kTurnsOnPitch ? 0 : kYaw] = e.speed;
  q3_wear_inline_model(g, e);
  init_mover(g, e);
  rest_at_map_place(e);
  e.r.angles = gc::q3_vec(turn.base);
  q3_link(g.space, e);
}

void q3_sp_bobbing(Q3Game& g, Q3Ent& e) {
  float phase = 0, height = 0;
  q3_spawn_float(g, "phase", "0", phase);
  q3_spawn_float(g, "height", "32", height);
  q3_spawn_float(g, "speed", "4", e.speed);  // seconds a bob
  q3_spawn_int(g, "dmg", "2", e.damage);
  q3_wear_inline_model(g, e);
  init_mover(g, e);
  rest_at_map_place(e);
  const int32_t flags = e.spawn_flags;
  gc::Q3Trajectory& path = e.s.pos;
  path.kind = gc::kQ3TrSine;
  path.duration = static_cast<int32_t>(e.speed * 1000);
  path.time = static_cast<int32_t>(static_cast<float>(path.duration) * phase);
  path.delta[flags & kBobsOnX ? 0 : flags & kBobsOnY ? 1 : 2] = height;
}

void q3_sp_pendulum(Q3Game& g, Q3Ent& e) {
  float phase = 0, reach = 0;
  q3_spawn_float(g, "phase", "0", phase);
  q3_spawn_float(g, "speed", "30", reach);  // degrees each way
  q3_spawn_int(g, "dmg", "2", e.damage);
  q3_wear_inline_model(g, e);
  // It beats as a rod of its length below the pivot hangs in the match's gravity.
  const float rod = std::max(mag(e.r.mins.z), 8.0f);
  const float beats = 1 / (gc::kQ3Pi * 2) * sh::root_of(g.set.gravity / (3 * rod));
  init_mover(g, e);
  rest_at_map_place(e);
  gc::Q3Trajectory& turn = e.s.apos;
  turn.kind = gc::kQ3TrSine;
  turn.duration = static_cast<int32_t>(1000 / beats);
  turn.time = static_cast<int32_t>(static_cast<float>(turn.duration) * phase);
  turn.delta[2] = reach;
  std::ranges::copy(e.s.angles, turn.base);
}

}  // namespace shooters_edge::server
