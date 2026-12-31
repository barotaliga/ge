// Quake II's player move, step by step (q2_move.hpp). Precision: every operation is a
// 32-bit float one done in the order written unless a comment says a double enters; a literal
// written as a double in a comparison (0.7, 0.1) is compared as a double.
//
// ge:summary Quake II's player move's steps: view, duck, categorise, jump, friction, slide, snap
// ge:keywords q2-move categorise friction accelerate air-accelerate step-slide clip snap
// ge:keywords ladder current conveyor water-jump duck landing spectator fly dead
// ge:skill classic shooter
// ge:test tests/classic_q2_move_test.cpp
#include "shooters_edge/games/q2/defs/q2_move.hpp"

#include "bsp/trace.hpp"
#include "core/num.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/ladder.hpp"

namespace ge::classic {

using namespace ge::shooter;  // the kit this reads, by its own names

namespace {

constexpr float kStopSpeed = 100;
constexpr float kDuckSpeed = 100;
constexpr float kAccelerate = 10;
constexpr float kWaterAccelerate = 10;
constexpr float kWaterSpeed = 400;
// A packed coordinate in units: exact, every packed value fits a float's 24 bits.
float eighths(int32_t v) { return static_cast<float>(v) * 0.125f; }

constexpr uint16_t kTimeFlags = kSqTimeWaterJump | kSqTimeLand | kSqTimeTeleport;

struct Move {
  Move(Q2Move& m, const Q2World& world)
      : pm(m), w(world), set(m.collision ? *m.collision : ge::shooter::q2_collision()) {
    body.ctx = this;
    body.trace = &box_trace;
    body.touch = &box_touch;
  }
  Q2Move& pm;
  const Q2World& w;
  const CollisionSet& set;  // the collision the body runs over: the game's own, or the one given
  CollideBody body;         // the box as the set sees it
  Vec3f origin, velocity;
  Vec3f forward, right, up;
  float seconds = 0;
  Vec3f ground_normal;
  int32_t ground_surface = 0;
  int32_t ground_contents = 0;
  int32_t previous[3] = {};
  bool ladder = false;

  Q2Trace trace(Vec3f a, Vec3f b) const { return w.trace(w.ctx, a, pm.mins, pm.maxs, b); }
  // A packed coordinate kept in `coord_bits` bits, sign-extended (16: the original's wrap).
  int32_t pack(int v) const {
    const int shift = 32 - pm.coord_bits;
    return shift <= 0 ? v : static_cast<int32_t>(static_cast<uint32_t>(v) << shift) >> shift;
  }
  // A time given in ms in the timer's units.
  uint16_t ticks(int ms) const { return static_cast<uint16_t>(ms >> pm.time_shift); }
  int32_t contents(Vec3f p) const { return w.contents(w.ctx, p); }

  void touch(int entity) {
    if (entity >= 0 && pm.touches < kSqMaxTouch) pm.touch[pm.touches++] = entity;
  }

  static CollideTrace box_trace(void* ctx, Vec3f a, Vec3f b) {
    const Q2Trace t = static_cast<const Move*>(ctx)->trace(a, b);
    CollideTrace out;
    out.all_solid = t.all_solid;
    out.start_solid = t.start_solid;
    out.fraction = t.fraction;
    out.end = t.end;
    out.normal = t.normal;
    out.entity = t.entity;
    out.surface_flags = t.surface_flags;
    out.contents = t.contents;
    out.plane_dist = t.plane_dist;
    out.plane_type = t.plane_type;
    out.plane_signbits = t.plane_signbits;
    return out;
  }
  static void box_touch(void* ctx, int entity, bool /*ground*/) {
    static_cast<Move*>(ctx)->touch(entity);
  }

  // The box as the set is to see it now. The switches are the move's own on its own set.
  CollideBody& hand_over() {
    CollideBody& b = body;
    b.origin = origin;
    b.velocity = velocity;
    b.seconds = seconds;
    b.fall = float(pm.s.gravity) * seconds;
    b.timed = pm.s.time != 0;
    b.settle = pm.water_level < 2;
    b.options =
        pm.collision ? set.options : (pm.air_step ? ge::shooter::kCollideAirStep : uint32_t{0});
    if (pm.ground_entity < 0 && b.ground == CollideGround::walk) b.ground = CollideGround::none;
    return b;
  }

