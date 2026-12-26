// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The physics frame's rules in their order (physics.hpp states them).
//
// ge:summary The physics frame: thinking, the toss, the step's fly-move, noclip and water
// ge:keywords physics_frame run_entity run_think physics_toss physics_step fly_move push_entity
// ge:keywords gravity bound_velocity check_water_transition run_new_missile
// ge:skill shooter
// ge:test tests/shooter_physics_test.cpp tests/shooter_toss_recording_test.cpp
#include "shooter/physics.hpp"

#include "shooter/client.hpp"
#include "shooter/push.hpp"
#include "shooter/slide.hpp"
#include "shooter/trace.hpp"

namespace ge::shooter {

namespace {

constexpr double kFloorZ = 0.7;    // a plane whose normal z is above this is a floor
constexpr float kBounceRest = 60;  // a bouncing thing rests on a floor below this speed up
constexpr float kBounce = 1.5f;    // a bouncing thing's rebound
constexpr int kMaxBumps = 4;
constexpr int kMaxPlanes = 5;

Edict& ent(Server& sv, int e) { return sv.edicts[static_cast<size_t>(e)]; }
// To read alone: an entity passed over leaves no mark (edict_pool.hpp).
const Edict& read(const Server& sv, int e) { return sv.edicts[static_cast<size_t>(e)]; }

// velocity.z -= factor x sv_gravity x dt: the product in float, times dt in double, the
// difference in double rounded to float.
void add_gravity(Server& sv, Edict& ed, double dt) {
  const float factor = ed.gravity != 0 ? ed.gravity : 1.0f;
  const float g = factor * sv.set.move.gravity;
  ed.velocity.z = static_cast<float>(static_cast<double>(ed.velocity.z) - g * dt);
}

int trace_kind(const Edict& ed) {
  if (ed.movetype == kMovetypeFlyMissile || ed.movetype == kMovetypeBounceMissile)
    return kTraceMissile;
  if (ed.solid == kSolidTrigger || ed.solid == kSolidNot) return kTraceNoMonsters;
  return kTraceNormal;
}

}  // namespace

HullTrace push_entity(Server& sv, int e, Vec3f push) {
  if (sv.set.physics != nullptr) return sv.set.physics->push_entity(sv, e, push);
  Edict& ed = ent(sv, e);
  const Vec3f end = ed.origin + push;
  const bool lag = sv.lag_push != nullptr && sv.lag_push(sv.lag_push_ctx, sv, e, true);
  const HullTrace tr = trace_move(sv, ed.origin, ed.mins, ed.maxs, end, trace_kind(ed), e);
  if (lag) sv.lag_push(sv.lag_push_ctx, sv, e, false);
  ed.origin = tr.endpos;
  link_edict(sv, e, true);
  if (tr.ent >= 0) impact(sv, e, tr.ent);
  return tr;
}

namespace {

void physics_none(Server& sv, int e, double dt) { run_think(sv, e, dt); }

void physics_noclip(Server& sv, int e, double dt) {
  if (!run_think(sv, e, dt)) return;
  Edict& ed = ent(sv, e);
  const auto t = static_cast<float>(dt);
  ed.angles = mad(ed.angles, t, ed.avelocity);
  ed.origin = mad(ed.origin, t, ed.velocity);
  link_edict(sv, e, false);
}

}  // namespace

bool run_think(Server& sv, int e, double dt) {
  if (sv.set.physics != nullptr) return sv.set.physics->run_think(sv, e, dt);
  for (;;) {
    const float thinktime = read(sv, e).nextthink;
    if (thinktime <= 0 || static_cast<double>(thinktime) > sv.time + dt) return true;
    Edict& ed = ent(sv, e);
    const float used =
        static_cast<double>(thinktime) < sv.time ? static_cast<float>(sv.time) : thinktime;
    ed.nextthink = 0;
    sv.g.time = used;
    sv.g.self = e;
    sv.g.other = 0;
    sv.counts.thinks++;
    call_program(sv, ed.think);
    if (read(sv, e).free) return false;
    // Again within this frame only when the think made progress (never on the single-player
    // clock: one think a frame).
    if (sv.set.single_player_clock || !(read(sv, e).nextthink > used)) return true;
  }
}

void bound_velocity(Server& sv, int e) {
  if (sv.set.physics != nullptr) return sv.set.physics->bound_velocity(sv, e);
  Edict& ed = ent(sv, e);
  for (int i = 0; i < 3; i++) {
    if (ed.velocity[i] != ed.velocity[i]) ed.velocity[i] = 0;
    if (ed.origin[i] != ed.origin[i]) ed.origin[i] = 0;
  }
  if (sv.set.single_player_clock) {  // each axis on its own
    for (int i = 0; i < 3; i++) {
      if (ed.velocity[i] > sv.set.maxvelocity) ed.velocity[i] = sv.set.maxvelocity;
      if (ed.velocity[i] < -sv.set.maxvelocity) ed.velocity[i] = -sv.set.maxvelocity;
    }
    return;
  }
  const float len = length(ed.velocity);
  if (len > sv.set.maxvelocity) ed.velocity = ed.velocity * (sv.set.maxvelocity / len);
}

void check_water_transition(Server& sv, int e) {
  if (sv.set.physics != nullptr) return sv.set.physics->check_water_transition(sv, e);
  Edict& ed = ent(sv, e);
  const int cont = world_contents(sv, ed.origin);
  if (ed.watertype == 0) {  // just spawned: take the contents silently
    ed.watertype = cont;
    ed.waterlevel = 1;
    return;
  }
  if (cont <= kContentsWater) {
    if (ed.watertype == kContentsEmpty) start_sound(sv, e, 0, kSoundSplash, 1, 1, true);
    ed.watertype = cont;
    ed.waterlevel = 1;
  } else {
    if (ed.watertype != kContentsEmpty) start_sound(sv, e, 0, kSoundSplash, 1, 1, true);
    ed.watertype = kContentsEmpty;
    ed.waterlevel = cont;
  }
}

void physics_toss(Server& sv, int e, double dt, HullTrace* last) {
  if (sv.set.physics != nullptr) return sv.set.physics->physics_toss(sv, e, dt, last);
  if (last != nullptr) {
    *last = HullTrace{};
    last->allsolid = false;
  }
  if (!run_think(sv, e, dt)) return;
  {
    const Edict& ed = read(sv, e);
    // On the single-player clock a resting thing stays put whatever its speed, until a pusher
    // or the program takes the floor from it.
    if (ed.velocity.z > 0 && !sv.set.single_player_clock) {
      ent(sv, e).flags &= ~kFlagOnGround;
    } else if ((ed.flags & kFlagOnGround) != 0) {
      return;
    }
  }
  bound_velocity(sv, e);
  Edict& ed = ent(sv, e);
  if (ed.movetype != kMovetypeFly && ed.movetype != kMovetypeFlyMissile) add_gravity(sv, ed, dt);
  const auto t = static_cast<float>(dt);
  ed.angles = mad(ed.angles, t, ed.avelocity);
  const HullTrace tr = push_entity(sv, e, ed.velocity * t);
  if (last != nullptr) *last = tr;
  if (tr.fraction == 1 || ent(sv, e).free) return;

  Edict& me = ent(sv, e);
  const bool bounce = me.movetype == kMovetypeBounce || me.movetype == kMovetypeBounceMissile;
  me.velocity = clip_velocity(me.velocity, tr.plane.normal, bounce ? kBounce : 1.0f);
  if (tr.plane.normal.z > kFloorZ && (!bounce || me.velocity.z < kBounceRest)) {
    me.flags |= kFlagOnGround;
    me.groundentity = tr.ent;
    me.velocity = {};
    me.avelocity = {};
  }
  check_water_transition(sv, e);
}

namespace {

// The surfaces a slide has struck since it last gained ground, and the way on that respects them.
struct Struck {
  Vec3f normals[kMaxPlanes];
  int count = 0;

