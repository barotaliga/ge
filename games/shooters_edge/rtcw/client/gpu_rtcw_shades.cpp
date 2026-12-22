// The frame's shades and ripples as meshes (gpu_rtcw_shades.hpp).
//
// ge:summary Each body's floor traced, its shades cut to the map, its ripple laid on the water
// ge:keywords rtcw return-to-castle-wolfenstein shadow blob-shadow ripple cut_rtcw_mark
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_shades.hpp"

#include <algorithm>
#include <iterator>
#include <string>

#include "shooters_edge/rtcw/client/gpu_rtcw_hits.hpp"
#include "shooters_edge/rtcw/client/rtcw_mark.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::brush::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

constexpr size_t kMostPoints = 4096;
constexpr uint32_t kRipples = 16;
constexpr float kPoint[3] = {};

}  // namespace

void RtcwShadesDrawn::read(const ThingsRead& r) {
  const auto material = [&r](const char* name) {
    return ba::add_entity_material(*r.scene, *r.book, *r.pictures, std::string(name));
  };
  materials_ = {material("markShadowFoot"), material("markShadowTorso")};
  ripple_material_ = material("wake");
}

ba::MeshRoom RtcwShadesDrawn::room() {
  constexpr auto kPoints = static_cast<uint32_t>(kMostPoints);
  return {static_cast<uint32_t>(kRtcwShadeKinds) + kRipples, kPoints + kRipples * 4,
          kPoints * 3 + kRipples * 6, 0};
}

void RtcwShadesDrawn::begin() {
  used_ = points_ = 0;
  ripples_.clear();
}

void RtcwShadesDrawn::step(const RtcwShadeBody& body, ge::brush::BrushTracer& tracer,
                           const ge::brush::Map& map, const RtcwShadeEye& eye) {
  const float from[3] = {body.at[0], body.at[1], body.at[2]};
  const float down[3] = {from[0], from[1], from[2] - kRtcwShadeDeep};
  const ge::brush::Trace met = tracer.trace(from, down, kPoint, kPoint, gc::kRtcwMaskPlayerSolid);
  RtcwShadeGround ground{.share = met.start_solid ? 0 : met.fraction};
  std::copy_n(met.end, 3, ground.at.begin());
  if (met.fraction < 1 && !met.start_solid) std::copy_n(met.plane.n, 3, ground.way.begin());
  asked_.clear();
  shade_rtcw_body(body, ground, eye, &asked_);
  for (const RtcwShade& shade : asked_) {
    if (used_ == cuts_.size()) cuts_.emplace_back();
    Cut& to = cuts_[used_];
    float at[3], way[3];
    std::ranges::copy(shade.at, std::begin(at));
    std::ranges::copy(shade.way, std::begin(way));
    if (cut_rtcw_mark(map, at, way, shade.turn, shade.half, &to.cut) == 0) continue;
    if (points_ + to.cut.points.size() > kMostPoints) return;
    to.shade = shade;
    points_ += to.cut.points.size();
    ++used_;
  }
  if (ripples_.size() >= kRipples) return;
  RtcwHitWorld world;
  world.wet = [&](const float(&at)[3]) { return (tracer.contents(at) & gc::kRtcwMaskWater) != 0; };
  world.trace = [&](const float(&a)[3], const float(&b)[3], bool) {
    const ge::brush::Trace t = tracer.trace(a, b, kPoint, kPoint, gc::kRtcwMaskWater);
    RtcwHitTrace out{.fraction = t.fraction, .inside = t.start_solid};
    std::copy_n(t.end, 3, out.end);
    return out;
  };
  if (const auto ripple = ripple_rtcw_body(body.at, world)) ripples_.push_back(*ripple);
}

void RtcwShadesDrawn::add(g3::MeshList& list) const {
  const std::span<const Cut> cuts(cuts_.data(), used_);
  for (size_t kind = 0; kind < kRtcwShadeKinds; ++kind) {
    if (materials_[kind] == g3::kNoMaterial) continue;
    size_t points = 0, corners = 0;
    for (const Cut& c : cuts) {
      if (static_cast<size_t>(c.shade.kind) != kind) continue;
      points += c.cut.points.size();
      corners += rtcw_cut_corners(c.cut);
    }
    if (points == 0) continue;
    ba::PlacedMesh mesh;
    mesh.material = materials_[kind];
    const g3::MeshList::Open open =
        list.add(mesh, static_cast<uint32_t>(points), static_cast<uint32_t>(corners));
    uint32_t vertex = 0;
    size_t corner = 0;
    for (const Cut& c : cuts) {
      if (static_cast<size_t>(c.shade.kind) != kind) continue;
      const auto dark = static_cast<uint8_t>(c.shade.dark * 255);
      float way[3];
      std::ranges::copy(c.shade.way, std::begin(way));
      put_rtcw_cut(open, c.cut, way, {dark, dark, dark, 255}, &vertex, &corner);
    }
  }
  if (ripple_material_ == g3::kNoMaterial) return;
  for (const std::array<float, 3>& at : ripples_) {
    ba::PlacedMesh mesh;
    mesh.material = ripple_material_;
    put_rtcw_flat(list.add(mesh, 4, 6), at, kRtcwRippleHalf);
  }
}

}  // namespace shooters_edge::client
