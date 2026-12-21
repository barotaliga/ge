// BONES FROM A CLASSIC MODEL'S OWN FRAMES (v_ragdoll): a figure of the table (ragdolls.hpp's
// `ragdoll_shape_of`) falls as a rig derived from its own animation (engine/ragdoll/derive.hpp)
// where its frames split it into parts, and as the table's generic shape (a biped, a quadruped)
// where they do not.
//
// - ONCE A MODEL, BESIDE THE LOAD: the rig is worked out when the model is first read for a map,
//   from its first skin's morph model (every frame the file holds, before the spare frames the
//   bodies are drawn in, in the model's frame and metres), on a thread of its own
//   (`ragdoll_rig_later`: 70 to 150 ms a Quake figure, too long for the map's load), and kept in
//   the reads kept across maps (`ModelMemo::rigs`, by the model's file), so a second map that holds
//   the model reads it again for nothing. A figure that dies before its rig is ready falls as the
//   generic shape (`rig_now`).
// - USED: `RagdollIn::rig` (set where the rig is `derived`) makes a body's bones the rig's, laid
//   over the pose the figure died in (`fit_rig`) and its skin bound by part, blended at the joints
//   (`bind_rig`). A figure drawn at another size than its file's (a mod's `scale`) falls as the
//   generic shape: the rig's parts are measured at the file's size.
// - NOT DERIVED: a model with too few frames or too little motion to split (`Rig::why`), and Quake
//   III Arena's three-part figures (their legs and torso animate apart, ragdolls.hpp's
//   `LimpPoints`), keep the generic shape.
//
// ge:summary v_ragdoll: each classic model's ragdoll bones derived once from its own frames
// ge:keywords ragdoll derive_rig rig derived-bones ragdoll_rig_of bones-from-frames auto-rig
// ge:keywords v_ragdoll morph-model frames rig-cache
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#pragma once

#include <cstdint>
#include <future>
#include <memory>
#include <span>

#include "ragdoll/derive.hpp"
#include "render/morph.hpp"
#include "shooters_edge/client/ragdoll_held.hpp"

namespace shooters_edge::client {

// A rig being worked out on a thread of its own.
using RigLater = std::shared_future<std::shared_ptr<const ge::ragdoll::Rig>>;

// The rig derived from `mesh`'s first `frames` frames (its own, before any spare frames): always a
// rig, `derived` false where the frames do not split it (then its shape is not to be used).
std::shared_ptr<const ge::ragdoll::Rig> ragdoll_rig_of(const ge::render::MorphModel& mesh,
                                                       uint32_t frames);

// `ragdoll_rig_of` started on a thread of its own, the frames copied first (`mesh` may change
// once this returns).
RigLater ragdoll_rig_later(const ge::render::MorphModel& mesh, uint32_t frames);
// The rig `later` gave, once it is ready (null before, or with none started).
const ge::ragdoll::Rig* rig_now(const RigLater& later);

// The body a figure falls as, from its mesh `verts` (world m) over `tris` as it stood at death in
// `frame`: `rig`'s bones fitted to it (`shape` the rig's) and its skin bound by part, or with no
// rig (`rig` null) `shape` fitted and bound by the nearest bone along the skin; every ball at least
// `least_m`. `held` (with a rig) is what the figure holds or carries: the bones are laid on the
// body alone, and each piece goes stiff with the limb whose skin it is nearest (a gun in the hand
// with the hand, one slung with the back).
ge::ragdoll::Body figure_body(const ge::ragdoll::Shape& shape, const ge::ragdoll::Rig* rig,
                              std::span<const ge::core::Vec3> verts, std::span<const uint32_t> tris,
                              const ge::ragdoll::Frame& frame, const ge::core::Vec3& velocity,
                              const ge::ragdoll::Settings& settings, double least_m,
                              ge::ragdoll::Skin& skin, std::span<const HeldPiece> held = {});

// Whether a figure of `verts` vertices drawn at `scale` (its pose's, 1: the file's size) may fall
// as `rig`.
bool rig_fits(const ge::ragdoll::Rig* rig, float scale, uint32_t verts);

}  // namespace shooters_edge::client