  bool clear_of_others(Vec3f v, int but) const {
    for (int k = 0; k < count; k++)
      if (k != but && dot(v, normals[k]) < 0) return false;
    return true;
  }

  // `heading` slid along the first surface that leaves it clear of every other one; failing
  // that, with exactly two surfaces, along the crease between them. False: the body is wedged.
  bool way_on(Vec3f heading, Vec3f& out) const {
    for (int k = 0; k < count; k++) {
      out = clip_velocity(heading, normals[k], 1);
      if (clear_of_others(out, k)) return true;
    }
    if (count != 2) return false;
    const Vec3f crease = cross(normals[0], normals[1]);
    out = crease * dot(crease, out);
    return true;
  }
};

// The answer's bits: a floor was struck, a wall was struck; and its two whole values.
constexpr int kStruckFloor = 1;
constexpr int kStruckWall = 2;
constexpr int kStuck = 3;
constexpr int kWedged = 7;

}  // namespace

int fly_move(Server& sv, int e, float time, HullTrace* wall) {
  if (sv.set.physics != nullptr) return sv.set.physics->fly_move(sv, e, time, wall);
  const Vec3f setting_out = ent(sv, e).velocity;
  Vec3f heading = setting_out;
  Struck struck;
  int answer = 0;
  // A mover that is not solid passes monsters and players, except on the single-player clock,
  // where a falling corpse lands on them.
  const bool ghost = ent(sv, e).solid == kSolidNot && !sv.set.single_player_clock;
  const auto halt = [&sv, e](int with) {
    ent(sv, e).velocity = {};
    return with;
  };

  for (int tries = kMaxBumps; tries > 0; tries--) {
    Edict& ed = ent(sv, e);
    const HullTrace tr =
        trace_move(sv, ed.origin, ed.mins, ed.maxs, mad(ed.origin, time, ed.velocity),
                   ghost ? kTraceNoMonsters : kTraceNormal, e);
    if (tr.allsolid) return halt(kStuck);
    if (tr.fraction > 0) {  // ground gained: the surfaces behind no longer bind
      ed.origin = tr.endpos;
      heading = ed.velocity;
      struck.count = 0;
    }
    if (tr.fraction == 1) return answer;

    const float tilt = tr.plane.normal.z;
    if (tilt > kFloorZ) {
      answer |= kStruckFloor;
      if (ent(sv, tr.ent).solid == kSolidBsp) {
        ed.flags |= kFlagOnGround;
        ed.groundentity = tr.ent;
      }
    }
    if (tilt == 0) {
      answer |= kStruckWall;
      if (wall != nullptr) *wall = tr;
    }
    impact(sv, e, tr.ent);
    if (read(sv, e).free) return answer;

    time -= time * tr.fraction;
    if (struck.count >= kMaxPlanes) return halt(kStuck);
    struck.normals[struck.count++] = tr.plane.normal;

    Vec3f next;
    if (!struck.way_on(heading, next)) return halt(kWedged);
    if (dot(next, setting_out) <= 0) return halt(answer);  // turned back: it stops here
    ent(sv, e).velocity = next;
  }
  return answer;
}

void physics_step(Server& sv, int e, double dt) {
  if (sv.set.physics != nullptr) return sv.set.physics->physics_step(sv, e, dt);
  {
    Edict& ed = ent(sv, e);
    if ((ed.flags & (kFlagOnGround | kFlagFly | kFlagSwim)) == 0) {
      const bool hitsound = ed.velocity.z < sv.set.move.gravity * -0.1;
      add_gravity(sv, ed, dt);
      bound_velocity(sv, e);
      fly_move(sv, e, static_cast<float>(dt));
      if (read(sv, e).free) return;
      link_edict(sv, e, true);
      if (read(sv, e).free) return;
      if ((ent(sv, e).flags & kFlagOnGround) != 0 && hitsound)
        start_sound(sv, e, 0, kSoundLand, 1, 1, true);
    }
  }
  if (!run_think(sv, e, dt)) return;
  check_water_transition(sv, e);
}

void run_entity(Server& sv, int e, double dt) {
  if (sv.set.physics != nullptr) return sv.set.physics->run_entity(sv, e, dt);
  const Edict& ed = read(sv, e);
  if (ed.free || ed.last_run == sv.time) return;
  sv.edicts.bookkeeping()[e].last_run = sv.time;
  switch (ed.movetype) {
    case kMovetypePush:
      physics_pusher(sv, e, dt);
      break;
    case kMovetypeNone:
    case kMovetypeLock:
      physics_none(sv, e, dt);
      break;
    case kMovetypeNoclip:
      physics_noclip(sv, e, dt);
      break;
    case kMovetypeStep:
      physics_step(sv, e, dt);
      break;
    case kMovetypeToss:
    case kMovetypeBounce:
    case kMovetypeBounceMissile:
    case kMovetypeFly:
    case kMovetypeFlyMissile:
      physics_toss(sv, e, dt);
      break;
    default:  // walk outside a player's slot: nothing moves it here
      break;
  }
}

void run_new_missile(Server& sv) {
  if (sv.set.physics != nullptr) return sv.set.physics->run_new_missile(sv);
  const int n = sv.g.newmis;
  if (n == 0) return;
  sv.g.newmis = 0;
  if (n < 0 || n >= sv.num_edicts || ent(sv, n).free) return;
  sv.counts.new_missiles++;
  if (sv.missile_watch != nullptr) sv.missile_watch(sv.missile_watch_ctx, sv, n);
  run_entity(sv, n, kNewMissileDt);
}

void physics_frame(Server& sv, double frametime) {
  if (sv.set.physics != nullptr) return sv.set.physics->physics_frame(sv, frametime);
  sv.counts.physics_frames++;
  sv.g.frametime = static_cast<float>(frametime);
  sv.g.self = 0;
  sv.g.other = 0;
  sv.g.time = static_cast<float>(sv.time);
  call_program(sv, sv.program.start_frame);

  // num_edicts is read each turn: an entity spawned this frame runs this frame.
  for (int i = 0; i < sv.num_edicts; i++) {
    sv.edicts.shut();  // between two entities' turns nobody holds one (edict_pool.hpp)
    if (read(sv, i).free) continue;
    if (sv.g.force_retouch != 0) link_edict(sv, i, true);
    if (i >= 1 && i <= sv.set.maxclients) {
      if (sv.set.single_player_clock && sv.set.playermove == PlayerMove::original)
        run_player_frame(sv, i, frametime);
      continue;
    }
    run_entity(sv, i, frametime);
    run_new_missile(sv);
  }
  sv.edicts.open_all();  // whoever called may hold one
  if (sv.g.force_retouch != 0) sv.g.force_retouch = sv.g.force_retouch - 1;
}

}  // namespace ge::shooter
