// THE PARTS OF A MESH, READ OFF ITS FRAMES. A vertex-animated model (every frame stores every
// vertex) has no skeleton, but its frames say which vertices move together: those that keep their
// distances across every frame are one rigid part, and two parts turn about a point both carry
// alike. `part_tree` finds the parts, the point between each two that belong together, and the
// tree they hang in; `draft_human` (draft.hpp) reads a person out of it.
//
// - PARTS: vertices at one place in every frame (a seam's copies) are welded; then neighbours along
//   the mesh's edges are merged, the cheapest first, where the cost of a merge is how much worse
//   one rigid motion fits the two together than each its own (the mean squared mismatch a frame);
//   merging stops when the cheapest would leave a mismatch over `PartSplit::rigid_share` of the
//   model's size. Parts left smaller than `PartSplit::least_part` of the vertices join their
//   cheapest neighbour (a ring of skin at a joint that bends with both).
// - JOINTS: for every two parts, the point that moves the same in both across the frames (least
//   squares over their rigid motions), drawn toward the skin between them where a hinge leaves it
//   free along its axis. The tree is the cheapest set of joints that joins every part (a hand
//   resting on a hip touches it but moves apart from it, so the wrist wins).
//
// Exact IEEE arithmetic and sqrt: the tree is a pure function of the frames. It allocates (once a
// model, not once a death) and takes a tenth of a second or two.
//
// ge:summary The rigid parts a mesh's animation frames show, their joints and the tree they hang in
// ge:keywords ragdoll part_tree parts rigid-parts joints tree frames vertex-animation clustering
// ge:keywords draft auto-rig bone-derivation horn quaternion kruskal
// ge:skill assets
// ge:test tests/ragdoll_part_tree_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "ragdoll/hide.hpp"

namespace ge::ragdoll {

struct PartSplit {
  double rigid_share = 0.006;  // the most a part's vertices stray from one rigid motion (RMS a
                               // frame), of the model's size
  double least_part = 0.01;    // a part with fewer of the vertices joins a neighbour
  int32_t max_frames = 60;     // frames read, spread evenly over the animation
};

// The most parts a tree keeps: past it the cheapest two are merged.
inline constexpr int32_t kTreeParts = 12;

struct PartTree {
  int32_t parts = 0;  // 0: nothing to hang together, and `why`
  const char* why = "";
  std::vector<uint8_t> part;                 // each vertex's part
  std::array<int32_t, kTreeParts> parent{};  // each part's parent (-1: the root)
  std::array<Vec3, kTreeParts> joint{};      // where it turns on its parent, in the marked frame
};

// The parts `mesh` moves in, laid out in its marked frame.
PartTree part_tree(const MeshFrames& mesh, const PartSplit& split = {});

}  // namespace ge::ragdoll
