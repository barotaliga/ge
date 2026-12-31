// RETURN TO CASTLE WOLFENSTEIN'S GROUND (rtcw_move_internal.hpp): the box carried through the
// world, the ground under the feet and what landing on it does, the ladder in front, the
// footsteps and the breath, the splashes.
//
// THE CARRY is the shooter's collision set's (shooter/collision_sets.hpp: the slide along up to
// five planes, gravity through the middle of the step) with its full step (`kCollideFullStep`):
// where the slide met something, and while still rising only off near, flat ground, the box is
// tried standing a full step higher where it is (no room there: no step), slides again from there
// and is pushed back down a full step, the velocity turned along what it lands on. A step is heard
// by its size (the kit's `step_size_class`; single player: not by the dead).
//
// THE GROUND is the set's look a quarter unit under the feet (multiplayer's mounted gun: a whole
// unit), with the game's consequences: a cast running fast off a ledge it can step down keeps its
// footing, a landing hurts by the speed it struck at (in double, as the game works it out) and
// holds the next jump a moment after a real fall.
//
// THE FOOTSTEPS keep a beat over the step's milliseconds (the animation's own gap between
// footfalls, when its clip sets one, in single player); each beat is a footstep by the surface, a
// splash or a stroke, and a sprinting player breathes out now and then.
//
// ge:summary Return to Castle Wolfenstein's ground: the carry and step up, the ground, landings,
// ge:summary ladder, footsteps
// ge:keywords rtcw rtcw-move step-slide find-ground crash-land fall-damage ladder footsteps
// ge:keywords bob-cycle exert breath water-events touch collision-set
// ge:skill classic shooter move
// ge:test tests/rtcw_move_test.cpp
#include <cmath>

#include "bsp/trace.hpp"
#include "core/libm/libm.hpp"
#include "gen3/body_move.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_internal.hpp"

