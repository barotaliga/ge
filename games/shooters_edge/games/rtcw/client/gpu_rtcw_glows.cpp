// The game's glows handed to the engine's and drawn as flat pictures (gpu_rtcw_glows.hpp).
//
// ge:summary Lamps, glares and treasures as the engine's glows, and each as a quad before the eye
// ge:keywords rtcw corona lamp glow glare treasure quad glow_law glow_sight cg_coronafardist client
// ge:skill render
// ge:test tests/rtcw_glows_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_glows.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "bsp/map.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_air.hpp"

namespace shooters_edge::client {

namespace {

namespace br = ge::bsp;
namespace g3 = ge::gen3;
namespace gr = ge::render;

constexpr double kDegree = 0.017453292519943295;
// The most quads a frame holds.
constexpr uint32_t kDrawn = 128;

// A place of the engine's world on the map.
void on_map(const double (&at)[3], float (&out)[3]) {
  constexpr size_t kFrom[3] = {0, 2, 1};
  for (size_t i = 0; i < 3; ++i) out[i] = static_cast<float>(at[kFrom[i]] / br::kUnitM);
}

// The eye as the engine's glows ask for it; they read no roll and no field of view under a law that
// names its cone.
gr::FrameView view_of(const RtcwGlowEye& eye) {
  gr::FrameView view;
  br::to_engine(eye.at, view.eye);
  const auto x = static_cast<double>(eye.axes[0][0]), y = static_cast<double>(eye.axes[0][1]);
  view.heading = ge::core::libm::atan2(x, y);
  view.pitch = ge::core::libm::asin(std::clamp(static_cast<double>(eye.axes[0][2]), -1.0, 1.0));
  return view;
}

bool sight_clear(const void* ctx, const double from[3], const double to[3]) {
  const auto& sight = *static_cast<const RtcwSight*>(ctx);
  const double ends[2][3] = {{from[0], from[1], from[2]}, {to[0], to[1], to[2]}};
  float a[3], b[3];
  on_map(ends[0], a), on_map(ends[1], b);
  return sight.clear(sight.ctx, a, b);
}

gr::GlowSight sight_of(const RtcwSight& sight, std::span<const gr::GlowBody> bodies) {
  return {.ctx = &sight, .clear = sight.clear != nullptr ? sight_clear : nullptr, .bodies = bodies};
}

void step(gr::Glows& set, std::span<const gr::Glow> told, const RtcwGlowEye& eye, int32_t now_ms,
          float reach, const gr::GlowSight& sight) {
  const gr::FrameView view = view_of(eye);
  gr::update_glows(set, {.view = view, .time_s = now_ms * 0.001}, rtcw_glow_law(reach), sight,
                   told);
}

}  // namespace

gr::GlowLaw rtcw_glow_law(float reach) {
  gr::GlowLaw law;
  law.steady = 0.125f;
  law.shrink_m = static_cast<float>(16 * br::kUnitM);
  law.reach_m = static_cast<float>(reach * br::kUnitM);
  law.cone_rad = 0.9273f;  // a cosine of 0.6
  law.up_s = law.down_s = 0.2f;
  law.lines = 32;
  law.sudden = true;  // a lamp is switched with no fade
  return law;
}

gr::Glow rtcw_lamp_glow(const RtcwSceneGlow& lamp) {
  gr::Glow g;
  g.key = static_cast<uint64_t>(lamp.entity);
  br::to_engine(lamp.origin, g.position);
  // As the picture's vertices take it: only `add` reads it.
  for (size_t i = 0; i < 3; ++i) g.colour[i] = static_cast<float>(lamp.colour[i]) / 255;
  g.size = lamp.size;
  return g;
}

gr::Glow rtcw_glare_glow(int32_t entity, const RtcwBeam& beam, const RtcwGlowEye& eye) {
  RtcwSceneGlow glass{
      .entity = entity, .colour = {255, 255, 255}, .size = rtcw_beam_glare(beam, eye)};
  std::ranges::copy(beam.from, glass.origin);
  gr::Glow g = rtcw_lamp_glow(glass);
  const float way[3] = {beam.way[0], beam.way[1], beam.way[2]};
  double along[3];
  br::to_engine(way, along);
  for (size_t i = 0; i < 3; ++i) g.beam[i] = static_cast<float>(along[i] / br::kUnitM);
  g.beam_rad = static_cast<float>(35 * kDegree);
  g.past_bodies = true;
  return g;
}

ge::bsp::app::MeshRoom RtcwGlowsDrawn::room() { return {kDrawn, kDrawn * 4, kDrawn * 6, 0}; }

void RtcwGlowsDrawn::reset() {
  for (gr::Glows* set : {&lamps_, &beams_, &finds_}) gr::reset_glows(*set);
}

void RtcwGlowsDrawn::lamps(const RtcwScene& scene, const RtcwGlowEye& eye,
                           const RtcwEffects& effects, bool classic, const RtcwSight& sight) {
  constexpr float kAnywhere = 1e6f;  // further than any map is wide
  const float reach = effects.glows == 2 ? kAnywhere : effects.glows_reach;
  told_.clear(), bodies_.clear();
  uint32_t towards = 0;
  for (const RtcwSceneGlow& lamp : scene.glows) {
    if (effects.glows == 0 || (classic && towards == kRtcwGlowsTold)) break;
    if (classic && rtcw_glow_in_view(lamp, eye, reach)) ++towards;
    told_.push_back(rtcw_lamp_glow(lamp));
  }
  for (const RtcwSceneBox& box : scene.bodies) {
    double least[3], most[3];
    br::to_engine(box.least, least), br::to_engine(box.most, most);
    gr::GlowBody& body = bodies_.emplace_back();
    for (size_t i = 0; i < 3; ++i) {
      body.middle[i] = (least[i] + most[i]) / 2;
      body.half[i] = (most[i] - least[i]) / 2;
    }
  }
  step(lamps_, told_, eye, scene.time_ms, reach, sight_of(sight, bodies_));
}

void RtcwGlowsDrawn::beams(std::span<const gr::Glow> glares, int32_t now_ms, const RtcwGlowEye& eye,
                           const RtcwSight& sight) {
  step(beams_, glares, eye, now_ms, kRtcwGlowReach, sight_of(sight, {}));
}

void RtcwGlowsDrawn::finds(std::span<const gr::Glow> treasures, int32_t now_ms,
                           const RtcwGlowEye& eye) {
  step(finds_, treasures, eye, now_ms, kRtcwGlowReach, {});
}

void RtcwGlowsDrawn::add(g3::MeshList& list, const RtcwGlowEye& eye, uint32_t glow_material,
                         uint32_t glare_material) const {
  uint32_t drawn = 0;
  const auto put = [&](const gr::Glows& set, uint32_t material) {
    if (material == g3::kNoMaterial) return;
    for (const gr::KnownGlow& k : set.known) {
      if (k.strength <= 0 || k.share <= 0 || drawn == kDrawn) continue;
      ++drawn;
      float at[3], corners[4][3];
      on_map(k.lamp.position, at);
      rtcw_glow_corners(at, k.share, eye, corners);
      ge::bsp::app::PlacedMesh mesh;
      mesh.material = material;
      mesh.shown = 1;
      const g3::MeshList::Open open = list.add(mesh, 4, 6);
      put_rtcw_flat(open, 0, corners, eye);
      for (ge::bsp::app::SceneVertex& to : open.vertices) {
        for (size_t i = 0; i < 3; ++i)
          to.rgba[i] = static_cast<uint8_t>(std::lround(k.lamp.colour[i] * 255));
        to.rgba[3] = static_cast<uint8_t>(k.strength * 255);
      }
    }
  };
  put(lamps_, glow_material);
  put(beams_, glare_material);
  put(finds_, glow_material);
}

RtcwGlowEye rtcw_glow_eye(const ge::bsp::app::MaterialView& view) {
  RtcwGlowEye eye;
  std::copy_n(view.eye, 3, eye.at);
  const float angles[3] = {view.pitch, view.yaw, view.roll};
  eye.axes = ge::gen3::figure_axes(angles);
  const double half = static_cast<double>(view.fov_x) * (3.14159265358979323846 / 360.0);
  eye.across = static_cast<float>(ge::core::libm::sin(half) / ge::core::libm::cos(half));
  eye.seconds = view.seconds;
  return eye;
}

}  // namespace shooters_edge::client
