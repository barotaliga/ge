// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// The collision half of Quake III Arena's move (q3_move_step.hpp): the slide, the step, the
// ground. Precision: every operation is a 32-bit float one in the order written; a length's
// square root is taken in double and rounded to float (shooter/vec.hpp).
//
// The slide. Up to four tries, each a trace along what is left of the step. A try that ends in
// the open is the whole move. A hit takes its share of the time and adds its plane to the planes
// the move may not turn into (the ground plane and the starting direction are there from the
// start; five at most, a sixth stops the player). A plane already held, hit again, is not added:
// the velocity is pushed off it by the plane's own normal, which frees a box caught by rounding
// on a slanted plane. Then the velocity is made to run along every plane held: the first plane
// it enters (a dot under 0.1) clips it; if the clipped velocity enters a second, it is clipped
// to that too, and if that sends it back into the first, it runs along the crease the two make;
// a third plane entered then stops the player dead.
//
// ge:summary Quake III Arena's move's collision half: the slide, the step up, the ground check
// ge:keywords q3 q3-move collision slide clip-planes crease overclip step-slide step-events
// ge:keywords find-ground all-solid jitter steep kick-off landing touch
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#include "shooters_edge/q3/defs/q3_move_step.hpp"

namespace ge::classic {

namespace sh = ge::shooter;

namespace {

constexpr int kMaxClipPlanes = 5;
constexpr int kBumps = 4;

// The box is in a solid where it stands: tries the 27 places a unit round it, and when one is
// free takes the ground from where it stands after all. False: nowhere is free and there is no
// ground.
bool correct_all_solid(Q3Step& s, Q3Trace& tr) {
  const Vec3f org = q3_vec(s.ps.origin);
  for (int i = -1; i <= 1; ++i)
    for (int j = -1; j <= 1; ++j)
      for (int k = -1; k <= 1; ++k) {
        Vec3f point = org;
        point.x += static_cast<float>(i);
        point.y += static_cast<float>(j);
        point.z += static_cast<float>(k);
        tr = s.trace(point, point);
        if (!tr.all_solid) {
          point = {org.x, org.y, org.z - 0.25f};
          tr = s.trace(org, point);
          s.ground = tr;
          return true;
        }
      }
  s.ps.ground_entity = kQ3EntityNone;
  s.ground_plane = false;
  s.walking = false;
  return false;
}

// Nothing under the feet. A player who was on the ground a step ago and has more than 64 units
// of air below goes into the jump animation (a staircase's drops do not).
void ground_missed(Q3Step& s) {
  if (s.ps.ground_entity != kQ3EntityNone) {
    const Vec3f org = q3_vec(s.ps.origin);
    Vec3f point = org;
    point.z -= 64;
    const Q3Trace tr = s.trace(org, point);
    if (tr.fraction == 1.0f) q3_jump_animation(s);
  }
  s.ps.ground_entity = kQ3EntityNone;
  s.ground_plane = false;
  s.walking = false;
}

}  // namespace

Vec3f q3_clip_velocity(Vec3f in, Vec3f normal, float overbounce) {
  float backoff = sh::dot(in, normal);
  if (backoff < 0)
    backoff *= overbounce;
  else
    backoff /= overbounce;
  return {in.x - normal.x * backoff, in.y - normal.y * backoff, in.z - normal.z * backoff};
}

void q3_touch(Q3Move& m, int32_t entity) {
  if (entity == kQ3EntityWorld) return;
  if (m.touch_count == kQ3MaxTouch) return;
  for (int i = 0; i < m.touch_count; ++i)
    if (m.touch[i] == entity) return;
  m.touch[m.touch_count++] = entity;
}

bool q3_slide(Q3Step& s, bool gravity) {
  Q3PlayerState& ps = s.ps;
  Vec3f org = q3_vec(ps.origin);
  Vec3f vel = q3_vec(ps.velocity);
  const auto done = [&](bool hit) {
    q3_put(ps.origin, org);
    q3_put(ps.velocity, vel);
    return hit;
  };

  Vec3f primal = vel;
  Vec3f end_velocity;  // the velocity at the step's end, under gravity
  if (gravity) {
    end_velocity = vel;
    end_velocity.z -= static_cast<float>(ps.gravity) * s.seconds;
    vel.z = (vel.z + end_velocity.z) * 0.5f;
    primal.z = end_velocity.z;
    if (s.ground_plane) vel = q3_clip_velocity(vel, s.ground.normal, kQ3Overclip);
  }

  float time_left = s.seconds;
  Vec3f planes[kMaxClipPlanes];
  int plane_count = 0;
  if (s.ground_plane) planes[plane_count++] = s.ground.normal;  // never turn against the ground
  planes[plane_count] = vel;  // nor against the way the move set out
  sh::normalize(planes[plane_count]);
  ++plane_count;

  int bump = 0;
  for (; bump < kBumps; ++bump) {
    const Vec3f end = sh::mad(org, time_left, vel);
    const Q3Trace tr = s.trace(org, end);
    if (tr.all_solid) {
      vel.z = 0;  // trapped in a solid: no fall builds up, sideways may still free it
      return done(true);
    }
    if (tr.fraction > 0) org = tr.end;
    if (tr.fraction == 1) break;
    q3_touch(s.m, tr.entity);
    time_left -= time_left * tr.fraction;
    if (plane_count >= kMaxClipPlanes) {
      vel = {};
      return done(true);
    }

    // A plane held already: nudge off it and try again.
    int i = 0;
    for (; i < plane_count; ++i)
      if (sh::dot(tr.normal, planes[i]) > 0.99f) {
        vel = tr.normal + vel;
        break;
      }
    if (i < plane_count) continue;
    planes[plane_count++] = tr.normal;

    // Make the velocity run along every plane held.
    for (i = 0; i < plane_count; ++i) {
      const float into = sh::dot(vel, planes[i]);
      if (into >= 0.1f) continue;  // the move leaves this plane
      if (-into > s.impact_speed) s.impact_speed = -into;
      Vec3f clip = q3_clip_velocity(vel, planes[i], kQ3Overclip);
      Vec3f end_clip = q3_clip_velocity(end_velocity, planes[i], kQ3Overclip);
      for (int j = 0; j < plane_count; ++j) {
        if (j == i) continue;
        if (sh::dot(clip, planes[j]) >= 0.1f) continue;
        clip = q3_clip_velocity(clip, planes[j], kQ3Overclip);
        end_clip = q3_clip_velocity(end_clip, planes[j], kQ3Overclip);
        if (sh::dot(clip, planes[i]) >= 0) continue;  // it does not go back into the first
        // Along the crease of the two.
        Vec3f dir = sh::cross(planes[i], planes[j]);
        sh::normalize(dir);
        float d = sh::dot(dir, vel);
        clip = dir * d;
        d = sh::dot(dir, end_velocity);
        end_clip = dir * d;
        for (int k = 0; k < plane_count; ++k) {
          if (k == i || k == j) continue;
          if (sh::dot(clip, planes[k]) >= 0.1f) continue;
          vel = {};  // three planes at once: stop dead
          return done(true);
        }
      }
      vel = clip;
      end_velocity = end_clip;
      break;
    }
  }

  if (gravity) vel = end_velocity;
  // A timed state (a water jump, a landing, a knock back) keeps the velocity it set out with.
  if (ps.move_time) vel = primal;
  return done(bump != 0);
}

void q3_step_slide(Q3Step& s, bool gravity) {
  Q3PlayerState& ps = s.ps;
  const Vec3f start_o = q3_vec(ps.origin);
  const Vec3f start_v = q3_vec(ps.velocity);
  if (!q3_slide(s, gravity)) return;  // it got where it was going

  Vec3f down = start_o;
  down.z -= kQ3StepSize;
  Q3Trace tr = s.trace(start_o, down);
  // Still rising: step only off ground that is near and flat enough.
  const Vec3f straight_up{0, 0, 1};
  if (ps.velocity[2] > 0 && (tr.fraction == 1.0f || sh::dot(tr.normal, straight_up) < 0.7f)) return;

  Vec3f up = start_o;
  up.z += kQ3StepSize;
  tr = s.trace(start_o, up);
  if (tr.all_solid) return;  // no room to step up

  const float step_size = tr.end.z - start_o.z;
  q3_put(ps.origin, tr.end);
  q3_put(ps.velocity, start_v);
  q3_slide(s, gravity);

  // Back down by as much as it rose.
  const Vec3f top = q3_vec(ps.origin);
  down = top;
  down.z -= step_size;
  tr = s.trace(top, down);
  if (!tr.all_solid) q3_put(ps.origin, tr.end);
  if (tr.fraction < 1.0f)
    q3_put(ps.velocity, q3_clip_velocity(q3_vec(ps.velocity), tr.normal, kQ3Overclip));

  // The view smooths a step by its height.
  const float delta = ps.origin[2] - start_o.z;
  if (delta > 2) {
    if (delta < 7)
      s.event(kQ3EvStep4);
    else if (delta < 11)
      s.event(kQ3EvStep8);
    else if (delta < 15)
      s.event(kQ3EvStep12);
    else
      s.event(kQ3EvStep16);
  }
}

void q3_find_ground(Q3Step& s) {
  Q3PlayerState& ps = s.ps;
  const Vec3f org = q3_vec(ps.origin);
  const Vec3f point{org.x, org.y, org.z - 0.25f};
  Q3Trace tr = s.trace(org, point);
  s.ground = tr;

  if (tr.all_solid && !correct_all_solid(s, tr)) return;

  if (tr.fraction == 1.0f) {  // free fall
    ground_missed(s);
    return;
  }

  // Thrown off the ground.
  if (ps.velocity[2] > 0 && sh::dot(q3_vec(ps.velocity), tr.normal) > 10) {
    q3_jump_animation(s);
    ps.ground_entity = kQ3EntityNone;
    s.ground_plane = false;
    s.walking = false;
    return;
  }

  // Too steep to stand on: a plane to slide along.
  if (tr.normal.z < kQ3MinWalkNormal) {
    ps.ground_entity = kQ3EntityNone;
    s.ground_plane = true;
    s.walking = false;
    return;
  }

  s.ground_plane = true;
  s.walking = true;

  // Solid ground ends a water jump.
  if (ps.move_flags & kQ3MfTimeWaterJump) {
    ps.move_flags &= ~(kQ3MfTimeWaterJump | kQ3MfTimeLand);
    ps.move_time = 0;
  }

  if (ps.ground_entity == kQ3EntityNone) {  // just landed
    q3_crash_land(s);
    // After a real fall (not a walk down a slope) the next jump waits a moment.
    if (s.previous_velocity.z < -200) {
      ps.move_flags |= kQ3MfTimeLand;
      ps.move_time = 250;
    }
  }

  ps.ground_entity = tr.entity;
  q3_touch(s.m, tr.entity);
}

}  // namespace ge::classic