namespace ge::classic::detail::rtcw_move {

namespace sh = ge::shooter;
namespace g3 = ge::gen3;
using sh::CollideBody;
using sh::CollideFound;
using sh::CollideGround;
using sh::CollideTrace;

namespace {

CollideTrace to_set(const RtcwTrace& t) {
  CollideTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = t.end;
  out.normal = t.normal;
  out.entity = t.entity == kRtcwEntityNone ? -1 : t.entity;
  out.surface_flags = t.surface_flags;
  out.contents = t.contents;
  return out;
}

RtcwTrace to_body(const CollideTrace& t) {
  RtcwTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = t.end;
  out.normal = t.normal;
  out.entity = t.entity < 0 ? kRtcwEntityNone : t.entity;
  out.surface_flags = t.surface_flags;
  out.contents = t.contents;
  return out;
}

CollideTrace box_trace(void* ctx, Vec3f start, Vec3f end) {
  return to_set(static_cast<const Step*>(ctx)->trace(start, end));
}

void box_touch(void* ctx, int entity, bool /*ground*/) {
  touch(static_cast<Step*>(ctx)->m, entity < 0 ? kRtcwEntityNone : entity);
}

// The box as the set is to see it now.
CollideBody& hand_over(Step& s) {
  CollideBody& b = s.body;
  const RtcwPlayerState& ps = s.ps;
  b.ctx = &s;
  b.trace = &box_trace;
  b.touch = &box_touch;
  b.origin = vec(ps.origin);
  b.velocity = vec(ps.velocity);
  b.seconds = s.seconds;
  b.fall = static_cast<float>(ps.gravity) * s.seconds;
  b.timed = ps.move_time != 0;
  b.options = sh::kCollideWalkWide;
  if (const RtcwWornMove* worn = s.worn_ground(); worn != nullptr) {
    b.options = worn->collision().options;
    b.settle = s.m.water_level < 2;
  }
  b.ground = !s.ground_plane ? CollideGround::none
             : s.walking     ? CollideGround::walk
                             : CollideGround::steep;
  b.ground_trace.normal = s.ground.normal;
  return b;
}

void hear_step(Step& s, float rise) {
  if (const int32_t size = g3::step_size_class(rise); size > 0) s.event(kEvStep4 + size - 1);
}

// By Quake's and Quake II's rules a box may come to touch a wall, which their own bodies shake off
// before they move and Quake III Arena's look at the ground does by itself: a box caught is set
// free at the first open place an eighth of a unit from it, the nearest looks sideways first.
void shake_free(CollideBody& b) {
  constexpr float kEighths[] = {0, 0.125f, -0.125f};
  if (!b.sweep(b.origin, b.origin).all_solid) return;
  for (int place = 1; place < 27; ++place) {
    const Vec3f near =
        b.origin + Vec3f{kEighths[place % 3], kEighths[place / 3 % 3], kEighths[place / 9]};
    if (b.sweep(near, near).all_solid) continue;
    b.origin = near;
    return;
  }
}

// Multiplayer's mounted gun looks a whole unit under the feet; the rest is the set's look.
void look_down_far(CollideBody& b) {
  const Vec3f org = b.origin;
  CollideTrace tr = b.sweep(org, {org.x, org.y, org.z - 1.f});
  b.ground_trace = tr;
  b.ground_traced = true;
  b.ground = CollideGround::none;
  if (tr.all_solid) {
    bool freed = false;
    for (int i = -1; i <= 1 && !freed; ++i)
      for (int j = -1; j <= 1 && !freed; ++j)
        for (int k = -1; k <= 1 && !freed; ++k) {
          const Vec3f p{org.x + static_cast<float>(i), org.y + static_cast<float>(j),
                        org.z + static_cast<float>(k)};
          if (!b.sweep(p, p).all_solid) {
            tr = b.sweep(org, {org.x, org.y, org.z - 0.25f});
            b.ground_trace = tr;
            freed = true;
          }
        }
    if (!freed) {
      b.found = CollideFound::stuck;
      return;
    }
  }
  if (tr.fraction == 1.0f) {
    b.found = CollideFound::open;
  } else if (b.velocity.z > 0 && sh::dot(b.velocity, tr.normal) > 10) {
    b.found = CollideFound::thrown;
  } else if (static_cast<double>(tr.normal.z) < 0.7) {
    b.found = CollideFound::steep;
    b.ground = CollideGround::steep;
  } else {
    b.found = CollideFound::walk;
    b.ground = CollideGround::walk;
  }
}

// Nothing under the feet. Leaving the ground with more than 64 units of air below plays the jump
// (single player: not off a ladder); a cast running fast off a drop it can step down keeps its
// footing and is set down at once.
void ground_missed(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (ps.ground_entity != kRtcwEntityNone) {
    const Vec3f org = vec(ps.origin);
    const RtcwTrace tr = s.trace(org, {org.x, org.y, org.z - 64});
    if (!s.multi() && s.cast() && tr.fraction < 1.0f) {
      const float drop = sh::length(tr.end - org);
      Vec3f flat = vec(ps.velocity);
      flat.z = 0;
      const float run = sh::length(flat);
      if (run > 120 && drop * s.seconds < run * s.seconds + kStep) {
        put(ps.origin, tr.end);
        return;
      }
    }
    if (tr.fraction == 1.0f && (s.multi() || !(ps.move_flags & kRtcwFlagLadder)))
      jump_animation(s, true);
  }
  ps.ground_entity = kRtcwEntityNone;
}

void step_sound(Step& s, bool footstep) {
  switch (s.m.water_level) {
    case 0:
      if (footstep && !s.m.no_footsteps) s.event(footstep_for_surface(s));
      return;
    case 1:
      s.event(kEvFootSplash);
      return;
    case 2:
      s.event(kEvSwim);
      return;
    default:
      return;
  }
}

// The clips a moving body plays, the first the script holds (multiplayer tries only the first
// of each pair), and the beat it keeps: the rate, whether a footstep is heard, and whether the
// footsteps fall at the end of each beat (a walking cast) rather than twice a beat.
struct Gait {
  float rate = 0;
  bool footstep = false;
  bool walking = false;
};

Gait choose_gait(Step& s) {
  const RtcwPlayerState& ps = s.ps;
  const RtcwCommand& cmd = s.m.cmd;
  int32_t got = -1;
  const auto play = [&](int32_t movetype) {
    if (got < 0) got = s.body_move(movetype);
  };
  Gait g;
  const bool back = (ps.move_flags & kRtcwFlagBackwardsRun) != 0;
  if (ps.move_flags & kRtcwFlagDucked) {
    g.rate = 0.5f;
    play(back ? kRtcwMoveWalkCrouchedBack : kRtcwMoveWalkCrouched);
  } else {
    const bool run = !(cmd.buttons & kRtcwButtonWalking);
    g.rate = run ? 0.4f : 0.3f;
    g.footstep = run || (!back && s.cast());
    g.walking = !run && !back && s.cast();
    if (cmd.right_move != 0 && cmd.forward_move == 0)
      play(cmd.right_move > 0 ? kRtcwMoveStrafeRight : kRtcwMoveStrafeLeft);
    const int32_t runs = back ? kRtcwMoveRunBack : kRtcwMoveRun;
    const int32_t walks = back ? kRtcwMoveWalkBack : kRtcwMoveWalk;
    play(run ? runs : walks);
    if (!s.multi()) play(run ? walks : runs);
  }
  play(kRtcwMoveIdle);
  return g;
}

// Single player's big characters keep their own beat, a share of the ordinary 0.4: the soldiers
// built to be bigger a little slower, the two giants faster and always at a run.
constexpr float share_of_beat(float share) { return static_cast<float>(0.4 * share); }
struct OwnBeat {
  int32_t ReleaseNumbers::*character;
  float rate;
  bool always_runs;
};
constexpr OwnBeat kOwnBeats[] = {
    {&ReleaseNumbers::super_soldier, share_of_beat(0.75f), false},
    {&ReleaseNumbers::proto_soldier, share_of_beat(0.75f), false},
    {&ReleaseNumbers::heinrich, share_of_beat(1.3f), true},
    {&ReleaseNumbers::helga, share_of_beat(1.5f), true},
};

void own_beat(const Step& s, Gait& g) {
  for (const OwnBeat& b : kOwnBeats) {
    if (s.ps.ai_character != s.n.*b.character) continue;
    g.rate = b.rate;
    g.walking = g.walking && !b.always_runs;
    return;
  }
}

}  // namespace

void touch(RtcwMove& m, int32_t entity) {
  if (entity == kRtcwEntityWorld || m.touch_count == kRtcwMaxTouch) return;
  for (int i = 0; i < m.touch_count; ++i)
    if (m.touch[i] == entity) return;
  m.touch[m.touch_count++] = entity;
}

void carry(Step& s, sh::CollideMedium medium, bool gravity) {
  RtcwPlayerState& ps = s.ps;
  const float start_z = ps.origin[2];
  CollideBody& b = hand_over(s);
  if (const RtcwWornMove* worn = s.worn_ground(); worn != nullptr) {
    worn->collision().move(b, medium, gravity);
  } else {
    // A slide alone, or the slide and a whole step up or none (the set's ground medium steps).
    const bool swims = medium == sh::CollideMedium::water;
    b.options = sh::kCollideFullStep | sh::kCollideWalkWide;
    sh::q3_collision().move(b, swims ? medium : sh::CollideMedium::ground, gravity);
  }
  put(ps.origin, b.origin);
  put(ps.velocity, b.velocity);
  if (b.stepped && (s.multi() || !(ps.entity_flags & kEfDead)))
    hear_step(s, ps.origin[2] - start_z);
}

void find_ground(Step& s) {
  RtcwPlayerState& ps = s.ps;
  CollideBody& b = hand_over(s);
  const RtcwWornMove* worn = s.worn_ground();
  const sh::CollisionSet& set = worn != nullptr ? worn->collision() : sh::q3_collision();
  if (set.trace_rules != ge::bsp::TraceRules::q3) shake_free(b);
  if (s.multi() && (ps.entity_flags & kEfMountedGun))
    look_down_far(b);
  else
    set.find_ground(b);
  put(ps.origin, b.origin);
  s.ground = b.ground_traced ? to_body(b.ground_trace) : RtcwTrace{};
  s.ground_plane = b.ground != CollideGround::none;
  s.walking = b.ground == CollideGround::walk;

  switch (b.found) {
    case CollideFound::stuck:
      ps.ground_entity = kRtcwEntityNone;
      return;
    case CollideFound::open:
    case CollideFound::unasked:
      ground_missed(s);
      s.ground_plane = s.walking = false;
      return;
    case CollideFound::thrown:
      if (s.multi() || !(ps.move_flags & kRtcwFlagLadder)) jump_animation(s, false);
      ps.ground_entity = kRtcwEntityNone;
      return;
    case CollideFound::steep:
      ps.ground_entity = kRtcwEntityNone;
      return;
    case CollideFound::walk:
      break;
  }
  if (ps.move_flags & kRtcwFlagTimeWaterJump) {  // solid ground ends the leap out of water
    ps.move_flags &= ~(kRtcwFlagTimeWaterJump | kRtcwFlagTimeLand);
    ps.move_time = 0;
  }
  if (ps.ground_entity == kRtcwEntityNone) {  // just landed
    crash_land(s);
    if (s.previous_velocity.z < -200) {  // a real fall: the next jump waits
      ps.move_flags |= kRtcwFlagTimeLand;
      ps.move_time = 250;
      if (worn != nullptr && worn->lands_ms > 0)
        ps.move_time = s.previous_velocity.z < -400 ? worn->hard_ms : worn->lands_ms;
    }
  }
  ps.ground_entity = s.ground.entity;
  touch(s.m, s.ground.entity);
}

void jump_animation(Step& s, bool force) {
  if (s.m.cmd.forward_move >= 0) {
    s.body_event(kRtcwEventJump, false, force);
    s.ps.move_flags &= ~kRtcwFlagBackwardsJump;
  } else {
    s.body_event(kRtcwEventJumpBack, false, force);
    s.ps.move_flags |= kRtcwFlagBackwardsJump;
  }
}

// The fall's speed where the ground was met: the step's start fall carried by gravity down the
// height it dropped (the later root of the drop's equation, in double as the game solves it).
// None when the drop cannot be reached at that speed.
bool speed_at_ground(const Step& s, float& speed) {
  const float drop = s.ps.origin[2] - s.previous_origin.z;
  const float was = s.previous_velocity.z;
  const auto pull_down = static_cast<float>(-s.ps.gravity);
  const float half_pull = pull_down / 2;
  const float disc = was * was + 4 * half_pull * drop;
  if (disc < 0) return false;
  const double root = std::sqrt(static_cast<double>(disc));
  const auto when =
      static_cast<float>((-static_cast<double>(was) - root) / static_cast<double>(2 * half_pull));
  speed = was + when * pull_down;
  return true;
}

// How hard a landing is, from the speed: squared and scaled down, softened in water (none at all
// under it: the third entry stops the count).
constexpr float kWaterSoftening[4] = {1.0f, 0.5f, 0.25f, 0.0f};

// The bands of a hard landing, hardest first: past `over` the event, played on the living only
// where `living_only`.
struct LandingBand {
  float over;
  int32_t event;
  bool living_only;
};
constexpr LandingBand kLandingBands[] = {
    {77, kEvFallDie, false},   {67, kEvFallHurt50, false},    {58, kEvFallHurt25, true},
    {48, kEvFallHurt15, true}, {38.75f, kEvFallHurt10, true}, {7, kEvFallShort, false},
};

int32_t landing_event(const Step& s, float strength) {
  const bool alive = s.ps.stats[kRtcwStatHealth] > 0;
  for (const LandingBand& band : kLandingBands)
    if (strength > band.over) return band.living_only && !alive ? -1 : band.event;
  // A soft landing is a footstep, but single player lands quietly crouched or walking.
  const bool quiet =
      !s.multi() && ((s.ps.move_flags & kRtcwFlagDucked) || (s.m.cmd.buttons & kRtcwButtonWalking));
  return quiet ? -1 : footstep_for_surface(s);
}

void crash_land(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (!ps.legs_timer && s.previous_velocity.z < -220) s.body_event(kRtcwEventLand, false, true);
  float speed = 0;
  if (!speed_at_ground(s, speed)) return;
  if (s.m.water_level == 3) return;
  float strength = static_cast<float>(static_cast<double>(speed * speed) * 0.0001);
  strength *= kWaterSoftening[s.m.water_level & 3];
  if (strength < 1) return;
  if (!(s.ground.surface_flags & kSurfNoDamage)) {
    const int32_t e = landing_event(s, strength);
    if (e >= 0) s.event(e, s.multi() ? 0 : s.ground.surface_flags);
  }
  ps.bob_cycle = 0;
  if (!s.multi()) ps.footstep_count = 0;
}

// The ladder in front: a rung face within reach of the way the view looks (a unit standing,
// 48 in the air); in the air at a distance the body is drawn onto it. Standing at a ladder it is
// climbed only while pressing on.
void check_ladder(Step& s) {
  RtcwPlayerState& ps = s.ps;
  if (ps.move_time) return;
  const float reach = s.walking ? 1.0f : 48.0f;
  const bool was = (ps.move_flags & kRtcwFlagLadder) != 0;
  s.ladder = s.onto_ladder = false;
  ps.move_flags &= ~kRtcwFlagLadder;
  if (ps.stats[kRtcwStatHealth] <= 0) {  // the dead fall off
    ps.ground_entity = kRtcwEntityNone;
    s.ground_plane = s.walking = false;
    return;
  }
  const Vec3f org = vec(ps.origin);
  Vec3f flat{s.forward.x, s.forward.y, 0};
  sh::normalize(flat);
  RtcwTrace tr = s.trace(org, sh::mad(org, reach, flat));
  const auto rung = [](const RtcwTrace& t) {
    return t.fraction < 1 && (t.surface_flags & kRtcwSurfLadder);
  };
  s.ladder = rung(tr);
  if (s.ladder) s.ladder_normal = tr.normal;
  if (s.ladder && !s.walking && tr.fraction * reach > 1.0f) {
    Vec3f low = s.m.mins;
    low.z = -1;
    tr = s.world.trace(s.world.ctx, org, low, s.m.maxs, sh::mad(org, -reach, s.ladder_normal),
                       ps.client, s.m.trace_mask);
    const bool facing_away =
        !s.multi() && s.cast() && static_cast<double>(sh::dot(tr.normal, s.forward)) > -0.9;
    s.ladder = rung(tr) && !facing_away;
    s.onto_ladder = s.ladder;
  }
  if (s.ladder) ps.move_flags |= kRtcwFlagLadder;
  if (s.ladder && s.walking && s.m.cmd.forward_move <= 0) s.ladder = false;
  if (!s.ladder && was && ps.velocity[2] > 0) s.body_event(kRtcwEventClimbDismount, false, false);
  if (s.ladder && !was && ps.velocity[2] < 0) s.body_event(kRtcwEventClimbMount, false, false);
}

void footsteps(Step& s) {
  RtcwPlayerState& ps = s.ps;
  const RtcwCommand& cmd = s.m.cmd;
  if (ps.entity_flags & kEfDead) {
    if (s.multi() && !ps.move_time && !(ps.move_flags & kRtcwFlagLimbo)) s.body_move(kFallen);
    return;
  }
  const float xy = sh::root_of(ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1]);
  s.m.xy_speed = xy;
  if (ps.persistant[s.n.pers_mounted]) {
    s.body_move(kRtcwMoveIdle);
    return;
  }
  if (s.m.water_level > (s.multi() ? 2 : 1)) {
    s.body_move((ps.move_flags & kRtcwFlagBackwardsRun) ? kRtcwMoveSwimBack : kRtcwMoveSwim);
    return;
  }
  if (ps.ground_entity == kRtcwEntityNone) {
    if (ps.move_flags & kRtcwFlagLadder) {
      if (ps.velocity[2] >= 0)
        s.body_move(kRtcwMoveClimbUp);
      else if (ps.velocity[2] < 0)
        s.body_move(kRtcwMoveClimbDown);
    }
    return;
  }
  if (cmd.forward_move == 0 && cmd.right_move == 0) {  // standing
    if (xy < 5) {
      ps.bob_cycle = 0;
      if (!s.multi()) ps.footstep_count = 0;
    }
    if (xy > 120) return;  // still sliding: keep the clip
    int32_t got = -1;
    if (ps.move_flags & kRtcwFlagDucked) got = s.body_move(kRtcwMoveIdleCrouched);
    if (got < 0) s.body_move(kRtcwMoveIdle);
    return;
  }

