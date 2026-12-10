// MADE-UP ANIMATED MODELS for the rig derivation's tests and lab, where no game's model is at hand:
// limbs as tubes of rings round a little skeleton, each limb turned about its joint frame by frame
// (a sine of its own pace and phase, about its own axis, on top of its parent's turn), every
// vertex stored every frame as a vertex-animated model does. A limb's first ring is joined to its
// parent's nearest ring by a band of skin, so triangles cross every joint as on a game's model; a
// `strap` joins a limb's last ring to another limb (a gun hand held on the hip). The truth comes
// with each: every vertex's limb and every limb's joint.
//
// - `sample_hinge`: two tubes end to end, the second folding at the joint between them.
// - `sample_limb`: three tubes end to end, each joint at its own pace.
// - `sample_figure`: a figure 56 units tall (a torso, a head, two arms of two parts, two legs of
// two
//   parts) walking, its right hand strapped to its hip and holding a gun forward (a tube that is
//   part of the forearm: its vertices count as the forearm's).
// - `sample_blob`: one tube that breathes (its rings swell and shrink): nothing splits it.
//
// ge:summary Made-up vertex-animated models (hinge, limb, figure, blob) for the ragdoll rig tests
// ge:keywords ragdoll sample samples test-model vertex-animation frames tubes hinge limb figure
// ge:keywords blob truth derive
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "ragdoll/body.hpp"

namespace ge::ragdoll {

struct SampleModel {
  const char* name = "";
  int32_t verts = 0, frames = 0;
  std::vector<Vec3> frame;  // every frame's vertices, one frame after another
  std::vector<uint32_t> triangles;
  std::vector<uint8_t> limb;  // each vertex's limb: the truth
  int32_t limbs = 0;
  std::vector<int32_t> parent;  // each limb's parent (-1: the root)
  std::vector<Vec3> pivot;      // each limb's joint in the first frame
};

SampleModel sample_hinge(int32_t frames = 24);
SampleModel sample_limb(int32_t frames = 32);
SampleModel sample_figure(int32_t frames = 48);
SampleModel sample_blob(int32_t frames = 24);

}  // namespace ge::ragdoll
