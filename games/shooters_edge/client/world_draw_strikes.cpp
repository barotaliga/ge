// THE ROUNDS' STRIKES IN THE WORLD'S FRAME (world_draw_internal.hpp): the frame's hits
// (FxFrame::strikes, world_fx_strikes.cpp) given what only the drawer knows and handed to the
// engine's strikes (render/strikes.hpp), which keep and draw them from then on: the colour of the
// face they broke where the effects had none (a map whose textures are pictures: the mean of the
// texture's own), the light on a hit no lightmap says, and the way the light on it comes from, off
// the map's own lamps, so a crater's rim is lit on the side the lamp is.
//
// ge:summary The frame's round hits handed to the engine's strikes: wall colour, light, its way
// ge:keywords strikes prepare_world_strikes texture-colour crater light-direction lamps
// ge:skill render shooter
// ge:test labs/gpu_se_weapon_fx_lab.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "brush/light_probe.hpp"
#include "brush/srgb.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/strikes.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace ba = ge::brush::app;
namespace gr = ge::render;

namespace {

constexpr double kRewindS = 1;  // a clock run back this far is another moment: no hit stands
constexpr float kUnknownWall[3] = {0.4f, 0.38f, 0.35f};
constexpr uint32_t kTexelsEach = 24;  // a texture's colour is the mean of this many a side

// The mean colour (linear) of `texture` as the world draws it: its rectangle of the atlas, a grid
// of its texels; worked out on its first hit and kept.
const std::array<float, 3>& texture_colour(WorldDraw& f, uint32_t texture) {
  const auto [it, fresh] = f.strike_walls.try_emplace(
      texture, std::array<float, 3>{kUnknownWall[0], kUnknownWall[1], kUnknownWall[2]});
  if (!fresh) return it->second;
  const ba::Scene& scene = f.scene;
  const ba::Atlas& a = scene.textures;
  if (a.levels.empty() || a.levels[0].size() < size_t(a.width) * a.height * 4) return it->second;
  // Any vertex drawn with it says where it lies: found by the map's vertex it was made from.
  const float* rect = nullptr;
  for (const ge::brush::Surface& sf : scene.map.surfaces) {
    if (sf.count == 0 || sf.texture != texture) continue;
    const uint32_t source = scene.map.indices[sf.first];
    for (const auto& v : scene.vertices)
      if (v.source == source) {
        rect = v.rect;
        break;
      }
    if (rect != nullptr) break;
  }
  if (rect == nullptr || rect[2] < 1 || rect[3] < 1) return it->second;
  double sum[3] = {0, 0, 0}, n = 0;
  for (uint32_t j = 0; j < kTexelsEach; ++j)
    for (uint32_t i = 0; i < kTexelsEach; ++i) {
      const auto x = uint32_t(rect[0] + rect[2] * (float(i) + 0.5f) / kTexelsEach);
      const auto y = uint32_t(rect[1] + rect[3] * (float(j) + 0.5f) / kTexelsEach);
      if (x >= a.width || y >= a.height) continue;
      const uint8_t* t = &a.levels[0][(size_t(y) * a.width + x) * 4];
      for (int k = 0; k < 3; ++k) sum[k] += ge::brush::srgb_decode(t[k]);
      n += 1;
    }
  if (n > 0)
    for (size_t k = 0; k < 3; ++k) it->second[k] = float(sum[k] / n);
  return it->second;
}

// The strikes' pass, made with the modern look's or by the first hit after a classic load.
void make_strikes(ge::gpu::Device& d, WorldDraw& f) {
  GE_ZONE("load.strikes");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  gr::create_strikes(d, f.pipelines, f.strikes, f.layout);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  f.strikes_later = false;
  gr::bind_strike_targets(d, f.strikes, f.targets);
}

}  // namespace

void lamps_from(const WorldDraw& f, const double at[3], const double normal[3], float toward[3]) {
  constexpr float kLampShare = 0.8f;  // the most of a place's light its lamps are taken to be
  double way[3] = {0, 0, 0}, all = 0;
  for (const ba::PointLight& l : f.scene.lights) {
    double to[3], d2 = 0;
    for (int k = 0; k < 3; ++k) to[k] = l.pos[k] - at[k], d2 += to[k] * to[k];
    if (d2 >= l.reach * l.reach || d2 < 1e-6) continue;
    const double d = std::sqrt(d2);
    double face = 0;
    for (int k = 0; k < 3; ++k) face += to[k] / d * normal[k];
    if (face <= 0) continue;
    const double w = l.value * (1 - d / l.reach) * face;
    for (int k = 0; k < 3; ++k) way[k] += w * to[k] / d;
    all += w;
  }
  if (all <= 0) return;
  for (int k = 0; k < 3; ++k) toward[k] = float(way[k] / all) * kLampShare;
}

void prepare_world_strikes(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const gr::FrameView& view) {
  if (f.strikes_later) {
    if (fx.strikes.empty()) return;
    make_strikes(d, f);
  }
  if (view.time_s < f.strikes.now_s - kRewindS) gr::clear_strikes(f.strikes);
  for (const RoundHit& hit : fx.strikes) {
    gr::Strike s = hit.strike;
    s.round = &hit.round;
    if (s.wall[0] < 0) {
      const std::array<float, 3>& c = texture_colour(f, hit.texture);
      for (size_t k = 0; k < 3; ++k) s.wall[k] = c[k];
    }
    if (s.light[0] < 0) {
      const float p[3] = {float(s.at[0] / ge::brush::kUnitM), float(s.at[2] / ge::brush::kUnitM),
                          float(s.at[1] / ge::brush::kUnitM)};
      float rgb[3] = {0.5f, 0.5f, 0.5f};
      if (f.has_map) ge::brush::light_below(f.probe, f.scene.map, p, rgb);
      for (int k = 0; k < 3; ++k) s.light[k] = 2 * rgb[k];
    }
    const float e0[3] = {s.light[0], s.light[1], s.light[2]};
    as_faces_lit(f, s.wall, s.light);
    if (std::getenv("GE_TEMP_HIT") != nullptr)
      std::fprintf(stderr, "TEMP hit tex=%s wall=%.4f,%.4f,%.4f luxel/128=%.3f,%.3f,%.3f light=%.3f,%.3f,%.3f gain=%.3f bright=%.3f\n",
                   hit.texture < f.scene.map.textures.size() ? std::string(f.scene.map.textures[hit.texture].name).c_str() : "?",
                   s.wall[0], s.wall[1], s.wall[2], e0[0], e0[1], e0[2], s.light[0], s.light[1], s.light[2],
                   f.bsp.options.painted_gain, f.bsp.options.brightness);
    lamps_from(f, s.at, s.normal, s.toward);
    gr::add_strike(f.strikes, s);
  }
  gr::prepare_strikes(d, f.strikes, view);
}

}  // namespace shooters_edge::client::detail::world_draw
