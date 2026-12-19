// THE HUMAN SKELETON LAID OVER A MODEL. A rig derived from the frames alone follows how the mesh
// moves, so its tree has no anatomy: rooted at a shin or a hip's side, its trunk a star of bones
// from the middle. `anatomical_rig` lays a skeleton built from human anatomy over the model's first
// frame instead, then lets the frames correct it:
//
// - THE TEMPLATE (`anatomy_shape`): a pelvis, a lumbar and a thoracic spine, a neck and a skull,
//   hips and collarbones, thighs, shins, upper arms and forearms; seventeen joints, sixteen bones,
//   each bone's mass its share of a body (a thigh a tenth, the trunk half). Bones sit where they do
//   in a body, not in the middle of the flesh: the spine near the back (the pelvis a third of the
//   trunk's depth from it, the lumbar and thoracic spine a quarter), the skull's pivot behind the
//   middle of the neck, the knees forward of the leg's middle, the ankles behind the foot's. Ranges
//   are a body's: a spine that bends forward a little, a neck that turns a quarter each way, hips,
//   one-way knees and elbows.
// - LANDMARKS on the skin, in the model's frame (up `y`, facing `Animation::forward`; a model
//   whose facing the game does not give keeps the tree): the feet (the farthest reaches along the
//   skin from the trunk, low on each side), the crotch (where the paths up from them meet), the
//   hips a little above it over the middle of each thigh's cross-section (the thigh: the skin
//   reached from its foot over the mesh's own edges, below the crotch), the knees where the leg is
//   halfway down; the shoulders at the trunk's edge below the crown, the hands (the farthest
//   straight reach from each shoulder over that side's skin, never a leg's), elbows and wrists
//   along the way between; each moved in from the skin to the middle of its limb, hips and
//   shoulders level and mirrored. The spine's joints at their depth in the trunk's cross-section,
//   the head above the neck.
// - THE FRAMES then refine it: every vertex goes to the part whose rigid motion over the frames
//   carries it best, among those near it (a gun goes with the hands that hold it; skin above the
//   hips never goes to a leg), and each joint moves toward the point its two parts turn about, at
//   most 6% of the height off its landmark (the spine's 4%). A joint's range is the body's,
//   widened to every angle the frames reach.
//
// A figure the template does not fit (no two feet, no hands, a part left without its vertices)
// keeps the rig derived from the frames alone (`derive_rig` falls back).
//
// ge:summary The human skeleton template fitted over a model's mesh and refined by its frames
// ge:keywords ragdoll anatomy anatomical skeleton template human biped spine pelvis landmarks
// ge:keywords geodesic feet crotch hips shoulders hands auto-rig off-centre bones
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#pragma once

#include "ragdoll/derive.hpp"

namespace ge::ragdoll {

// The anatomical skeleton's shape: its joints (unit-box places of a person standing), bones,
// masses and a body's ranges.
const Shape& anatomy_shape();

// `rig` from the human template laid over `anim` (see above); false, `rig` untouched, when the
// template does not fit the model.
bool anatomical_rig(const Animation& anim, const Derive& d, Rig& rig);

}  // namespace ge::ragdoll
