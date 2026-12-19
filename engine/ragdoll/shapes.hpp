// THE SHAPES A LIMP BODY CAN HAVE, and how one is fitted to a creature's mesh at the moment it
// dies. A SHAPE is joints placed in a unit box (x across, -0.5..0.5; y up, 0..1; z forward,
// -0.5..0.5), the bones between them with each one's share of the mass, and the range of angle
// at each joint where two bones meet. Four built in: `biped()` (pelvis, spine, neck and head, two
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

// The angle at the joint two bones share, between their far ends: 180 straight.
struct LimitDef {
  double min_deg, max_deg;  // -1 both: held at the pose it died in
  uint8_t parent, child;    // bones
  int8_t hinge;             // +1: the child's far end stays behind the parent's front fin (a knee);
                            // -1: ahead of it (an elbow); 0: either side
  // A derived hinge: the side the child folds to, off the parent's line through the joint, in the
  // rig's rest space (unit; zero for none). `fit_rig` turns the parent's front fin away from it.
  core::Vec3 fold{0, 0, 0};
  // How far the child may turn about its own length against the parent, from the pose it died
  // in, each way (a head: 90); 0: free.
  double twist_deg = 0;
  // How far the child may lean across the parent, toward or away from its side fin, from the pose
  // it died in, each way (a waist: a few degrees, so a leaning trunk cannot swing round its hips);
  // 0: free.
  double lean_deg = 0;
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

// The most skin balls (`Fit::probe`) a bone carries.
inline constexpr int32_t kMaxProbes = 3;

// A ball that holds a bulge of skin out of the world: where it is at death, and its radius.
struct Probe {
  core::Vec3 at{0, 0, 0};
  double radius = 0;
};

// The most ties (`Fit::tie`) a fit holds.
inline constexpr int32_t kMaxTies = 10;

// Two skin points, each rigid with its bone (where it is at death), held between `lo` and `hi`
// apart.
struct Tie {
  uint8_t bone_a = 0, bone_b = 0;
  core::Vec3 at_a{0, 0, 0}, at_b{0, 0, 0};
  double lo = 0, hi = 0;
};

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
  // A bone's front fin, where the fit knows better than the body's forward (a derived hinge's
  // parent: away from the side it folds to); zero: off the body's forward.
  std::array<core::Vec3, kMaxBones> front{};
  // Each bone's skin balls (`add_probes`): where its skin bulges past the balls at its ends (a
  // flat chest, a fist round a gun), rigid with the bone, so the body lies on its skin, not in it.
  std::array<std::array<Probe, kMaxProbes>, kMaxBones> probe{};
  std::array<uint8_t, kMaxBones> probes{};
  // Skin points held apart within the range the animation keeps them (derived rigs: `Rig::ties`).
  std::array<Tie, kMaxTies> tie{};
  int32_t ties = 0;
  double height = 1;
};

// `shape` fitted to the mesh `points` (world places, the pose it died in) in `frame`. An empty
// mesh fits a unit box at the origin.
Fit fit_shape(const Shape& shape, std::span<const core::Vec3> points, const Frame& frame);

// The bone of `shape` whose capsule in `fit` holds `p` deepest: the least distance from its axis as
// a share of its capsule radius.
int32_t nearest_capsule(const Shape& shape, const Fit& fit, const core::Vec3& p);

}  // namespace ge::ragdoll
