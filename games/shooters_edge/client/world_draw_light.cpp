// THE LIGHT ON WHAT IS DRAWN BESIDE THE MAP'S FACES (world_draw_internal.hpp): smoke, trails,
// ash and the gas of a blast under water, lit as the walls round them are: by the living light
// where the map is lit by it (r_living), else by the lightmap under them. Smoke asks every frame
// and a shot's pellets, cases, chips and marks ask by the dozen, each a ray into the map for every
// lamp near: so the living light is read once a place and kept.
//
// ge:summary The room's light at a point for smoke and gas; the living sky; the cloud water mirrors
// ge:keywords light_at gas_light_at flashes_in_view as_faces_lit lit_living living_light_at
// ge:keywords smoke-light black-smoke encode_clouds_in_water water-mirror clouds-in-water
// ge:skill render shooter
// ge:test tests/shooters_edge_living_test.cpp
#include <algorithm>
#include <array>
#include <cmath>

#include "brush/light_probe.hpp"
#include "brush/survey.hpp"
#include "render/sky_lamp.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/client/figures_living.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace ba = ge::brush::app;
namespace gr = ge::render;
namespace look = ge::classic::look;

void encode_clouds_in_water(WorldDraw& f, wgpu::CommandEncoder& e, const gr::FrameView& view,
                            bool clouds, bool wanted) {
  if (clouds && wanted) {
    f.clouds_in_water = true;
    gr::encode_clouds_seen(f.clouds, f.pipelines, f.rec, e, f.frame, view, f.skypass.light);
    return;
  }
  // The last cloud stays for the next water while there is one to come: nothing mirrors it now.
  if (f.clouds_in_water && !clouds && view.style.paint.on <= 0) {
    gr::FrameView clear = view;
    clear.clouds.count = 0;
    gr::encode_clouds_seen(f.clouds, f.pipelines, f.rec, e, f.frame, clear, f.skypass.light);
    f.clouds_in_water = false;
    return;
  }
  f.rec.idle(e, "clouds.seen");
}

bool lit_living(const WorldDraw& f) { return f.has_map && ba::living_now(f.bsp, f.bsp.options); }

LivingSky living_sky(const WorldDraw& f, const ba::Options& o, const LivingLook& lit) {
  // A sky kept may be played off the map's materials: `o` says nothing of a picture then.
  const bool own_kept =
      ge::classic::map_look(f.scene.map).sky_in_materials && (!f.sky_rows || !f.picture->ce.skies);
  LivingSky sky;
  sky.ours = !o.pack_sky && !o.fast_sky && !own_kept;
  sky.dome = [&f, strength = lit.sky] {
    gr::FrameView v;
    ba::dress_sky(v, f.own, f.top_y, 0);
    v.toe = look::post_settings(look::Look::modern, *f.picture).toe;
    v.sky_lift = std::max(f.own.sky_light * f.own.sky_seen, 1e-6);
    return ba::sky_on_map(gr::sky_light(v, ba::sky_lamp_spec(strength)), v, f.own.tint);
  };
  return sky;
}

namespace {

constexpr double kLitCellS = 2;                       // a place's light is read again this often
constexpr double kAirCellM = 0.5, kFaceCellM = 0.25;  // a place's side: in the air, on a face
constexpr double kNormalSteps = 2;                    // the ways a face turns told apart, a half
constexpr size_t kLitCells = 1024;
constexpr int kAirReads = 1;  // places in the air read a frame, where a neighbour's will do
constexpr float kSkyStepU = 32;
constexpr int kSkySteps = 128;  // 4096 units up
// A cloud of smoke stands in its own shade: the living light is what a face alone there would
// catch, and pale smoke at all of it stood out white against the walls it drifts past.
constexpr float kCloudShare = 0.45f;
constexpr double kBallShare = 0.5;  // of a face's light, what a ball of smoke takes from one side
constexpr double kGasCoreM = 0.6;   // no nearer: a flash inside a trail lit it to white
constexpr double kCloudM = 2.4, kOwnM = 1;  // a blast's cloud through; its own fire is this near
// So long after a blast a light where it stood is its own, and from then on another shot's: eased,
// or the cloud caught what is left of its own light in one frame.
constexpr double kOwnFireS = 0.25, kOthersS = 0.8;

}  // namespace

