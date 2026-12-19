// BONES DERIVED FROM A MODEL'S OWN ANIMATION. A vertex-animated model (every frame stores every
// vertex) has no skeleton, but its frames say which vertices move together: those that keep their
// distances across every frame are one rigid part, and a part is a bone. `derive_rig` reads every
// frame once per model and gives a RIG: the parts, the joints between them, a tree of bones over
// them as a `Shape` the existing `Body` takes, and the ranges the animations bend each joint
// through. At death `fit_rig` lays the rig over the pose the creature died in (each part's rigid
// placement from its first-frame vertices to where they are now), and `bind_rig` binds the mesh to
// the body by part membership, blended along the skin at the joints.
//
// - PARTS: vertices at one place in every frame (a seam's copies) are welded; then neighbours along
//   the mesh's edges are merged, the cheapest first, where the cost of a merge is how much worse
//   one rigid motion fits the two together than each its own (the mean squared mismatch a frame);
//   merging stops when the cheapest would leave a mismatch over `Derive::rigid_share` of the
//   model's size. Parts left smaller than `Derive::least_part` of the vertices join their cheapest
//   neighbour (a ring of skin at a joint that bends with both).
// - JOINTS: for every two parts, the point that moves the same in both across the frames (least
//   squares over their rigid motions), drawn toward the skin between them where a hinge leaves it
//   free along its axis. The tree is the cheapest set of joints that joins every part (a hand
//   resting on a hip touches it but moves apart from it, so the wrist wins); its root is the
//   steadiest of the big parts.
// - BONES: each part runs from its joint to the joint of each part hung off it, or, with none, to
//   its tip; the root's bones run from its middle. A part's second bone is held rigid to its first.
//   A joint's range is the range of angles the animations bend it through, widened by
//   `Derive::widen_deg`. A part's mass is by its volume (the root of its spread's determinant).
// - NOT SPLIT: a model whose animations move it as one piece (a fish's sway too slight, a blob's
//   pulse) gives no rig (`Rig::derived` false, `Rig::why` says what), and the game keeps a generic
//   shape for it.
//
// Exact IEEE arithmetic and sqrt; the angles through the engine's own acos. A rig is a pure
// function of the frames; it allocates (once per model, not per death).
//
// ge:summary Ragdoll bones derived from a model's animation frames: rigid parts, joints, the tree
// ge:keywords ragdoll derive derive_rig fit_rig bind_rig rig rigid-parts joints skeleton
// ge:keywords vertex-animation frames clustering kabsch horn quaternion auto-rig bone-derivation
// ge:keywords ties tie mesh-joined-parts
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "core/quat.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"

namespace ge::ragdoll {

// A model's animation: `frames` holds every frame's vertices one frame after another (frame f's
// vertex v at f * verts + v), the first frame the rest the rig is laid out in; `triangles` three
// indices each.
struct Animation {
  std::span<const Vec3> frames;
  int32_t verts = 0;
  std::span<const uint32_t> triangles;
  Vec3 forward{0, 0, 0};  // the way the model faces in its frames (y up); zero: unknown, so
                          // no human skeleton (`Derive::anatomy`), the tree alone
};

struct Derive {
  double rigid_share = 0.012;  // the most a part's vertices stray from one rigid motion (RMS a
                               // frame), of the model's size
  double least_part = 0.02;    // a part with fewer of the vertices joins a neighbour
  int32_t max_frames = 48;     // frames read, spread evenly over the animation
  double widen_deg = 15;       // each joint's range, wider each way than the animations bend it
  bool anatomy = true;         // fit the human skeleton first (anatomy.hpp); the tree when it
                               // does not fit
};

// The most parts a rig keeps (each needs a bone or more in `kMaxBones`).
inline constexpr int32_t kMaxParts = 12;

struct Rig {
  bool derived = false;
  bool anatomical = false;  // the human skeleton fitted (anatomy.hpp), not the tree of parts
  const char* why = "";     // why not, when not derived
  Shape shape;              // its joints' unit-box places unused
  int32_t parts = 0;
  std::vector<uint8_t> part;                      // each vertex's part
  std::array<int8_t, kMaxParts> parent{};         // each part's parent (-1: the root)
  std::array<uint8_t, kMaxBones> part_of{};       // each bone's part
  std::array<Vec3, kMaxJoints> joint_rest{};      // each joint in the first frame
  std::array<uint8_t, kMaxJoints> joint_parts{};  // a joint's parts: 1 (a tip, a middle) or 2
  std::array<std::array<uint8_t, 2>, kMaxJoints> joint_part{};
  std::vector<Vec3> rest;  // the first frame's vertices
  double size = 1;         // the rest's bounding box diagonal
  int32_t frames_read = 0;
  // Skin between parts the tree does not join (two parts with others between them, a mesh's long
  // triangle across them): one edge for each such pair, its two vertices and the shortest and
  // longest the frames make it. `fit_rig` holds the body to that range (`Fit::tie`), so bends at
  // the joints between, each inside its own range, cannot add up past what the animation does.
  struct Tie {
    uint32_t a = 0, b = 0;
    double lo = 0, hi = 0;
  };
  std::vector<Tie> ties;
  double mismatch = 0;  // the worst part's RMS stray from its rigid motion, of the size
};

// The rig of `anim`, or one with `derived` false.
Rig derive_rig(const Animation& anim, const Derive& d = {});

// A rig laid over one pose (`pose`: the model's vertices as it died, as many as the rig's, in the
// world) in the creature's `frame` (its up and forward orient the bones' fins): the `Fit` for
// `make_body(rig.shape, ...)`, and the bone each vertex goes with.
struct RigFit {
  Fit fit;
  std::vector<uint8_t> bone;
  bool by_area = false;  // the skin blended by area (the human skeleton's)
};
RigFit fit_rig(const Rig& rig, std::span<const Vec3> pose, const Frame& frame);

// How far round a vertex `bind_rig` blends the bones along the skin, of the body's height. The
// `ragdoll-derived` lab's sweep over three death poses of its walking figure: unblended, the skin's
// worst edge stretched 5 to 6 times (the limbs bend and twist past where the animation takes them,
// and the bands of skin across the joints follow one side only); 0.08, 2.1 to 2.6; 0.22, 1.5 to
// 1.6, under the generic biped's 1.7 to 1.9.
inline constexpr double kRigSmooth = 0.22;

// The mesh bound to the body made from `fit`: each vertex to its part's bone, blended along the
// skin within `smooth` of the body's height (0: none).
Skin bind_rig(const Body& body, const RigFit& fit, std::span<const Vec3> verts,
              std::span<const Vec3> normals, std::span<const uint32_t> triangles,
              double smooth = kRigSmooth);

// The rigid motion that best carries `from` onto `to` (same count, weights equal): the turn, and
// where `from`'s centre goes. The best turn is Horn's: the top eigenvector of a 4x4 built from the
// two sets' spread.
struct Motion {
  core::Quat turn = core::identity();
  Vec3 from_centre{0, 0, 0}, to_centre{0, 0, 0};
};
Motion best_motion(std::span<const Vec3> from, std::span<const Vec3> to);
Vec3 apply(const Motion& m, const Vec3& p);

}  // namespace ge::ragdoll
