// QUAKE III ARENA'S BODY ON ITS COLLISION SET (q3_move_step.hpp): the box handed to the set (the
// game's own, or the one the move was given) for a move or a look under the feet, and what the
// body makes of the answer: its ground entity and flags, the jump animation off an edge, a
// landing, the end of a water jump, the step events the view smooths by.
//
// The set sees the box through `Q3Step::body`: the state's origin and velocity, the step's
// seconds, the speed gravity adds over it (the state's gravity times the seconds, in float), a
// timed state (the move timer running), and the ground the body holds (`walking`,
// `ground_plane`, the ground trace's plane). An entity is the game's own number; the set's "none"
// is the game's.
//
// ge:summary Quake III Arena's body on a collision set: the box handed over, the answer drawn on
// ge:keywords q3 q3-move q3_carry q3_find_ground collision-set collide-body step-events landing
// ge:keywords ground-entity jump-animation water-jump touch
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#include "gen3/body_move.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/q3/defs/q3_move_step.hpp"

namespace ge::classic {

namespace sh = ge::shooter;
using sh::CollideBody;
using sh::CollideFound;
using sh::CollideGround;
using sh::CollideTrace;

namespace {

CollideTrace to_set(const Q3Trace& t) {
  CollideTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = t.end;
  out.normal = t.normal;
  out.entity = t.entity == kQ3EntityNone ? -1 : t.entity;
  out.surface_flags = t.surface_flags;
  out.contents = t.contents;
  return out;
}

Q3Trace to_body(const CollideTrace& t) {
  Q3Trace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = t.end;
  out.normal = t.normal;
  out.entity = t.entity < 0 ? kQ3EntityNone : t.entity;
  out.surface_flags = t.surface_flags;
  out.contents = t.contents;
  return out;
}

CollideTrace box_trace(void* ctx, Vec3f start, Vec3f end) {
  return to_set(static_cast<const Q3Step*>(ctx)->trace(start, end));
}

void box_touch(void* ctx, int entity, bool /*ground*/) {
  q3_touch(static_cast<Q3Step*>(ctx)->m, entity < 0 ? kQ3EntityNone : entity);
}

const sh::CollisionSet& set_of(const Q3Step& s) {
  return s.m.collision ? *s.m.collision : sh::q3_collision();
}

// The box as the set is to see it now.
CollideBody& hand_over(Q3Step& s, const sh::CollisionSet& set) {
  CollideBody& b = s.body;
  const Q3PlayerState& ps = s.ps;
  b.ctx = &s;
  b.trace = &box_trace;
  b.touch = &box_touch;
  b.origin = q3_vec(ps.origin);
  b.velocity = q3_vec(ps.velocity);
  b.seconds = s.seconds;
  b.fall = static_cast<float>(ps.gravity) * s.seconds;
  b.timed = ps.move_time != 0;
  b.settle = s.m.water_level < 2 && !ps.powerups[kQ3PowerFlight];
  b.options = set.options;
  b.ground = !s.ground_plane ? CollideGround::none
             : s.walking     ? CollideGround::walk
                             : CollideGround::steep;
  b.ground_trace.normal = s.ground.normal;
  return b;
}

// Nothing under the feet. A player who was on the ground a step ago and has more than 64 units
// of air below goes into the jump animation (a staircase's drops do not).
void ground_missed(Q3Step& s) {
  if (s.ps.ground_entity != kQ3EntityNone) {
    const Vec3f org = q3_vec(s.ps.origin);
    Vec3f point = org;
    point.z -= 64;
    const Q3Trace tr = s.trace(org, point);
    if (tr.fraction == 1.0f) {
      q3_jump_animation(s);
      s.m.met |= kQ3MetLeft;
    }
  }
  s.ps.ground_entity = kQ3EntityNone;
}

}  // namespace

void q3_touch(Q3Move& m, int32_t entity) {
  if (entity == kQ3EntityWorld) return;
  if (m.touch_count == kQ3MaxTouch) return;
  for (int i = 0; i < m.touch_count; ++i)
    if (m.touch[i] == entity) return;
  m.touch[m.touch_count++] = entity;
}

void q3_carry(Q3Step& s, sh::CollideMedium medium, bool falling) {
  Q3PlayerState& ps = s.ps;
  const sh::CollisionSet& set = set_of(s);
  CollideBody& b = hand_over(s, set);
  const float from_z = ps.origin[2];
  // The game's own trace keeps the box an eighth off every wall. Another's may let it into one, so
  // under another's set the box steps out before the move and after it; where no place near is free
  // (between a curve's facets it can go deeper) the move is taken back.
  const bool worn = &set != &sh::q3_collision();
  const bool was_free = worn && sh::leave_solid(b);
  const Vec3f from = b.origin;
  set.move(b, medium, falling);
  if (was_free && !sh::leave_solid(b)) b.origin = from;
  q3_put(ps.origin, b.origin);
  q3_put(ps.velocity, b.velocity);
  s.impact_speed = b.impact_speed;
  if (!b.stepped) return;
  s.m.met |= kQ3MetClimbed;

  // The view smooths a step by its height.
  constexpr int32_t kStepEvents[] = {kQ3EvStep4, kQ3EvStep8, kQ3EvStep12, kQ3EvStep16};
  const int32_t size = ge::gen3::step_size_class(ps.origin[2] - from_z);
  if (size > 0) s.event(kStepEvents[size - 1]);
}

void q3_find_ground(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  const sh::CollisionSet& set = set_of(s);
  CollideBody& b = hand_over(s, set);
  set.find_ground(b);
  q3_put(ps.origin, b.origin);  // a set may set the player down on the ground it found
  s.ground = b.ground_traced ? to_body(b.ground_trace) : Q3Trace{};
  s.ground_plane = b.ground != CollideGround::none;
  s.walking = b.ground == CollideGround::walk;

  switch (b.found) {
    case CollideFound::stuck:
      s.m.met |= kQ3MetStuck;
      ps.ground_entity = kQ3EntityNone;
      return;
    case CollideFound::open:
    case CollideFound::unasked:
      ground_missed(s);
      return;
    case CollideFound::thrown:
      s.m.met |= kQ3MetThrown;
      q3_jump_animation(s);
      ps.ground_entity = kQ3EntityNone;
      return;
    case CollideFound::steep:
      s.m.met |= kQ3MetSteep;
      ps.ground_entity = kQ3EntityNone;
      return;
    case CollideFound::walk:
      break;
  }

  // Solid ground ends a water jump.
  if (ps.move_flags & kQ3MfTimeWaterJump) {
    ps.move_flags &= ~(kQ3MfTimeWaterJump | kQ3MfTimeLand);
    ps.move_time = 0;
  }

  if (ps.ground_entity == kQ3EntityNone) {  // just landed
    s.m.met |= kQ3MetLanded;
    q3_crash_land(s);
    // After a real fall (not a walk down a slope) the next jump waits a moment.
    if (s.previous_velocity.z < -200) {
      const Q3Feel& feel = s.m.feel;
      ps.move_flags |= kQ3MfTimeLand;
      ps.move_time = feel.land_pause_ms <= 0        ? 250
                     : s.previous_velocity.z < -400 ? feel.hard_land_pause_ms
                                                    : feel.land_pause_ms;
    }
  }

  ps.ground_entity = s.ground.entity;
  q3_touch(s.m, s.ground.entity);
}

}  // namespace ge::classic
