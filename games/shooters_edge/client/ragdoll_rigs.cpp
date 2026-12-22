// ge:summary v_ragdoll: each classic model's ragdoll bones derived once from its own frames
// ge:keywords ragdoll derive_rig rig derived-bones ragdoll_rig_of
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#include "shooters_edge/client/ragdoll_rigs.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>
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

// `fit_rig` on the body's vertices alone, every held piece then given the bone of the body's vertex
// nearest it: a gun let go, or put from the hand to the back between two frames, would else drag
// the limb it rode in the rest pose out of its place.
rg::RigFit fit_around(const rg::Rig& rig, std::span<const ge::core::Vec3> verts,
                      std::span<const HeldPiece> held, const rg::Frame& frame) {
  std::vector<uint8_t> piece(verts.size(), 0);
  for (size_t h = 0; h < held.size(); h++)
    for (const uint32_t v : held[h].verts) piece[v] = uint8_t(h + 1);
  rg::Rig bare;
  bare.derived = rig.derived;
  bare.anatomical = rig.anatomical;
  bare.shape = rig.shape;
  bare.parts = rig.parts;
  bare.parent = rig.parent;
  bare.part_of = rig.part_of;
  bare.joint_rest = rig.joint_rest;
  bare.joint_parts = rig.joint_parts;
  bare.joint_part = rig.joint_part;
  bare.size = rig.size;
  std::vector<ge::core::Vec3> body;
  for (size_t v = 0; v < verts.size(); v++) {
    if (piece[v] != 0) continue;
    bare.part.push_back(rig.part[v]);
    bare.rest.push_back(rig.rest[v]);
    body.push_back(verts[v]);
  }
  rg::RigFit fit = rg::fit_rig(bare, body, frame);
  std::vector<uint8_t> all(verts.size(), 0);
  for (size_t v = 0, b = 0; v < verts.size(); v++)
    if (piece[v] == 0) all[v] = fit.bone[b++];
  for (const HeldPiece& h : held)
    for (const uint32_t v : h.verts) all[v] = all[h.near];
  fit.bone = std::move(all);
  return fit;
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
                     const rg::Settings& settings, double least_m, rg::Skin& skin,
                     std::span<const HeldPiece> held) {
  rg::Body body;
  if (rig != nullptr) {
    const rg::RigFit fit =
        held.empty() ? rg::fit_rig(*rig, verts, frame) : fit_around(*rig, verts, held, frame);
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
