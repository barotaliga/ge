// A LIMP BODY: what a creature becomes the moment it dies, if the game asks for it. No death
// animation plays: the body keeps the pose, place and speed it had, takes the killing blow at the
// point it landed, and falls as a body does whose muscles have just stopped being told what to do.
//
// - POINTS move by Verlet (a point's velocity is where it is less where it was a step ago) under
//   the game's gravity, slowed by `Settings::drag_per_s`. Every step is `Settings::dt_s` long,
//   run as `Settings::substeps` small steps of `Settings::passes` passes over the rules each: many
//   small steps hold stiff rules far better than many passes over one big step, for the same work.
// - A BONE is four points: its two ends, shared with the bones that meet there (so every joint is
//   a ball), and two FINS off its middle, one toward the body's front and one to its side, which
//   give the bone a turn as well as a direction. Every pass puts the four back in the bone's shape
//   at death, at the best rigid placement of where they are (SHAPE MATCHING: the centre by mass,
//   the turn by a rotation found from the last one), so a bone never stretches or squashes, however
//   hard it lands.
// - A bone's MASS sits a sixth on each end and a third on each fin, so it swings about its middle
//   as a solid limb does (m L^2 / 12) and turns about its length near one; a body's parts swing
//   at the pace their own weight gives them.
// - A JOINT keeps the angle between the two bones meeting at it inside a range (a knee folds no
//   tighter than `min_deg`, a shoulder spreads no wider than `max_deg`) by the distance between
//   their far ends, and a HINGE keeps the fold on one side (the far end stays behind or ahead of
//   the near bone's front fin). Ranges are widened to take in the pose the body died in.
// - TONE is what is left of the muscles: every joint's angle is held toward the pose at death with
//   a stiffness that starts at `Settings::tone` and runs down to nothing over `Settings::slack_s`.
//   That is the "brain just stopped": the body sags at the knees and the neck first, then folds.
// - TISSUE: while any point touches the world, the motion of the body's parts against each other
//   (what is left once its motion as one rigid body, along and about its centre, is taken away)
//   dies by `Settings::tissue_per_s` a second. Muscle and fat soak up a landing, so it does not
//   ring or rebound; in the air the limbs still swing freely.
// - THE WORLD is the game's: `World::sweep` answers how far a point gets from where it was to where
//   it is going, and the plane it met, once a step. A point that met one is held on its side of
//   that plane for the rest of the step, loses its way into it, rubs along it with dry friction
//   (`Settings::grip` times what presses it in: its weight and its fall), and loses
//   `Settings::friction_per_s` of its way along it each second. A point that starts a step inside
//   (a body made with its feet in the floor) is put out no faster than `Settings::push_out_speed`.
// - A BLOW (`strike`) is an impulse at a point in the world: it goes to the bone nearest that
//   point, shared among its four points by how near each is, so a hit off the middle turns the bone
//   and, through the joints, the body.
// - The body SLEEPS once its points' mean speed (by mass, the root of their mean square: its
//   kinetic energy) has stayed under `Settings::sleep_speed` for `Settings::sleep_s`; `step` does
//   nothing to a sleeping body, and a blow wakes it.
//
// Unit-free: positions, gravity and speeds are in the game's own units. Fixed arrays, no
// allocation after `make_body`; nothing draws a random number, so a body is a pure function of the
// moment it died and the blows it took. Exact IEEE arithmetic, sqrt, and the engine's own sin and
// cos for a bone's turn.
//
// ge:summary A limp body: Verlet points, rigid bones, joint ranges, fading tone, blows, the world
// ge:keywords ragdoll limp body corpse death verlet bone joint hinge tone slack strike impulse
// ge:keywords make_body step_body strike sleep world sweep friction gravity body_hash v_ragdoll
// ge:keywords substeps shape-matching rigid-bone inertia tissue damping wobble jelly ties hold_tie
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

inline constexpr int32_t kMaxPoints = 96;
inline constexpr int32_t kMaxLinks = 192;

