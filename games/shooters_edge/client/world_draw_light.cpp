// THE LIGHT ON WHAT IS DRAWN BESIDE THE MAP'S FACES (world_draw_internal.hpp): smoke, trails,
// ash and the gas of a blast under water, lit as the walls round them are: by the living light
// where the map is lit by it (r_living), else by the lightmap under them. Smoke asks every frame,
// so the living light is read once for a place half a metre wide and kept a second.
//
// ge:summary The room's light at a point for smoke, trails and gas, living or off the lightmaps
// ge:keywords light_at gas_light_at as_faces_lit lit_living smoke-light living-light black-smoke
// ge:skill render shooter
// ge:test tests/shooters_edge_living_test.cpp
#include <algorithm>
#include <cmath>

#include "brush/light_probe.hpp"
#include "brush/survey.hpp"
#include "shooters_edge/client/figures_living.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace ba = ge::brush::app;
namespace gr = ge::render;

bool lit_living(const WorldDraw& f) { return f.has_map && ba::living_now(f.bsp, f.bsp.options); }

namespace {

constexpr double kLitCellM = 0.5, kLitCellS = 1;  // a place's light is read again this often
constexpr size_t kLitCells = 512;
constexpr float kSkyStepU = 32;
constexpr int kSkySteps = 128;  // 4096 units up

// The living light smoke at `e` hangs in: read once for all that hangs there.
void smoke_light(WorldDraw& f, const double e[3], float lit[3]) {
  const ba::BspLiving& world = *f.bsp.living;
  if (f.lit_cells_of != world.light.get() || f.lit_cells.size() > kLitCells) f.lit_cells.clear();
  f.lit_cells_of = world.light.get();
  uint64_t key = 0;
  for (int k = 0; k < 3; ++k)
    key = key << 21 | (uint64_t(int64_t(std::floor(e[k] / kLitCellM))) & 0x1fffff);
  const auto [it, fresh] = f.lit_cells.try_emplace(key);
  const double since = world.last_s - it->second.at_s;
  if (fresh || since < 0 || since > kLitCellS) {
    living_at(world, e, nullptr, it->second.light);
    it->second.at_s = world.last_s;
  }
  std::copy_n(it->second.light, 3, lit);
}

// THE LIGHT AT A POINT: the open sky's share (1 when a march straight up the map's tree meets a sky
// leaf before a solid one) and the lightmap's light on the floor under it, in whites (a luxel of
// 128 a surface as painted). No map: the open air's.
gr::BlastLight open_light(WorldDraw& f, const double e[3]) {
  gr::BlastLight l;
  if (!f.has_map) return l;
  const ge::brush::Map& m = f.scene.map;
  float p[3] = {static_cast<float>(e[0] / ge::brush::kUnitM),
                static_cast<float>(e[2] / ge::brush::kUnitM),
                static_cast<float>(e[1] / ge::brush::kUnitM)};
  float rgb[3];
  if (lit_living(f) && ge::brush::cell_at(m, p) != ge::brush::Cell::solid)
    smoke_light(f, e, l.lit);
  else if (ge::brush::light_below(f.probe, m, p, rgb))
    for (int k = 0; k < 3; ++k) l.lit[k] = 2 * rgb[k];
  const double from[3] = {p[0], p[1], p[2]}, up[3] = {0, 0, 1};
  l.sky =
      ge::brush::march(m, from, up, kSkyStepU * (kSkySteps - 1), kSkyStepU) == ge::brush::Cell::sky
          ? 1
          : 0;
  return l;
}

}  // namespace

gr::BlastLight light_at(WorldDraw& f, const double e[3]) {
  // A cloud of smoke stands in its own shade: the living light is what a face alone there would
  // catch, and pale smoke at all of it stood out white against the walls it drifts past.
  constexpr float kCloudShare = 0.45f;
  gr::BlastLight l = open_light(f, e);
  if (lit_living(f))
    for (auto& c : l.lit) c *= kCloudShare;
  return l;
}

void as_faces_lit(const WorldDraw& f, const float albedo[3], float light[3]) {
  const float e[3] = {light[0], light[1], light[2]};
  ba::face_light(f.bsp.options, albedo, e, light);
}

void gas_light_at(WorldDraw& f, const double e[3], float light[3]) {
  constexpr float kGasShare = 0.6f;  // lit from one side and seen from any: its mean over a ball
  constexpr float kGrey[3] = {0.5f, 0.5f, 0.5f};
  const gr::BlastLight l = open_light(f, e);
  for (int k = 0; k < 3; ++k) light[k] = l.lit[k];
  if (!lit_living(f)) as_faces_lit(f, kGrey, light);
  for (int k = 0; k < 3; ++k) light[k] = kGasShare * std::max(light[k], f.open_sky * float(l.sky));
}

}  // namespace shooters_edge::client::detail::world_draw