  Gait g = choose_gait(s);
  const float gap = !s.multi() && s.m.anim.footstep_gap != nullptr
                        ? s.m.anim.footstep_gap(s.m.anim.ctx, ps, xy)
                        : -1;
  const auto msec = static_cast<float>(s.msec);
  const bool breathe = s.keep.sprint_exert_time && s.m.water_level <= 2;
  if (gap > 0) {  // the clip's own footfalls
    ps.bob_cycle = static_cast<int32_t>(static_cast<float>(ps.bob_cycle) + g.rate * msec) & 255;
    ps.footstep_count += xy * s.seconds;
    if (ps.footstep_count > gap) {
      ps.footstep_count = ps.footstep_count - gap;
      if (!g.walking && breathe) exert(s);
      step_sound(s, g.footstep);
    }
    return;
  }
  const int32_t old = ps.bob_cycle;
  if (!s.multi()) own_beat(s, g);
  ps.bob_cycle = static_cast<int32_t>(static_cast<float>(old) + g.rate * msec) & 255;
  if (g.walking) {
    if (old > ps.bob_cycle) step_sound(s, g.footstep);
  } else if (((old + 64) ^ (ps.bob_cycle + 64)) & 128) {
    if (breathe) exert(s);
    step_sound(s, g.footstep);
  }
}

