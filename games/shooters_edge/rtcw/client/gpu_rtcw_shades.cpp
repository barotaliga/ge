// The frame's shades and ripples as meshes (gpu_rtcw_shades.hpp).
//
// ge:summary The floor under each body traced, its shades cut to the map, its ripple laid on
// ge:summary the water
// ge:keywords rtcw return-to-castle-wolfenstein shadow blob-shadow ripple cut_rtcw_mark
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_shades.hpp"

#include <algorithm>
#include <iterator>
#include <span>
#include <string>

#include "core/math.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_hits.hpp"
#include "shooters_edge/rtcw/client/rtcw_mark.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::brush::app;
namespace gc = ge::classic;
namespace gd = ge::detail;
namespace g3 = ge::gen3;

constexpr float kPoint[3] = {};

// What the engine asks of the map as it lays a frame's shades.
struct Floor {
  ge::brush::BrushTracer& tracer;
  const ge::brush::Map& map;
  bool single;  // the campaign has a shade under one who stands inside something, a match none
  ge::brush::MarkCut& cut;
};

bool floor_under(void* ctx, const gd::Vec3& from, double reach, gd::Vec3* at, gd::Vec3* normal) {
  const Floor& in = *static_cast<Floor*>(ctx);
  const std::array<float, 3> top = rtcw_of_engine(from);
  const float start[3] = {top[0], top[1], top[2]};
  const float down[3] = {top[0], top[1], top[2] - static_cast<float>(reach)};
  const ge::brush::Trace met =
      in.tracer.trace(start, down, kPoint, kPoint, gc::kRtcwMaskPlayerSolid);
  if (met.start_solid) {
    *at = from, *normal = {0, 1, 0};
    return in.single;
  }
  *at = rtcw_to_engine({met.end[0], met.end[1], met.end[2]});
  *normal = rtcw_to_engine({met.plane.n[0], met.plane.n[1], met.plane.n[2]});
  return met.fraction < 1;
}

void lay_on_map(void* ctx, const gd::ShadeLaw& law, const gd::ShadeSpot& spot,
                std::vector<gd::ShadeVertex>& out) {
  constexpr double kDegrees = 180 / ge::core::kPi;
  const Floor& in = *static_cast<Floor*>(ctx);
  gd::Vec3 from = spot.ground;
  const bool round = spot.kind == &law.kinds[kRtcwRoundShade];
  if (round) from.y -= law.lift_m;  // pressed from the floor itself
  float at[3], way[3];
  std::ranges::copy(rtcw_of_engine(from), std::begin(at));
  std::ranges::copy(rtcw_of_engine(spot.normal), std::begin(way));
  cut_rtcw_mark(in.map, at, way, static_cast<float>(spot.turn_rad * kDegrees),
                static_cast<float>(spot.half_m), &in.cut);
  for (const ge::brush::MarkPiece& p : in.cut.pieces)
    for (uint32_t n = 2; n < p.count; ++n)
      for (const uint32_t corner : {p.first, p.first + n - 1, p.first + n}) {
        const ge::brush::MarkPoint& c = in.cut.points[corner];
        out.push_back({rtcw_to_engine({c.pos[0], c.pos[1], c.pos[2]}), static_cast<double>(c.s),
                       static_cast<double>(c.t), spot.strength});
      }
}

RtcwHitWorld liquids(ge::brush::BrushTracer& tracer) {
  RtcwHitWorld world;
  world.wet = [&tracer](const float(&at)[3]) {
    return (tracer.contents(at) & gc::kRtcwMaskWater) != 0;
  };
  world.trace = [&tracer](const float(&a)[3], const float(&b)[3], bool) {
    const ge::brush::Trace t = tracer.trace(a, b, kPoint, kPoint, gc::kRtcwMaskWater);
    RtcwHitTrace out{.fraction = t.fraction, .inside = t.start_solid};
    std::copy_n(t.end, 3, out.end);
    return out;
  };
  return world;
}

}  // namespace

