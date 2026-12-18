// THE SHAPES A LIMP BODY CAN HAVE, and how one is fitted to a creature's mesh at the moment it
// dies. A SHAPE is joints placed in a unit box (x across, -0.5..0.5; y up, 0..1; z forward,
// -0.5..0.5), the bones between them with each one's share of the mass, and how far each joint
// where two bones meet lets the child swing and twist (`limits.hpp`). Four built in: `biped()` (pelvis, spine, neck and head, two
// legs of thigh and shin, two arms of collarbone, upper arm and forearm), `quadruped()` (a back
// of two bones, neck and head, four legs), `chain()` (a fish, a worm, a slug: a string of bones
// front to back) and `lump()` (one bone; something with no limbs worth the name).
//
// FITTING (`fit_shape`): the box is laid over the mesh's own extent in the creature's frame (its
// origin, up and forward), so a tall thin body gets tall thin bones; then each joint is drawn
// halfway to the middle of the mesh points nearest it, twice, so it follows the pose the creature
// died in (an arm raised, a leg mid stride) rather than the box's. Each bone's thickness is the
// mean distance from its axis of the points nearest it.
//
// ge:summary Ragdoll shapes (biped, quadruped, chain, lump) and their fit to a mesh at death
// ge:keywords ragdoll shape biped quadruped chain lump joints bones limits fit fit_shape skeleton
// ge:keywords auto-rig rig mesh-fit body-shape shape_by_name
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "core/quat.hpp"

namespace ge::ragdoll {

inline constexpr int32_t kMaxJoints = 20;
inline constexpr int32_t kMaxBones = 16;

struct JointDef {
  const char* name;
  double x, y, z;  // in the unit box
};

struct BoneDef {
  uint8_t a, b;  // joints; `a` is the end nearer the body's root
  double mass;   // share, any scale (normalised over the shape)
};

// A joint's limit: how far the child bone may swing from its rest direction and twist about it,
// against its parent, read in the REST SPACE (the unit box for a built-in shape, the first frame
// for a derived rig; `limits.hpp`). The swing's bounds are the half-axes of an ellipse in each
// quarter round the rest direction: toward `bend`, away from it, toward `across` (axis x bend) and
// away from it. A one-way hinge (a knee, an elbow) is a bound of a few degrees on one side.
struct LimitDef {
  uint8_t parent = 0, child = 0;  // bones
  bool rigid = false;             // held at the pose it died in
  core::Vec3 axis{0, -1, 0};      // the child's rest direction (unit)
  core::Vec3 centre{0, 0, 0};     // the swing's centre (unit); zero: `axis`
  core::Vec3 bend{0, 0, 1};       // unit, at right angles to the centre
  std::array<double, 4> swing_deg{};  // toward +bend, -bend, +across, -across (centre x bend)
  double twist_lo_deg = 0, twist_hi_deg = 0;
};

struct Shape {
  const char* name = "";
  int32_t joints = 0, bones = 0, limits = 0;
  std::array<JointDef, kMaxJoints> joint{};
  std::array<BoneDef, kMaxBones> bone{};
  std::array<LimitDef, kMaxBones> limit{};
};

const Shape& biped();
const Shape& quadruped();
const Shape& chain();
const Shape& lump();

// The built-in shape called `name` ("biped", "quadruped", "chain", "lump"), or null.
const Shape* shape_by_name(std::string_view name);

// The creature's frame at death: where its origin is, which way is up and which way it faces
// (both unit, at right angles).
struct Frame {
  core::Vec3 origin{0, 0, 0};
  core::Vec3 up{0, 1, 0};
  core::Vec3 forward{0, 0, 1};
};

// A shape laid over one mesh: each joint's place and each bone's thickness, in the world.
struct Fit {
  std::array<core::Vec3, kMaxJoints> joint{};
  std::array<double, kMaxBones> thickness{};
  // Each bone's capsule: the radius that decides which bone a mesh point belongs to (a point goes
  // to the bone it lies deepest in, its distance from the axis as a share of this).
  std::array<double, kMaxBones> capsule{};
  // Each bone's reach: the farthest of its capsule's points from its axis, alongside it or past a
  // free end (at most a little past its girth). The ball at a free end (a foot, a hand, the head)
  // is at least this big, so the skin bound there never lies through the floor the body rests on.
  std::array<double, kMaxBones> reach{};
  core::Vec3 up{0, 1, 0}, forward{0, 0, 1};
  double height = 1;
  // Each bone's orientation at death: the turn from the shape's rest space to the world. Set by a
  // fit that knows it (a derived rig's); otherwise the body works it out (`orient_bones`).
  std::array<core::Quat, kMaxBones> orient{};
  bool oriented = false;
};

// `shape` fitted to the mesh `points` (world places, the pose it died in) in `frame`. An empty
// mesh fits a unit box at the origin.
Fit fit_shape(const Shape& shape, std::span<const core::Vec3> points, const Frame& frame);

// The bone of `shape` whose capsule in `fit` holds `p` deepest: the least distance from its axis as
// a share of its capsule radius.
int32_t nearest_capsule(const Shape& shape, const Fit& fit, const core::Vec3& p);

}  // namespace ge::ragdoll