  // The box carried for the step through `medium` by the set, gravity acting when `falling`.
  void carry(CollideMedium medium, bool falling) {
    CollideBody& b = hand_over();
    set.move(b, medium, falling);
    origin = b.origin;
    velocity = b.velocity;
  }

  void accelerate(Vec3f dir, float speed, float accel) {
    const float add = speed - dot(velocity, dir);
    if (add <= 0) return;
    float amount = accel * seconds * speed;
    if (amount > add) amount = add;
    for (int i = 0; i < 3; ++i) velocity[i] += amount * dir[i];
  }

  // The strafing rule: the gain is measured against a wish of at most 30, the amount against
  // the whole wish.
  void air_accelerate(Vec3f dir, float speed, float accel) {
    const float capped = speed > 30 ? 30.0f : speed;
    const float add = capped - dot(velocity, dir);
    if (add <= 0) return;
    float amount = accel * speed * seconds;
    if (amount > add) amount = add;
    for (int i = 0; i < 3; ++i) velocity[i] += amount * dir[i];
  }

  void friction() {
    const float speed = length(velocity);
    if (speed < 1) {
      velocity.x = 0;
      velocity.y = 0;
      return;
    }
    float drop = 0;
    if ((pm.ground_entity >= 0 && !(ground_surface & kSqSurfSlick)) || ladder) {
      const float control = speed < kStopSpeed ? kStopSpeed : speed;
      drop += control * pm.friction * seconds;
    }
    if (pm.water_level && !ladder) {
      drop += speed * pm.water_friction * float(pm.water_level) * seconds;
    }
    float scale = speed - drop;
    if (scale < 0) scale = 0;
    scale /= speed;
    velocity = velocity * scale;
  }

  void currents(Vec3f& wish) const {
    if (ladder) ladder_wish(wish, velocity.z, pm.view_angles.x, pm.cmd.forward, pm.cmd.up);
    const auto flow = [](int32_t bits) {
      Vec3f v;
      if (bits & kSqCurrent0) v.x += 1;
      if (bits & kSqCurrent90) v.y += 1;
      if (bits & kSqCurrent180) v.x -= 1;
      if (bits & kSqCurrent270) v.y -= 1;
      if (bits & kSqCurrentUp) v.z += 1;
      if (bits & kSqCurrentDown) v.z -= 1;
      return v;
    };
    if (pm.water_type & kSqMaskCurrent) {
      const Vec3f v = flow(pm.water_type);
      float s = kWaterSpeed;
      if (pm.water_level == 1 && pm.ground_entity >= 0) s /= 2;
      wish = mad(wish, s, v);
    }
    if (pm.ground_entity >= 0) {
      const Vec3f v = flow(ground_contents);
      wish = mad(wish, 100.0f, v);
    }
  }

  void water_move() {
    const float fmove = pm.cmd.forward, smove = pm.cmd.side;
    Vec3f wish;
    for (int i = 0; i < 3; ++i) wish[i] = forward[i] * fmove + right[i] * smove;
    if (!pm.cmd.forward && !pm.cmd.side && !pm.cmd.up) {
      wish.z -= 60;
    } else {
      wish.z += float(pm.cmd.up);
    }
    currents(wish);
    Vec3f dir = wish;
    float speed = normalize(dir);
    if (speed > pm.max_speed) speed = pm.max_speed;
    speed *= pm.swim_scale;
    accelerate(dir, speed, kWaterAccelerate);
    carry(CollideMedium::water, false);
  }

