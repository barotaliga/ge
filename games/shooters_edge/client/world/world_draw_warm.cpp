// A WORLD WARMED UP BEFORE IT IS SHOWN (client/world/world_draw.hpp's warm_world): its shadow cubes
// a few a frame, then one whole frame into a picture nobody sees, with a shot going off in it.
//
// The whole frame is for the GPU's driver: it readies a pipeline (compiles it for the GPU, lays out
// its memory) when a draw first uses it, not when it is made, and the picture stands still until it
// has. A world shown without it stopped at the player's first shot, for up to a second, the first
// time anything was thrown, burned or struck. So everything a shot draws is drawn once here, and
// forgotten: nothing of it is in the world shown.
//
// ge:summary A map's shadows and a shot's effects drawn unseen before its first frame is shown
// ge:keywords warm_world warm-up warm_effects first-shot stall hitch freeze pipeline first-use
// ge:keywords driver-compile shadow-cubes offscreen frame-acquire
// ge:skill render perf
// ge:test tests/shooters_edge_warm_test.cpp
#include <algorithm>
#include <cmath>
#include <utility>

#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/casings.hpp"
#include "render/explosions.hpp"
#include "render/haze.hpp"
#include "render/particles.hpp"
#include "render/strands.hpp"
#include "render/strikes.hpp"
#include "render/taa.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_draw;
namespace gr = ge::render;

namespace {

constexpr double kAheadM = 1;            // where the shot goes off, in front of the eye
constexpr double kWarmDtS = 1.0 / 60;    // the specks are stepped only while time runs
constexpr int kWarmEntity = -1'000'000;  // no entity's or static's number

// A shot at its moment in front of `view`: a speck, a gun's flame and its puff, hot air, a round
// into a wall and its line, a spent case, the shot's light, and a model seen through. What a world
// made in the classic look leaves unmade until it is drawn (`*_later`) stays so: its frames draw
// none of it.
FxFrame shot_ahead(const WorldDraw& f, const gr::FrameView& view) {
  FxFrame fx;
  const double way[3] = {std::sin(view.heading) * std::cos(view.pitch), std::sin(view.pitch),
                         std::cos(view.heading) * std::cos(view.pitch)};
  double at[3];
  for (int k = 0; k < 3; ++k) at[k] = view.eye[k] + kAheadM * way[k];

  gr::Particle speck{};
  for (int k = 0; k < 3; ++k) speck.p[k] = static_cast<float>(at[k]);
  speck.life = 1;
  speck.size = 0.02f;
  speck.opacity = 1;
  speck.kelvin = -1;
  fx.births.push_back(speck);

  if (!f.explosions_later) {
    gr::MuzzleFire flame;
    flame.shot.born_s = view.time_s;
    std::copy_n(at, 3, flame.pose.at);
    fx.flames.push_back(flame);
    fx.puffs.push_back(gr::smoke_of(flame.shot, flame.pose));
  }
  if (!f.modern_later && !gr::haze_looks().empty()) {
    gr::HazeTrail hot;
    std::copy_n(at, 3, hot.a);
    for (int k = 0; k < 3; ++k) hot.b[k] = at[k] + way[k];
    hot.born_s = view.time_s - 0.01;  // up to its heat
    hot.look = &gr::haze_looks().front();
    fx.haze.push_back(hot);
  }
  if (!f.strikes_later) {
    RoundHit hit;
    std::copy_n(at, 3, hit.strike.at);
    hit.strike.born_s = view.time_s;
    fx.strikes.push_back(hit);
  }
  if (!f.strands_later) {
    TrailLine line;
    line.look = &gr::strand_looks().front();
    std::copy_n(at, 3, line.from);
    for (int k = 0; k < 3; ++k) line.to[k] = at[k] + way[k];
    fx.trail_lines.push_back(line);
  }
  if (!f.cases_later) {
    FlownCase brass;
    brass.born_s = view.time_s;
    brass.flight.still_s = view.time_s + 1;
    gr::GpuCasing& c = brass.flight.record;
    c.arc_count = 1;
    for (int k = 0; k < 3; ++k) c.arcs[0].p[k] = static_cast<float>(at[k]);
    c.length_m = 0.02f, c.radius_m = 0.005f;
    fx.cases.push_back(brass);
  }
  // Its light, on the walls and every figure's shadow of it.
  effects::Light flash;
  std::copy_n(at, 3, flash.pos);
  flash.casts = true;
  fx.lights.push_back(flash);
  for (size_t i = 0; i < f.models.kinds.size(); ++i) {
    if (f.models.kinds[i].is != ModelKind::Is::alias) continue;
    Placed ghost;
    ghost.entity = kWarmEntity;
    ghost.modelindex = static_cast<int>(i);
    ghost.alpha = 0.5f;
    ghost.origin = {static_cast<float>(at[0] / ge::bsp::kUnitM),
                    static_cast<float>(at[2] / ge::bsp::kUnitM),
                    static_cast<float>(at[1] / ge::bsp::kUnitM)};
    fx.models.push_back(ghost);
    break;
  }
  return fx;
}

// One whole frame with `shot_ahead` in it, into a picture of the window's size let go at once.
void warm_effects(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view) {
  GE_ZONE("load.warm_effects");
  wgpu::TextureDescriptor t;
  t.label = "warm_effects";
  t.size = {f.out_w, f.out_h, 1};
  t.format = f.format;
  t.usage = wgpu::TextureUsage::RenderAttachment;
  const wgpu::Texture unseen = d.device.CreateTexture(&t);
  draw_world(d, f, view, shot_ahead(f, view), nullptr, kWarmDtS, ge::ui::DrawList{},
             unseen.CreateView());
  if (f.pictured) return;
  gr::clear_particles(d, f.particles);
  if (!f.strikes_later) gr::clear_strikes(f.strikes);
  if (!f.strands_later) gr::clear_strands(f.strands);
  if (!f.cases_later) gr::clear_casings(f.casings);
  f.classic_specks.live.clear();
  f.models.lit.erase(kWarmEntity);
  f.models.last_pose.erase(kWarmEntity);
  gr::reset_taa(f.taa);  // no trace of it in the frames blended over it
}

}  // namespace

void let_go_of_specks(ge::gpu::Device& d, WorldDraw& f, uint32_t jumps) {
  if (std::exchange(f.fx_jumps, jumps) == jumps) return;
  gr::clear_particles(d, f.particles);
  f.classic_specks.live.clear();
}

bool warm_world(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view, int cubes, bool last) {
  f.warm_cubes = std::max(cubes, 0);
  draw_world(d, f, view, FxFrame{}, nullptr, 0, ge::ui::DrawList{}, {});
  f.warm_cubes = -1;
  const bool shaded = !f.has_map || f.bsp.shadows_waiting == 0;
  if (!shaded && !last) return false;
  warm_effects(d, f, view);
  return true;
}

}  // namespace shooters_edge::client