void RtcwShadesDrawn::read(const ThingsRead& r) {
  const auto material = [&r](const char* name) {
    return ba::add_entity_material(*r.scene, *r.book, *r.pictures, std::string(name));
  };
  materials_ = {material("markShadowFoot"), material("markShadowTorso")};
  ripple_material_ = material("wake");
  if (!r.figures.empty() && r.figures[0] == "multi") release_ = gc::RtcwRelease::kMulti;
  law_ = rtcw_shade_law(release_);
}

ba::MeshRoom RtcwShadesDrawn::room() {
  const uint32_t shades = rtcw_shade_law(gc::RtcwRelease::kSingle).most_verts;
  const uint32_t ripples = rtcw_wade_law().with.most;
  return {2 + ripples, shades + ripples * 4, shades + ripples * 6, 0};
}

void RtcwShadesDrawn::begin() {
  bodies_.clear();
  waders_.clear();
}

void RtcwShadesDrawn::lay(ge::brush::BrushTracer& tracer, const ge::brush::Map& map,
                          const RtcwShadeEye& eye, int32_t now_ms) {
  parts_.resize(bodies_.size());
  casting_.clear();
  for (size_t n = 0; n < bodies_.size(); ++n)
    casting_.push_back(
        {.at = rtcw_to_engine(bodies_[n].at),
         .parts = std::span(parts_[n]).first(shade_rtcw_body(bodies_[n], eye, &parts_[n])),
         .one_ground = true});
  Floor floor{tracer, map, release_ == gc::RtcwRelease::kSingle, cut_};
  gd::lay_shades(shades_, law_, {.ctx = &floor, .ground = floor_under, .lay = lay_on_map},
                 rtcw_to_engine(eye.at), casting_);
  const RtcwHitWorld world = liquids(tracer);
  gd::step_wading(rings_, wade_law_, rtcw_wade_water(world), waders_,
                  static_cast<double>(now_ms) / 1000);
  ripples_.clear();
  gd::wade_quads(rings_, wade_law_, ripples_);
}

void RtcwShadesDrawn::add(g3::MeshList& list) const {
  for (const bool foot : {true, false}) {
    const uint32_t material = materials_[foot ? 0 : 1];
    if (material == g3::kNoMaterial) continue;
    const auto of_it = [&](const gd::Shades::Laid& l) {
      return (l.kind == kRtcwFootShade) == foot;
    };
    uint32_t points = 0;
    for (const gd::Shades::Laid& l : shades_.laid)
      if (of_it(l)) points += l.count;
    if (points == 0) continue;
    ba::PlacedMesh mesh;
    mesh.material = material;
    const g3::MeshList::Open open = list.add(mesh, points, points);
    uint32_t at = 0;
    for (const gd::Shades::Laid& l : shades_.laid) {
      if (!of_it(l)) continue;
      for (const gd::ShadeVertex& v : std::span(shades_.verts).subspan(l.start, l.count)) {
        ba::SceneVertex& to = open.vertices[at];
        to = {};
        std::ranges::copy(rtcw_of_engine(v.pos), std::begin(to.pos));
        to.nrm[2] = 1;
        to.st[0] = static_cast<float>(v.u), to.st[1] = static_cast<float>(v.v);
        // A glass may ask for more than all of it.
        const auto dark = static_cast<uint8_t>(std::min(v.dark, 1.0) * 255);
        std::fill_n(to.rgba, 3, dark);
        to.rgba[3] = 255;
        open.indices[at] = at;
        ++at;
      }
    }
  }
  if (ripple_material_ == g3::kNoMaterial) return;
  for (const gd::WadeQuad& ripple : ripples_) {
    ba::PlacedMesh mesh;
    mesh.material = ripple_material_;
    put_rtcw_flat(list.add(mesh, 4, 6), rtcw_of_engine(ripple.at),
                  static_cast<float>(ripple.half_m));
  }
}

}  // namespace shooters_edge::client