  void air_move() {
    const float fmove = pm.cmd.forward, smove = pm.cmd.side;
    Vec3f wish;
    for (int i = 0; i < 2; ++i) wish[i] = forward[i] * fmove + right[i] * smove;
    wish.z = 0;
    currents(wish);
    Vec3f dir = wish;
    float speed = normalize(dir);
    const float cap = (pm.s.flags & kSqDucked) ? kDuckSpeed : pm.max_speed;
    if (speed > cap) {
      wish = wish * (cap / speed);
      speed = cap;
    }
    const float g = float(pm.s.gravity);
    if (ladder) {
      accelerate(dir, speed, kAccelerate);
      if (wish.z == 0) ladder_hold(velocity, g, seconds);
      carry(CollideMedium::rungs, false);
    } else if (pm.ground_entity >= 0) {
      velocity.z = 0;
      accelerate(dir, speed, kAccelerate);
      if (g > 0) {
        velocity.z = 0;
      } else {
        velocity.z -= g * seconds;
      }
      if (velocity.x == 0 && velocity.y == 0) return;
      carry(CollideMedium::ground, false);
    } else {
      if (pm.air_accelerate != 0) {
        air_accelerate(dir, speed, kAccelerate);
      } else {
        accelerate(dir, speed, 1);
      }
      carry(CollideMedium::air, true);  // gravity is the set's to place
    }
  }

  // The water at three heights, then the ground through the set and what the body makes of it.
  void categorise() {
    pm.water_level = 0;
    pm.water_type = 0;
    const int high = int(pm.view_height - pm.mins.z);  // 46 standing, 22 ducked
    const int mid = high / 2;
    Vec3f p = origin;
    p.z = origin.z + pm.mins.z + 1;
    const int32_t at_feet = contents(p);
    if (at_feet & kSqMaskWater) {
      pm.water_type = at_feet;
      pm.water_level = 1;
      p.z = origin.z + pm.mins.z + float(mid);
      if (contents(p) & kSqMaskWater) {
        pm.water_level = 2;
        p.z = origin.z + pm.mins.z + float(high);
        if (contents(p) & kSqMaskWater) pm.water_level = 3;
      }
    }

    pm.ground_plane = {};
    CollideBody& b = hand_over();
    set.find_ground(b);
    origin = b.origin;  // a set may set the player down on the ground it found
    if (!b.ground_traced) {
      pm.s.flags &= uint16_t(~kSqOnGround);
      pm.ground_entity = -1;
      return;
    }
    const CollideTrace& t = b.ground_trace;
    ground_normal = t.normal;
    ground_surface = t.surface_flags;
    ground_contents = t.contents;
    if (b.ground != CollideGround::walk) {
      pm.ground_entity = -1;
      pm.s.flags &= uint16_t(~kSqOnGround);
    } else {
      pm.ground_entity = t.entity;
      pm.ground_plane = {t.normal, t.plane_dist, t.plane_type, t.plane_signbits};
      if (pm.s.flags & kSqTimeWaterJump) {
        pm.s.flags &= uint16_t(~kTimeFlags);
        pm.s.time = 0;
      }
      if (!(pm.s.flags & kSqOnGround)) {
        pm.s.flags |= kSqOnGround;
        if (pm.land_pause && velocity.z < -200) {  // a long fall: no jump until the pause
          pm.s.flags |= kSqTimeLand;
          pm.s.time = ticks(velocity.z < -400 ? 200 : 144);  // 25 or 18 eighths
        }
      }
    }
    touch(t.entity);
  }

  void special() {
    if (pm.s.time) return;
    Vec3f flat{forward.x, forward.y, 0};
    normalize(flat);
    const Vec3f spot = ladder_probe_end(origin, forward);
    const Q2Trace t = pm.ladder_mask && w.trace_mask != nullptr
                          ? w.trace_mask(w.ctx, origin, pm.mins, pm.maxs, spot, kSqLadder)
                          : trace(origin, spot);
    ladder = ladder_ahead(t.fraction, t.contents);
    if (pm.water_level != 2) return;
    Vec3f s = mad(origin, 30.0f, flat);
    s.z += 4;
    if (!(contents(s) & kSqSolid)) return;
    s.z += 16;
    if (contents(s)) return;
    velocity = flat * 50;
    velocity.z = pm.water_jump;
    pm.s.flags |= kSqTimeWaterJump;
    pm.s.time = ticks(2040);  // 255 eighths
  }

  // At the surface of deep water a press lifts him out by what he swims in, unless he sinks fast.
  void swim_up() {
    pm.ground_entity = -1;
    if (!pm.surface_lift || velocity.z <= -300) return;
    velocity.z = pm.water_type == kSqWater ? 100.0f : pm.water_type == kSqSlime ? 80.0f : 50.0f;
  }

