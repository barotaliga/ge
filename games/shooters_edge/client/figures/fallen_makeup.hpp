// WHAT A FIGURE IS MADE OF, for the body it leaves when it dies (v_ragdoll, fallen.hpp): its bones,
// its flesh and its gear, its skin tied to them, and where it comes apart. Worked out once a model,
// on a thread of its own: until it is ready a figure keeps the game's own death.
//
// - THE BONES come from the marks its game gives it (ClientModule::corpse_marks: a table by model
//   file, engine/ragdoll/marks.hpp's text), a player figure without marks from its shape
//   (`kHumanMarks`, engine/ragdoll/draft.hpp), and a figure of our own from the skeleton it was
//   built with (own_skeleton.hpp). A figure with neither, or whose marks do not fit it, dies as the
//   game animates it.
// - THE FRAME. Bodies are built and stepped in their own right-handed frame: metres of the model
//   as drawn at scale 1, x forward, y up and z to the figure's RIGHT. The world as drawn has z the
//   other way, so a body's places are the world's with z turned (`mirrored`, FallenPlace).
//
// ge:summary Each model's bones, flesh, gear and seams for its fallen body, made once off the frame
// ge:keywords ragdoll makeup corpse-marks makeup_later makeup_now hide carving bones
// ge:keywords right-handed mirrored v_ragdoll
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <cstdint>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/quat.hpp"
#include "ragdoll/carve.hpp"
#include "ragdoll/draft.hpp"
#include "ragdoll/hide.hpp"
#include "render/morph.hpp"

namespace shooters_edge::client {

// One model made up. The corpses built on it hold it (`std::shared_ptr`): its physique outlives
// them.
struct Makeup {
  ge::ragdoll::Hide hide;
  ge::ragdoll::Carving carving;
  std::vector<uint32_t> tris;  // the model's own
  uint32_t verts() const { return carving.verts; }
};
using MakeupLater = std::shared_future<std::shared_ptr<const Makeup>>;

// A place or a way of the world as drawn in a body's right-handed frame, and back.
inline ge::core::Vec3 mirrored(const ge::core::Vec3& p) { return {p.x, p.y, -p.z}; }

// A model's frames as a body reads them: `at` every frame's vertices one after another, in the
// body's frame; `marked` the frame its bones are marked in.
struct MakeupFrames {
  std::vector<ge::core::Vec3> at;
  std::vector<uint32_t> tris;
  uint32_t verts = 0, frames = 0;
  int32_t marked = 0;
};
MakeupFrames makeup_frames(const ge::render::MorphModel& mesh, uint32_t frames);

// `skeleton`'s bones in `mesh`, made now (what the calls below run on their thread).
std::shared_ptr<const Makeup> make_up(const ge::ragdoll::Skeleton& skeleton,
                                      const MakeupFrames& mesh);
// The man in `mesh` (`known`: where his joints are known), made now; null when it is not built
// like one.
std::shared_ptr<const Makeup> make_up_human(const MakeupFrames& mesh,
                                            const ge::ragdoll::DraftKnown& known = {});

// `mesh`'s first `frames` frames (named `names`) made up by `marks` (a marks text or
// `kHumanMarks`) on a thread of its own, the frames copied first. Not valid when the marks do not
// read or name a frame the model does not have, with the reason in the log (`path` names it).
MakeupLater makeup_later(const ge::render::MorphModel& mesh, uint32_t frames,
                         std::span<const std::string> names, std::string_view marks,
                         std::string_view path);
// The same by a skeleton known already, marked in frame `marked`.
MakeupLater makeup_later(const ge::render::MorphModel& mesh, uint32_t frames,
                         const ge::ragdoll::Skeleton& skeleton, int32_t marked);

// Where a player hung together of a mesh for the legs, one for the trunk and one for the head is
// jointed, in the body's frame in the marked pose.
struct JointsKnown {
  ge::core::Vec3 waist{0, 0, 0}, nape{0, 0, 0};
};
// `mesh`'s frames, gathered already, made up by `marks` (a marks text: its bones are marked in
// `mesh.marked` whatever pose it names; or `kHumanMarks`, with the joints `known`).
MakeupLater makeup_later(MakeupFrames mesh, std::string_view marks, const JointsKnown& known,
                         std::string_view path);

// What `later` gave, once it is ready (null before, with none started, and for a model that could
// not be made up).
std::shared_ptr<const Makeup> makeup_now(const MakeupLater& later);

}  // namespace shooters_edge::client
