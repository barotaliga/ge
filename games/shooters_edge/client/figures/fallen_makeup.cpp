// See fallen_makeup.hpp.
//
// ge:summary Reads a figure's marks, ties its skin to its bones and carves it, on a thread
// ge:keywords ragdoll makeup corpse-marks makeup_later draft_human carve make_hide
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/client/figures/fallen_makeup.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "core/output.hpp"
#include "ragdoll/marks.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace rg = ge::ragdoll;
using ge::core::Vec3;

namespace {

// Quake's and Quake II's figures face +x in their frames, Quake III Arena's joined ones too.
constexpr Vec3 kForward{1, 0, 0};

rg::MeshFrames mesh_of(const MakeupFrames& m) {
  rg::MeshFrames f;
  f.at = m.at;
  f.verts = int32_t(m.verts);
  f.frames = int32_t(m.frames);
  f.marked = m.marked;
  f.tris = m.tris;
  return f;
}

}  // namespace

MakeupFrames makeup_frames(const ge::render::MorphModel& mesh, uint32_t frames) {
  MakeupFrames out;
  const uint32_t n = mesh.vertex_count();
  frames = std::min(frames, uint32_t(mesh.positions.size()));
  if (n == 0 || mesh.indices.empty()) return out;
  for (uint32_t f = 0; f < frames; f++)
    if (mesh.positions[f].size() != size_t(n) * 3) return out;
  out.verts = n;
  out.frames = frames;
  out.tris = mesh.indices;
  out.at.reserve(size_t(frames) * n);
  for (uint32_t f = 0; f < frames; f++) {
    const std::vector<float>& at = mesh.positions[f];
    for (size_t v = 0; v < size_t(n) * 3; v += 3)
      out.at.push_back(mirrored({at[v], at[v + 1], at[v + 2]}));
  }
  return out;
}

std::shared_ptr<const Makeup> make_up(const rg::Skeleton& skeleton, const MakeupFrames& mesh) {
  if (mesh.verts == 0 || mesh.frames == 0 || skeleton.parts <= 0) return nullptr;
  auto m = std::make_shared<Makeup>();
  m->hide = rg::make_hide(skeleton, mesh_of(mesh));
  if (m->hide.physique.parts <= 0) return nullptr;
  m->tris = mesh.tris;
  m->carving = rg::carve(m->hide, m->tris);
  return m;
}

std::shared_ptr<const Makeup> make_up_human(const MakeupFrames& mesh, const rg::DraftKnown& known) {
  if (mesh.verts == 0) return nullptr;
  rg::Skeleton man;
  if (!rg::draft_human(mesh_of(mesh), kForward, man, known)) return nullptr;
  return make_up(man, mesh);
}

MakeupLater makeup_later(const ge::render::MorphModel& mesh, uint32_t frames,
                         std::span<const std::string> names, std::string_view marks,
                         std::string_view path) {
  if (marks == kHumanMarks)
    return std::async(
               std::launch::async, [](const MakeupFrames& m) { return make_up_human(m); },
               makeup_frames(mesh, frames))
        .share();
  rg::MarksRead read = rg::read_marks(marks);
  if (!read.ok) {
    ge::core::output::status("shooters_edge: " + std::string(path) +
                             " keeps the game's death: " + read.error);
    return {};
  }
  int32_t marked = 0;
  if (const std::string& pose = read.skeleton.pose; !pose.empty() && pose != "-") {
    const auto at = std::ranges::find(names, pose);
    if (at == names.end()) {
      ge::core::output::status("shooters_edge: " + std::string(path) +
                               " keeps the game's death: its marks are for the frame '" + pose +
                               "', which this copy of the model does not have");
      return {};
    }
    marked = int32_t(at - names.begin());
  }
  return makeup_later(mesh, frames, read.skeleton, marked);
}

MakeupLater makeup_later(const ge::render::MorphModel& mesh, uint32_t frames,
                         const rg::Skeleton& skeleton, int32_t marked) {
  MakeupFrames m = makeup_frames(mesh, frames);
  if (marked < 0 || uint32_t(marked) >= m.frames) return {};
  m.marked = marked;
  return std::async(std::launch::async, make_up, skeleton, std::move(m)).share();
}

MakeupLater makeup_later(MakeupFrames mesh, std::string_view marks, const JointsKnown& known,
                         std::string_view path) {
  if (mesh.verts == 0 || mesh.frames == 0) return {};
  if (marks == kHumanMarks)
    return std::async(
               std::launch::async,
               [known](const MakeupFrames& m) {
                 return make_up_human(m, {.waist = &known.waist, .nape = &known.nape});
               },
               std::move(mesh))
        .share();
  rg::MarksRead read = rg::read_marks(marks);
  if (!read.ok) {
    ge::core::output::status("shooters_edge: " + std::string(path) +
                             " keeps the game's death: " + read.error);
    return {};
  }
  return std::async(std::launch::async, make_up, std::move(read.skeleton), std::move(mesh)).share();
}

std::shared_ptr<const Makeup> makeup_now(const MakeupLater& later) {
  if (!later.valid() || later.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    return nullptr;
  return later.get();
}

}  // namespace shooters_edge::client