// Splashes: one for getting wet or dry, one for the head going under or coming up.
void water_events(Step& s) {
  const int32_t was = s.previous_water_level, now = s.m.water_level;
  if ((was > 0) != (now > 0)) s.event(now > 0 ? kEvWaterTouch : kEvWaterLeave);
  if ((was == 3) != (now == 3)) s.event(now == 3 ? kEvWaterUnder : kEvWaterClear);
}

// A breath, at most one every half second of command time, never the same of three twice
// running.
void exert(Step& s) {
  if (s.m.voice == nullptr) return;
  RtcwExertVoice& v = *s.m.voice;
  if (s.m.cmd.server_time <= v.last_time + 500) return;
  v.last_time = s.m.cmd.server_time;
  const int32_t pick = s.m.dice.roll != nullptr ? s.m.dice.roll(s.m.dice.ctx) % 3 : 0;
  v.last = v.last != pick ? pick : v.last + 1;
  if (v.last > 2) v.last = 0;
  s.event(s.n.exert_event + v.last);
}

int32_t footstep_for_surface(const Step& s) {
  if (!s.multi() && s.ps.ai_character == s.n.heinrich) return kEvFootstep;
  const int32_t flags = s.ground.surface_flags;
  if (flags & kSurfNoSteps) return 0;
  static constexpr struct {
    int32_t surface, event;
  } kKinds[] = {{kSurfMetal, kEvFootstepMetal},  {kSurfWood, kEvFootstepWood},
                {kSurfGrass, kEvFootstepGrass},  {kSurfGravel, kEvFootstepGravel},
                {kSurfRoof, kEvFootstepRoof},    {kSurfSnow, kEvFootstepSnow},
                {kSurfCarpet, kEvFootstepCarpet}};
  for (const auto& k : kKinds)
    if (flags & k.surface) return k.event;
  return kEvFootstep;
}

}  // namespace ge::classic::detail::rtcw_move
