// ge:summary v_ragdoll: each classic model's ragdoll bones derived once from its own frames
// ge:keywords ragdoll derive_rig rig derived-bones ragdoll_rig_of
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#include "shooters_edge/client/ragdoll_rigs.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace shooters_edge::client {

namespace rg = ge::ragdoll;

namespace {

// Every vertex's track over the first `frames` frames of `mesh` (one frame after another), or
// empty with `why` set.
std::vector<ge::core::Vec3> tracks_of(const ge::render::MorphModel& mesh, uint32_t frames,
                                      const char*& why) {
  const uint32_t n = mesh.vertex_count();
  if (frames > mesh.positions.size()) frames = uint32_t(mesh.positions.size());
  if (n == 0 || frames < 2 || mesh.indices.empty()) {
    why = "the model has fewer than two frames";
    return {};
  }
  std::vector<ge::core::Vec3> track(size_t(frames) * n);
  for (uint32_t f = 0; f < frames; f++) {
    const std::vector<float>& at = mesh.positions[f];
    if (at.size() != size_t(n) * 3) {
      why = "the model's frames differ in their vertices";
      return {};
    }
    for (uint32_t v = 0; v < n; v++)
      track[size_t(f) * n + v] = {at[size_t(v) * 3], at[size_t(v) * 3 + 1], at[size_t(v) * 3 + 2]};
  }
  return track;
}

std::shared_ptr<const rg::Rig> derive(const std::vector<ge::core::Vec3>& track, uint32_t verts,
                                      const std::vector<uint32_t>& tris, const char* why) {
  auto rig = std::make_shared<rg::Rig>();
  if (track.empty()) {
    rig->why = why;
    return rig;
  }
  // Quake's and Quake II's figures face +x in their frames (y up): the human skeleton is laid
  // over a biped only when the facing is given.
  *rig = rg::derive_rig(rg::Animation{track, int32_t(verts), tris, {1, 0, 0}});
  return rig;
}

}  // namespace

std::shared_ptr<const rg::Rig> ragdoll_rig_of(const ge::render::MorphModel& mesh, uint32_t frames) {
  const char* why = "";
  return derive(tracks_of(mesh, frames, why), mesh.vertex_count(), mesh.indices, why);
}

RigLater ragdoll_rig_later(const ge::render::MorphModel& mesh, uint32_t frames) {
  const char* why = "";
  return std::async(std::launch::async, derive, tracks_of(mesh, frames, why), mesh.vertex_count(),
                    mesh.indices, why)
      .share();
}

const rg::Rig* rig_now(const RigLater& later) {
  if (!later.valid() || later.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    return nullptr;
  return later.get().get();
}

rg::Body figure_body(const rg::Shape& shape, const rg::Rig* rig,
                     std::span<const ge::core::Vec3> verts, std::span<const uint32_t> tris,
                     const rg::Frame& frame, const ge::core::Vec3& velocity,
                     const rg::Settings& settings, double least_m, rg::Skin& skin) {
  rg::Body body;
  if (rig != nullptr) {
    const rg::RigFit fit = rg::fit_rig(*rig, verts, frame);
    body = rg::make_body(rig->shape, fit.fit, velocity, settings);
    for (int32_t i = 0; i < body.points; i++)
      body.radius[size_t(i)] = std::max(body.radius[size_t(i)], least_m);
    skin = rg::bind_rig(body, fit, verts, {}, tris);
    return body;
  }
  const rg::Fit fit = rg::fit_shape(shape, verts, frame);
  body = rg::make_body(shape, fit, velocity, settings);
  for (int32_t i = 0; i < body.points; i++)
    body.radius[size_t(i)] = std::max(body.radius[size_t(i)], least_m);
  skin = rg::bind_skin(body, verts, {}, tris);
  return body;
}

bool rig_fits(const rg::Rig* rig, float scale, uint32_t verts) {
  return rig != nullptr && rig->derived && std::abs(scale - 1.0f) < 1e-3f &&
         rig->rest.size() == verts;
}

}  // namespace shooters_edge::client
