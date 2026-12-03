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
#include <algorithm>

#include "classic/q3_move_step.hpp"

namespace ge::classic {

namespace sh = ge::shooter;

namespace {

constexpr int kMaxClipPlanes = 5;
constexpr int kBumps = 4;

// Off the ground: nothing stood on, and perhaps a plane too steep to stand on to slide along.
void off_ground(Q3Step& s, bool steep_plane) {
  s.ps.ground_entity = kQ3EntityNone;
  s.ground_plane = steep_plane;
  s.walking = false;
}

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
  off_ground(s, false);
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
  off_ground(s, false);
}

// Ground to stand on, found under a player: a water jump ends, one who was in the air lands, and
// the ground is touched.
void stand_on(Q3Step& s, int32_t ground_entity) {
  Q3PlayerState& ps = s.ps;
  s.walking = s.ground_plane = true;
  if (ps.move_flags & kQ3MfTimeWaterJump) {
    ps.move_time = 0;
    ps.move_flags &= ~(kQ3MfTimeWaterJump | kQ3MfTimeLand);
  }
  const bool landed = ps.ground_entity == kQ3EntityNone;
  if (landed) q3_crash_land(s);
  // After a real fall (not a walk down a slope) the next jump waits a moment.
  if (landed && s.previous_velocity.z < -200) {
    ps.move_time = 250;
    ps.move_flags |= kQ3MfTimeLand;
  }
  ps.ground_entity = ground_entity;
  q3_touch(s.m, ground_entity);
}

// The planes a slide has met and may not turn back into.
struct Held {
  Vec3f normal[kMaxClipPlanes];
  int count = 0;

  bool full() const { return count >= kMaxClipPlanes; }
  void hold(Vec3f n) { normal[count++] = n; }
  // A plane as good as one held already.
  bool has(Vec3f n) const {
    return std::any_of(normal, normal + count,
                       [n](Vec3f held) { return sh::dot(n, held) > 0.99f; });
  }
  // `v` still runs into a plane other than the two named.
  bool third_against(Vec3f v, int a, int b) const {
    for (int k = 0; k < count; ++k)
      if (k != a && k != b && !(sh::dot(v, normal[k]) >= 0.1f)) return true;
    return false;
  }
};

// The part of `v` along the crease two planes make.
Vec3f along_crease(Vec3f a, Vec3f b, Vec3f v) {
  Vec3f crease = sh::cross(a, b);
  sh::normalize(crease);
  return crease * sh::dot(crease, v);
}

// A slide under way: where the box is, its velocity now and at the step's end (they differ
// under gravity), the time left and the planes met.
struct Glide {
  Vec3f at, velocity, end_velocity;
  float time_left = 0;
  Held held;

  enum class Bump : uint8_t {
    kArrived,  // the way was clear
    kTurned,   // a plane was met and the velocity turned along it
    kTrapped,  // in a solid
    kStopped   // too many planes at once
  };

  // Turns the velocities to run along every plane held: off the first plane the move runs
  // into, then off any other that result runs into, and where that would press it back into
  // the first, along the crease of the two. False when a third plane blocks even the crease.
  bool turn(float& impact_speed) {
    for (int i = 0; i < held.count; ++i) {
      const Vec3f first = held.normal[i];
      const float into = sh::dot(velocity, first);
      if (into >= 0.1f) continue;  // the move leaves this plane
      impact_speed = std::max(impact_speed, -into);
      Vec3f now = q3_clip_velocity(velocity, first, kQ3Overclip);
      Vec3f later = q3_clip_velocity(end_velocity, first, kQ3Overclip);
      for (int j = 0; j < held.count; ++j) {
        const Vec3f second = held.normal[j];
        if (j == i || sh::dot(now, second) >= 0.1f) continue;
        now = q3_clip_velocity(now, second, kQ3Overclip);
        later = q3_clip_velocity(later, second, kQ3Overclip);
        if (sh::dot(now, first) >= 0) continue;  // it does not go back into the first
        now = along_crease(first, second, velocity);
        later = along_crease(first, second, end_velocity);
        if (held.third_against(now, i, j)) return false;
      }
      velocity = now;
      end_velocity = later;
      break;
    }
    return true;
  }

  // One leg: as far as the time left carries the box, then the plane that stopped it dealt with.
  Bump leg(Q3Step& s) {
    const Q3Trace tr = s.trace(at, sh::mad(at, time_left, velocity));
    if (tr.all_solid) {
      velocity.z = 0;  // no fall builds up, sideways may still free it
      return Bump::kTrapped;
    }
    if (tr.fraction > 0) at = tr.end;
    if (tr.fraction == 1) return Bump::kArrived;
    q3_touch(s.m, tr.entity);
    time_left -= time_left * tr.fraction;
    if (held.full()) return Bump::kStopped;
    if (held.has(tr.normal)) {
      velocity = tr.normal + velocity;  // held already: nudge off it and try again
      return Bump::kTurned;
    }
    held.hold(tr.normal);
    return turn(s.impact_speed) ? Bump::kTurned : Bump::kStopped;
  }
};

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
  Glide glide;
  glide.at = q3_vec(ps.origin);
  glide.velocity = q3_vec(ps.velocity);
  glide.time_left = s.seconds;

  // Under gravity the move is made at the mean of the velocity now and at the step's end.
  Vec3f set_out = glide.velocity;
  if (gravity) {
    glide.end_velocity = glide.velocity;
    glide.end_velocity.z -= static_cast<float>(ps.gravity) * s.seconds;
    set_out.z = glide.end_velocity.z;
    glide.velocity.z = (glide.velocity.z + glide.end_velocity.z) * 0.5f;
    if (s.ground_plane)
      glide.velocity = q3_clip_velocity(glide.velocity, s.ground.normal, kQ3Overclip);
  }
  // Never turn against the ground, nor against the way the move set out.
  if (s.ground_plane) glide.held.hold(s.ground.normal);
  Vec3f heading = glide.velocity;
  sh::normalize(heading);
  glide.held.hold(heading);

  int turns = 0;
  Glide::Bump last = Glide::Bump::kTurned;
  while (turns < kBumps && (last = glide.leg(s)) == Glide::Bump::kTurned) ++turns;

  bool hit = turns != 0;
  if (last == Glide::Bump::kStopped) {
    glide.velocity = {};
    hit = true;
  } else if (last == Glide::Bump::kTrapped) {
    hit = true;
  } else {
    if (gravity) glide.velocity = glide.end_velocity;
    // A timed state (a water jump, a landing, a knock back) keeps the velocity it set out with.
    if (ps.move_time) glide.velocity = set_out;
  }
  q3_put(ps.origin, glide.at);
  q3_put(ps.velocity, glide.velocity);
  return hit;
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
  const Vec3f at = q3_vec(s.ps.origin);
  Q3Trace under = s.trace(at, {at.x, at.y, at.z - 0.25f});
  s.ground = under;
  if (under.all_solid && !correct_all_solid(s, under)) return;

  const Vec3f velocity = q3_vec(s.ps.velocity);
  if (under.fraction == 1.0f) {
    ground_missed(s);  // free fall
  } else if (velocity.z > 0 && sh::dot(velocity, under.normal) > 10) {
    q3_jump_animation(s);  // thrown off the ground
    off_ground(s, false);
  } else if (under.normal.z < kQ3MinWalkNormal) {
    off_ground(s, true);  // too steep to stand on
  } else {
    stand_on(s, under.entity);
  }
}

}  // namespace ge::classic