// How a body behaves; the game's units throughout.
struct Settings {
  Vec3 gravity{0, -9.81, 0};   // acceleration, units/s^2
  double dt_s = 1.0 / 120;     // the fixed step
  double drag_per_s = 0.4;     // share of a point's speed lost each second in the air
  double friction_per_s = 12;  // share of a touching point's speed along the surface lost a second
  double grip = 0.8;           // dry friction: way along a surface lost per unit pressed into it
  double push_out_speed = 0;   // units/s a point starting inside a surface is put out at most;
                               // 0: 25% of the body's height a second
  double tone = 0.6;           // stiffness the joints hold the death pose with at first, 0..1
  double slack_s = 0.35;       // how long the tone takes to run out
  int32_t substeps = 8;        // small steps a step
  int32_t passes = 2;          // passes over the links and bones each small step
  double tissue_per_s = 12;    // share of the parts' motion against each other lost a second
                               // while the body touches the world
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

// A one-way joint whose side comes from the fit (a derived hinge): the child's far end `far` kept
// on the side of the parent's line (`root` to `joint`) away from the parent's front fin `front`.
struct Fold {
  uint8_t root = 0, joint = 0, far = 0, front = 0;
  uint8_t child_front = 0, child_side = 0;  // turned with the far end
};

// A joint whose turn about the child's own length is bounded: the child's length `axis` at death
// (world), and how far its turn since death may differ from its parent's about it, each way.
struct Twist {
  uint8_t parent = 0, child = 0;
  core::Vec3 axis{0, 1, 0};
  double most_rad = 0;
};

// Two points, each rigid with its bone (a weighting of the bone's ends and fins: `share`, summing
// to 1), held between `lo` and `hi` apart; a pull on one moves its bone's four points as a rigid
// body would move.
struct TieLink {
  uint8_t bone_a = 0, bone_b = 0;
  std::array<double, 4> share_a{}, share_b{};
  double lo = 0, hi = 0;
};

// A bone's points: its two ends, then its front and side fins, then its skin balls (`Fit::probe`,
// none on most bones), all held in the bone's shape.
struct BonePoints {
  uint8_t a = 0, b = 0, front = 0, side = 0;
  uint8_t probes = 0;
  std::array<uint8_t, kMaxProbes> probe{};
};

// Skin within this share of the body's height outside its balls takes no skin ball.
inline constexpr double kProbeTolerance = 0.02;

// The most points one bone holds in its shape.
inline constexpr int32_t kBonePoints = 4 + kMaxProbes;

struct Body {
  Settings s;
  int32_t points = 0, links = 0, bones = 0;
  std::array<Vec3, kMaxPoints> at{};
  std::array<Vec3, kMaxPoints> last{};
  std::array<double, kMaxPoints> inv_mass{};
  std::array<double, kMaxPoints> radius{};
  std::array<Link, kMaxLinks> link{};
  std::array<BonePoints, kMaxBones> bone{};
  int32_t folds = 0, twists = 0, ties = 0;
  std::array<TieLink, kMaxTies> tie{};
  std::array<Fold, kMaxBones> fold{};
  std::array<Twist, kMaxBones> twist{};
  // Each bone's points (ends, front, side, skin balls) about their centre by mass, as they were at
  // death, and the bone's turn since then.
  std::array<std::array<Vec3, kBonePoints>, kMaxBones> shape{};
  std::array<core::Quat, kMaxBones> turn{};
  // Each bone's capsule radius as fitted (Fit::capsule): the skin's bind goes by it.
  std::array<double, kMaxBones> capsule{};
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

// The ball each joint of `shape` gets in a body made from `fit`: its bones' girth, or at a limb's
// free end (a foot, a hand, the head) as far as the skin reaches there (`Fit::reach`).
std::array<double, kMaxJoints> joint_radii(const Shape& shape, const Fit& fit);

// Skin balls for the bones of `fit` (`Fit::probe`): `points` is the mesh in the pose it died in,
// `bone_of` each point's bone. Each bone takes up to `kMaxProbes`, the farthest bulge first,
// where its skin lies more than `tolerance` (of the body's height) outside the balls at its ends
// (the hull of the two); a ball is half as wide as the bulge is far from the axis and touches the
// skin there from inside. Bones past the body's points (`kMaxPoints`) take none.
void add_probes(const Shape& shape, Fit& fit, std::span<const Vec3> points,
                std::span<const uint8_t> bone_of, double tolerance = kProbeTolerance);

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