  // The jump: once a press, never while a landing's pause runs, and never by the dead. From the
  // ground it adds 270 to the rise, and leaves with 270 at least.
  void jump() {
    uint16_t& flags = pm.s.flags;
    if (flags & kSqTimeLand) return;
    const bool pressed = pm.cmd.up >= 10;
    if (!pressed) flags &= uint16_t(~kSqJumpHeld);
    if (!pressed || (flags & kSqJumpHeld) || pm.s.type == Q2Type::dead) return;
    if (pm.water_level >= 2) {
      swim_up();
    } else if (pm.ground_entity >= 0) {
      flags |= kSqJumpHeld;
      pm.ground_entity = -1;
      velocity.z = std::max(velocity.z + 270, 270.0f);
    }
  }

  void dead() {
    if (pm.ground_entity < 0) return;
    float speed = length(velocity);
    speed -= 20;
    if (speed <= 0) {
      velocity = {};
    } else {
      normalize(velocity);
      velocity = velocity * speed;
    }
  }

  // The spectator: its own friction (6 × 1.5, or `fly_friction`), a three-axis wish, no collision;
  // with no speed to add, it glides on (`fly_glide`) or stays put for the command.
  void fly() {
    pm.view_height = 22;
    const float speed = length(velocity);
    if (speed < 1) {
      velocity = {};
    } else {
      const auto fric = pm.fly_friction > 0 ? pm.fly_friction : float(double(pm.friction) * 1.5);
      const float control = speed < kStopSpeed ? kStopSpeed : speed;
      const float drop = control * fric * seconds;
      float scale = speed - drop;
      if (scale < 0) scale = 0;
      scale /= speed;
      velocity = velocity * scale;
    }
    const float fmove = pm.cmd.forward, smove = pm.cmd.side;
    normalize(forward);
    normalize(right);
    Vec3f wish;
    for (int i = 0; i < 3; ++i) wish[i] = forward[i] * fmove + right[i] * smove;
    wish.z += float(pm.cmd.up);
    Vec3f dir = wish;
    float wspeed = normalize(dir);
    if (wspeed > pm.max_speed) wspeed = pm.max_speed;
    if (!pm.fly_glide && wspeed - dot(velocity, dir) <= 0) return;  // the original step: put
    accelerate(dir, wspeed, kAccelerate);
    origin = mad(origin, seconds, velocity);
  }

  bool good_at(const int32_t at[3]) const {
    if (pm.s.type == Q2Type::spectator) return true;
    const Vec3f p{eighths(at[0]), eighths(at[1]), eighths(at[2])};
    return !trace(p, p).all_solid;
  }

  void snap() {
    for (int i = 0; i < 3; ++i) pm.s.velocity[i] = pack(int(velocity[i] * 8));
    int sign[3];
    int32_t base[3];
    for (int i = 0; i < 3; ++i) {
      sign[i] = origin[i] >= 0 ? 1 : -1;
      base[i] = pack(int(origin[i] * 8));
      if (double(base[i]) * 0.125 == double(origin[i])) sign[i] = 0;
    }
    static constexpr int kJitter[8] = {0, 4, 1, 2, 3, 5, 6, 7};  // bit 0 x, 1 y, 2 z
    for (const int bits : kJitter) {
      int32_t at[3];
      for (int i = 0; i < 3; ++i) at[i] = pack(base[i] + ((bits & (1 << i)) ? sign[i] : 0));
      if (good_at(at)) {
        for (int i = 0; i < 3; ++i) pm.s.origin[i] = at[i];
        return;
      }
    }
    for (int i = 0; i < 3; ++i) pm.s.origin[i] = previous[i];
  }

  void initial_snap() {
    static constexpr int kOffset[3] = {0, -1, 1};
    const int32_t* base = pm.s.origin;
    for (const int dz : kOffset) {
      for (const int dy : kOffset) {
        for (const int dx : kOffset) {
          const int32_t at[3] = {pack(base[0] + dx), pack(base[1] + dy), pack(base[2] + dz)};
          if (good_at(at)) {
            for (int i = 0; i < 3; ++i) {
              pm.s.origin[i] = at[i];
              previous[i] = at[i];
              origin[i] = eighths(at[i]);
            }
            return;
          }
        }
      }
    }
  }