void living_light_at(WorldDraw& f, const double e[3], const double* normal, float lit[3]) {
  const ba::BspLiving& world = *f.bsp.living;
  if (f.lit_cells_of != world.light.get() || f.lit_cells.size() > kLitCells) f.lit_cells.clear();
  f.lit_cells_of = world.light.get();
  const double side = normal != nullptr ? kFaceCellM : kAirCellM;
  uint64_t key = 0;  // the way it faces in 7 bits (124: none, the air), then 19 a coordinate
  for (int k = 0; k < 3; ++k)
    key = key * 5 + uint64_t(normal != nullptr
                                 ? std::lround(std::clamp(normal[k], -1.0, 1.0) * kNormalSteps) + 2
                                 : 4);
  for (int k = 0; k < 3; ++k)
    key = key << 19 | (uint64_t(int64_t(std::floor(e[k] / side))) & 0x7ffff);
  if (f.lit_read_s != world.last_s) f.lit_reads = 0;
  f.lit_read_s = world.last_s;
  auto it = f.lit_cells.find(key);
  const double since = it == f.lit_cells.end() ? -1 : world.last_s - it->second.at_s;
  if (since < 0 || since > kLitCellS) {
    // A blast's smoke comes to a dozen new places at once: past the frame's reads the air takes the
    // light it had, or its neighbour's, until its own is read.
    if (normal == nullptr && f.lit_reads >= kAirReads) {
      for (int n = 0; n < 6 && it == f.lit_cells.end(); ++n) {
        const uint64_t step = uint64_t{1} << (19 * (n / 2));
        it = f.lit_cells.find(n % 2 == 0 ? key + step : key - step);
      }
    }
    if (normal != nullptr || f.lit_reads < kAirReads || it == f.lit_cells.end()) {
      it = f.lit_cells.try_emplace(key).first;
      living_at(world, e, normal, it->second.light);
      it->second.at_s = world.last_s;
      f.lit_reads += normal == nullptr;
    }
  }
  std::copy_n(it->second.light, 3, lit);
}

namespace {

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
    living_light_at(f, e, nullptr, l.lit);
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
  gr::BlastLight l = open_light(f, e);
  if (lit_living(f))
    for (auto& c : l.lit) c *= kCloudShare;
  return l;
}

void flashes_on_smoke(const WorldDraw& f, const double e[3], double age_s, gr::BlastLight& light) {
  if (!lit_living(f)) return;
  const double t = std::clamp((age_s - kOwnFireS) / (kOthersS - kOwnFireS), 0.0, 1.0);
  float lit[3] = {0, 0, 0};
  guests_on_smoke(*f.bsp.living, f.models.in_living.guests.lights, e, kCloudM, kOwnM,
                  t * t * (3 - 2 * t), lit);
  for (int k = 0; k < 3; ++k) light.lit[k] += kCloudShare * lit[k];
}

void as_faces_lit(const WorldDraw& f, const float albedo[3], float light[3]) {
  const float e[3] = {light[0], light[1], light[2]};
  ba::face_light(f.bsp.options, albedo, e, light);
}

void ash_light_at(WorldDraw& f, const double e[3], float light[3]) {
  constexpr float kGasShare = 0.6f;  // lit from one side and seen from any: its mean over a ball
  constexpr float kGrey[3] = {0.5f, 0.5f, 0.5f};
  const gr::BlastLight l = open_light(f, e);
  for (int k = 0; k < 3; ++k) light[k] = l.lit[k];
  if (!lit_living(f)) as_faces_lit(f, kGrey, light);
  for (int k = 0; k < 3; ++k) light[k] = kGasShare * std::max(light[k], f.open_sky * float(l.sky));
}

void gas_light_at(WorldDraw& f, const double e[3], float light[3]) {
  ash_light_at(f, e, light);
  if (lit_living(f))
    for (int k = 0; k < 3; ++k) light[k] *= kCloudShare;
}

void flashes_in_view(const WorldDraw& f, gr::FrameView& view) {
  view.gas = {};
  if (!lit_living(f)) return;
  // The strongest at the eye, where a cloud fills most of the picture.
  std::array<std::pair<double, gr::GasLight>, gr::kGasLights> best;
  int count = 0;
  for (const ge::bake::Light& g : f.models.in_living.guests.lights) {
    gr::GasLight l;
    double far = 0;
    for (int k = 0; k < 3; ++k) {
      l.at[k] = g.pos[k];
      l.colour[k] = double{kCloudShare} * kBallShare * g.colour[k];
      far += (g.pos[k] - view.eye[k]) * (g.pos[k] - view.eye[k]);
    }
    l.core_m = std::max(double{g.core}, kGasCoreM);
    l.reach_m = g.reach;
    const double most = gr::gas_light_at(l, std::sqrt(far));
    if (most <= 0 && std::max({l.colour[0], l.colour[1], l.colour[2]}) <= 0) continue;
    int at = count < gr::kGasLights ? count++ : gr::kGasLights;
    for (; at > 0 && best[size_t(at - 1)].first < most; --at)
      if (at < gr::kGasLights) best[size_t(at)] = best[size_t(at - 1)];
    if (at < gr::kGasLights) best[size_t(at)] = {most, l};
  }
  view.gas.count = count;
  for (int i = 0; i < count; ++i) view.gas.light[i] = best[size_t(i)].second;
}

}  // namespace shooters_edge::client::detail::world_draw
