// A LIMP BODY: what a creature becomes the moment it dies, if the game asks for it. No death
// animation plays: the body keeps the pose, place and speed it had, takes the killing blow at the
// point it landed, and falls as a body does whose muscles have just stopped being told what to do.
//
// - POINTS move by Verlet (a point's velocity is where it is less where it was a step ago) under
//   the game's gravity, slowed by `Settings::drag_per_s`. Every step is `Settings::dt_s` long.
// - A BONE is four points held rigidly at every distance between them: its two ends, shared with
//   the bones that meet there (so every joint is a ball), and two FINS off its middle, one toward
//   the body's front and one to its side, which give the bone a turn as well as a direction.
// - A JOINT keeps the angle between the two bones meeting at it inside a range (a knee folds no
//   tighter than `min_deg`, a shoulder spreads no wider than `max_deg`) by the distance between
//   their far ends, and a HINGE keeps the fold on one side (the far end stays behind or ahead of
//   the near bone's front fin). Ranges are widened to take in the pose the body died in.
// - TONE is what is left of the muscles: every joint's angle is held toward the pose at death with
//   a stiffness that starts at `Settings::tone` and runs down to nothing over `Settings::slack_s`.
//   That is the "brain just stopped": the body sags at the knees and the neck first, then folds.
// - THE WORLD is the game's: `World::sweep` answers how far a point gets from where it was to where
//   it is going, and the plane it met. A point that met one is held on its side of that plane for
//   the rest of the step, loses its way into it, and loses `Settings::friction_per_s` of its way
//   along it each second.
// - A BLOW (`strike`) is an impulse at a point in the world: it goes to the bone nearest that
//   point, shared among its four points by how near each is, so a hit off the middle turns the bone
//   and, through the joints, the body.
// - The body SLEEPS once no point has moved faster than `Settings::sleep_speed` for
//   `Settings::sleep_s`; `step` does nothing to a sleeping body, and a blow wakes it.
//
// Unit-free: positions, gravity and speeds are in the game's own units. Fixed arrays, no
// allocation after `make_body`; nothing draws a random number, so a body is a pure function of the
// moment it died and the blows it took. Exact IEEE arithmetic and sqrt only.
//
// ge:summary A limp body: Verlet points, rigid bones, joint ranges, fading tone, blows, the world
// ge:keywords ragdoll limp body corpse death verlet bone joint hinge tone slack strike impulse
// ge:keywords make_body step_body strike sleep world sweep friction gravity body_hash v_ragdoll
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "core/quat.hpp"
#include "ragdoll/shapes.hpp"

namespace ge::ragdoll {

using Vec3 = core::Vec3;

inline constexpr int32_t kMaxPoints = 64;
inline constexpr int32_t kMaxLinks = 192;

// How a body behaves; the game's units throughout.
struct Settings {
  Vec3 gravity{0, -9.81, 0};   // acceleration, units/s^2
  double dt_s = 1.0 / 120;     // the fixed step
  double drag_per_s = 0.4;     // share of a point's speed lost each second in the air
  double friction_per_s = 12;  // share of a touching point's speed along the surface lost a second
  double tone = 0.6;           // stiffness the joints hold the death pose with at first, 0..1
  double slack_s = 0.35;       // how long the tone takes to run out
  int32_t iterations = 12;     // passes over the links each step
  double sleep_speed = 0;      // units/s; 0: 1% of the body's height a second
  double sleep_s = 0.5;
};

// What a point meets on its way: `hit` false when it got all the way.
struct Contact {
  bool hit = false;
  Vec3 at{0, 0, 0};      // where it stopped, already off the surface by its radius
  Vec3 normal{0, 1, 0};  // the surface's normal, unit
};

// The game's world, as a callback: `sweep(ctx, from, to, radius)` moves a ball of `radius` from
// `from` toward `to` and answers where it stops. A null `sweep` is empty space.
struct World {
  Contact (*sweep)(void* ctx, const Vec3& from, const Vec3& to, double radius) = nullptr;
  void* ctx = nullptr;
};

enum LinkKind : uint8_t {
  kRigid,  // held at `rest`
  kRange,  // held inside [lo, hi]
  kTone,   // pulled toward `rest` by the body's tone
};

struct Link {
  uint8_t a = 0, b = 0;
  LinkKind kind = kRigid;
  double rest = 0, lo = 0, hi = 0;
};

// A bone's four points: its two ends, then its front and side fins.
struct BonePoints {
  uint8_t a = 0, b = 0, front = 0, side = 0;
};

struct Body {
  Settings s;
  int32_t points = 0, links = 0, bones = 0;
  std::array<Vec3, kMaxPoints> at{};
  std::array<Vec3, kMaxPoints> last{};
  std::array<double, kMaxPoints> inv_mass{};
  std::array<double, kMaxPoints> radius{};
  std::array<Link, kMaxLinks> link{};
  std::array<BonePoints, kMaxBones> bone{};
  double height = 1;  // the fitted body's height, units
  double t_s = 0;     // since death
  double still_s = 0;
  bool asleep = false;
  // Contacts this step, one plane per point (normal zero: none).
  std::array<Vec3, kMaxPoints> touch_at{};
  std::array<Vec3, kMaxPoints> touch_n{};
};

// The body of `shape` fitted to `pose` (the joints where the creature's mesh put them, from
// `fit_shape`), every point moving at `velocity`. Refuses nothing: a shape too big for the arrays
// is a programming error caught by the shape's own test.
Body make_body(const Shape& shape, const Fit& pose, const Vec3& velocity, const Settings& s);

// ONE STEP of `body.s.dt_s`. Allocates nothing.
void step_body(Body& body, const World& world);

// A blow of `impulse` (mass x speed, in the game's units with the body's mass as 1) at `at`.
// Wakes the body.
void strike(Body& body, const Vec3& at, const Vec3& impulse);

// The body's centre of mass.
Vec3 centre_of(const Body& body);

// FNV-1a 64 over every point's place and last place, folded into `h`.
uint64_t body_hash(const Body& body, uint64_t h);

}  // namespace ge::ragdoll