  void box() {
    if (pm.body != nullptr && pm.s.type != Q2Type::gib) return worn_box(*pm.body);
    pm.mins = {-16, -16, -24};
    pm.maxs = {16, 16, 32};
    if (pm.s.type == Q2Type::gib) {
      pm.mins.z = 0;
      pm.maxs.z = 16;
      pm.view_height = 8;
      return;
    }
    if (pm.s.type == Q2Type::dead || (pm.cmd.up < 0 && (pm.s.flags & kSqOnGround))) {
      pm.s.flags |= kSqDucked;            // the dead always, the living when ducking on the ground
    } else if (pm.s.flags & kSqDucked) {  // stand up where the standing box fits
      if (!trace(origin, origin).all_solid) pm.s.flags &= uint16_t(~kSqDucked);
    }
    if (pm.s.flags & kSqDucked) {
      pm.maxs.z = 4;
      pm.view_height = kSqViewDucked;
    } else {
      pm.maxs.z = 32;
      pm.view_height = kSqViewStand;
    }
  }

  // Another game's boxes (the server's `sv_body`): its width, its crouch where it has one, and
  // the dead lying in its dead box at the ducked view.
  void worn_box(const ge::shooter::BodyBoxes& b) {
    pm.mins = {-b.half, -b.half, b.bottom};
    pm.maxs = {b.half, b.half, b.stand_top};
    const bool dead = pm.s.type == Q2Type::dead;
    if (dead || (b.crouches && pm.cmd.up < 0 && (pm.s.flags & kSqOnGround))) {
      pm.s.flags |= kSqDucked;
    } else if (pm.s.flags & kSqDucked) {  // stand up where the standing box fits
      if (!trace(origin, origin).all_solid) pm.s.flags &= uint16_t(~kSqDucked);
    }
    const bool ducked = (pm.s.flags & kSqDucked) != 0;
    pm.maxs.z = b.top(dead, ducked);
    pm.view_height = ducked ? kSqViewDucked : kSqViewStand;
  }

  // The view's axes for a set of angles.
  void face(Vec3f angles) {
    const ViewAxes axes = angle_vectors(angles);
    forward = axes.forward;
    right = axes.right;
    up = axes.up;
  }

  // The view: the command's turns and the state's offset, in degrees. Just through a
  // teleporter it is level and faces where it was sent, its turn not wrapped. Otherwise each
  // turn wraps to under half a turn either way, so only a look down can pass the 89 it stops at.
  void view() {
    constexpr double kDegreesATurn = 360.0 / 65536;
    const auto asked = [this](int axis) {
      return int(pm.cmd.angles[axis]) + int(pm.s.delta_angles[axis]);
    };
    if (pm.s.flags & kSqTimeTeleport) {
      pm.view_angles = {0, float(double(asked(1)) * kDegreesATurn), 0};
    } else {
      for (int axis = 0; axis < 3; ++axis)
        pm.view_angles[axis] = float(double(int16_t(asked(axis))) * kDegreesATurn);
      pm.view_angles.x = std::min(pm.view_angles.x, 89.0f);
    }
    face(pm.view_angles);
  }

  // What a step reports starts empty; where it is and how fast are read from the state's
  // eighths of a unit.
  void begin() {
    pm.touches = 0;
    pm.ground_entity = -1;
    pm.ground_plane = {};
    pm.water_level = pm.water_type = 0;
    pm.view_height = 0;
    pm.view_angles = {};
    pm.mins = pm.maxs = {};
    for (int axis = 0; axis < 3; ++axis) {
      previous[axis] = pm.s.origin[axis];
      origin[axis] = eighths(pm.s.origin[axis]);
      velocity[axis] = eighths(pm.s.velocity[axis]);
    }
    seconds = float(double(pm.cmd.msec) * 0.001);
  }

  // A spectator flies in a standing box at his own pace.
  void spectate() {
    pm.mins = {-16, -16, -24};
    pm.maxs = {16, 16, 32};
    seconds = float(double(pm.fly_time) * double(pm.cmd.msec) * 0.001);
    fly();
    snap();
  }

  void end_timed() {
    pm.s.flags &= uint16_t(~kTimeFlags);
    pm.s.time = 0;
  }

