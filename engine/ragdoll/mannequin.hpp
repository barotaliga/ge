// THE MANNEQUIN: a made-up human for the corpse's tests and labs, where no game's model is at
// hand. One closed skin 56 units tall grown round a dozen and a half bones, walking, looking about
// and swinging its arms for `frames` frames, every vertex stored every frame as a vertex-animated
// model does; a rifle, a piece of mesh of its own, in its right hand; and its marks (marks.hpp).
// It faces +x, y is up, its feet stand on 0. Its first frame is the marked one.
//
// ge:summary A made-up human with a rifle, its frames and marks, for the corpse tests and labs
// ge:keywords ragdoll mannequin sample test-model human body marks surface-nets smooth-union
// ge:skill assets
// ge:test tests/ragdoll_hide_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "ragdoll/hide.hpp"
#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

struct Mannequin {
  int32_t verts = 0, frames = 0;
  std::vector<Vec3> at;  // frames x verts
  std::vector<uint32_t> tris;
  std::vector<uint8_t> limb;  // the truth: the part each vertex was grown round
  Skeleton skeleton;          // its marks

  MeshFrames mesh() const { return {at, verts, frames, 0, tris}; }
};

// `cell` is how coarse its mesh is, in units; `armed` puts the rifle in its hand.
Mannequin make_mannequin(int32_t frames = 24, double cell = 1.5, bool armed = true);

// Its marks, as the text of a marks file.
const char* mannequin_marks();

}  // namespace ge::ragdoll