  // The state's timer runs down by the command's time in its own ticks, one at least.
  void run_timer() {
    if (!pm.s.time) return;
    const int gone = std::max(pm.cmd.msec >> pm.time_shift, 1);
    if (gone >= pm.s.time)
      end_timed();
    else
      pm.s.time = uint16_t(pm.s.time - gone);
  }

  // The one way of moving the step takes: held still after a teleport, thrown by a water jump
  // until it starts down, swimming, or the move on land and in the air.
  void travel() {
    if (pm.s.flags & kSqTimeTeleport) return;
    if (pm.s.flags & kSqTimeWaterJump) {
      velocity.z -= float(pm.s.gravity) * seconds;
      if (velocity.z < 0) end_timed();
      carry(CollideMedium::launch, false);
      return;
    }
    jump();
    friction();
    if (pm.water_level >= 2) {
      water_move();
      return;
    }
    // Out of deep water the wish lies nearly level: a third of the view's pitch.
    Vec3f level = pm.view_angles;
    if (level.x > 180) level.x -= 360;
    level.x /= 3;
    face(level);
    air_move();
  }

  void run() {
    begin();
    view();
    const Q2Type type = pm.s.type;
    if (type == Q2Type::spectator) {
      spectate();
      return;
    }
    if (type >= Q2Type::dead) pm.cmd.forward = pm.cmd.side = pm.cmd.up = 0;
    if (type == Q2Type::freeze) return;

    box();
    if (pm.changed) initial_snap();
    categorise();
    if (type == Q2Type::dead) dead();
    special();
    run_timer();
    travel();
    categorise();
    snap();
    if (pm.ladder_flag) {  // the newer interface: the ladder's flag for the game and the client
      pm.s.flags =
          ladder ? uint16_t(pm.s.flags | kSqOnLadder) : uint16_t(pm.s.flags & ~kSqOnLadder);
    }
  }
};

Q2Trace brush_trace_mask(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t mask) {
  auto* w = static_cast<Q2BrushWorld*>(ctx);
  const float a[3] = {start.x, start.y, start.z}, b[3] = {end.x, end.y, end.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const bsp::Trace t = w->tracer->trace(a, b, lo, hi, mask);
  Q2Trace r;
  r.all_solid = t.all_solid;
  r.start_solid = t.start_solid;
  r.fraction = t.fraction;
  r.end = {t.end[0], t.end[1], t.end[2]};
  r.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
  r.plane_dist = t.plane.d;
  r.plane_type = t.plane.type;
  for (int i = 0; i < 3; ++i)
    if (t.plane.n[i] < 0) r.plane_signbits = uint8_t(r.plane_signbits | (1 << i));
  r.surface_flags = t.flags;
  r.contents = t.contents;
  r.entity = 0;  // the world, hit or not
  return r;
}

Q2Trace brush_trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end) {
  return brush_trace_mask(ctx, start, mins, maxs, end, static_cast<Q2BrushWorld*>(ctx)->mask);
}

int32_t brush_contents(void* ctx, Vec3f p) {
  const float q[3] = {p.x, p.y, p.z};
  return static_cast<Q2BrushWorld*>(ctx)->tracer->contents(q);
}

}  // namespace

Q2Cmd q2_command(const MoveCmd& c) {
  const auto angle = [](float degrees) {
    return static_cast<int16_t>(core::num::to_int32(double(degrees) * (65536.0 / 360.0)));
  };
  Q2Cmd out;
  out.msec = c.msec;
  out.buttons = c.buttons;
  out.angles[0] = angle(c.angles.x);
  out.angles[1] = angle(c.angles.y);
  out.angles[2] = angle(c.angles.z);
  out.forward = c.forward;
  out.side = c.side;
  out.up = c.up;
  if ((c.buttons & kButtonJump) != 0 && out.up < kSqJumpUp) out.up = kSqJumpUp;
  out.impulse = c.impulse;
  return out;
}

void q2_move(Q2Move& pm, const Q2World& world) {
  Move m{pm, world};
  m.run();
}

Q2World Q2BrushWorld::world() { return {this, brush_trace, brush_contents, brush_trace_mask}; }

}  // namespace ge::classic
