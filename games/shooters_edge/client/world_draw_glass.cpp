// THE WINDOWS IN THE WORLD'S FRAME (world_draw_internal.hpp, r_glass): the panes brush/windows.hpp
// planned, made at the level the player asks for, handed the moment's lights and told who stands
// before them, and the figures drawn once more as a pane mirrors them.
//
// ge:summary The map's windows in the frame: r_glass's levels, the lights and figures they mirror
// ge:keywords r_glass window glass pane mirror own-reflection take_world_glass prepare_world_glass
// ge:keywords encode_world_glass glass_settings
// ge:skill render brush shooter
// ge:test tests/brush_windows_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "brush/app/bsp_glass.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/glass.hpp"
#include "shooters_edge/client/figures_living.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace {

// Of a burst's light, what its mirror image shines with: the picture of the burst itself is no
// brighter than the screen's white, where a lamp that small lighting a room so would blind.
constexpr float kGlint = 0.03f;

// What a level of r_glass keeps (render/glass.hpp's GlassSettings).
gr::GlassSettings glass_settings(int level, const ge::brush::WindowPlan& windows) {
  gr::GlassSettings s;
  s.sky = 3;     // drawn no brighter than the screen's white, a sky outshines a room far more
  s.behind = 2;  // a stained window stands out against its own lit wall, as day does through one
  // Stained windows alone: their own light hides what a pane as clear as a room's mirrors.
  if (std::ranges::all_of(windows.plan.sheets, [](const ge::glass::Sheet& w) {
        return w.kind == ge::glass::Kind::painted;
      }))
    s.reflect = 4;
  if (level <= 1) {
    s.size = 192;
    s.rooms = 3;
    s.refresh_frames = 0;
    s.figures = false;
  } else if (level >= 3) {
    s.size = 512;
    s.rooms = 8;
    s.refresh_frames = 6;
  }
  return s;
}

int level_of(const WorldDraw& f) {
  return f.picture != nullptr ? int(std::lround(std::clamp(f.picture->glass, 0.0, 3.0))) : 0;
}

}  // namespace

void make_world_glass(ge::gpu::Device& d, WorldDraw& f) {
  const int level = level_of(f);
  ge::brush::WindowPlan& windows = f.glass ? f.glass->windows : f.windows;
  if (level == 0 || windows.empty()) return;
  GE_ZONE("load.glass");
  auto made = std::make_unique<ba::BspGlass>();
  ba::create_bsp_glass(d, f.pipelines, *made, f.layout, f.skypass, glass_settings(level, windows));
  ba::set_bsp_glass(d, *made, std::move(windows));
  f.glass = std::move(made);
  f.glass_level = level;
  f.glass_figures_frame = gr::frame_group(d, f.layout, f.glass->glass.mirror.uniforms, f.skypass);
}

void bind_world_glass(ge::gpu::Device& d, WorldDraw& f) {
  if (f.glass) gr::bind_glass_targets(d, f.glass->glass, f.w, f.h);
}

void take_world_glass(ge::gpu::Device& d, WorldDraw& f, const ba::Options& o) {
  const int level = level_of(f);
  const bool on = level > 0 && o.mode == ba::Mode::v2 && !o.no_world && o.unlit <= 0;
  if (on && !f.modern_later && level != f.glass_level &&
      !(f.glass ? f.glass->windows : f.windows).empty()) {
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    make_world_glass(d, f);
    f.pipelines.finish(d);  // a pipeline that fails is said by the set
    if (!in_load) ge::gpu::end_load(d);
    bind_world_glass(d, f);
  }
  if (f.glass) ba::take_panes(f.bsp, *f.glass, on);
}

bool prepare_world_glass(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                         const gr::FrameView& view, const ba::Options& o,
                         std::span<const Placed> drawn, std::span<const effects::Light> lights) {
  if (!f.glass || !f.glass->on) return false;
  GE_ZONE("world.glass");
  // The strongest of the moment's lights at the eye's distance: their glints in the panes.
  struct Seen {
    gr::GlassLamp lamp;
    double worth;
  };
  std::vector<Seen> seen;
  for (const effects::Light& l : lights) {
    if (l.accent) continue;  // a wall's own glow, which the kept rooms hold
    const ge::bake::Light g = guest_of(l, o.dynamic_strength, o.software_brightest);
    Seen s{};
    double far2 = 1;
    for (int k = 0; k < 3; ++k) {
      s.lamp.at[k] = g.pos[k];
      s.lamp.light[k] = float(g.colour[k]);
      far2 += (g.pos[k] - view.eye[k]) * (g.pos[k] - view.eye[k]);
    }
    s.lamp.size = 0.4 * g.core;  // a burst's bright middle, not a point
    s.lamp.in_white = true;
    s.lamp.image = kGlint;
    s.worth = std::max({g.colour[0], g.colour[1], g.colour[2]}) / far2;
    if (s.worth > 0) seen.push_back(s);
  }
  std::ranges::stable_sort(seen, [](const Seen& a, const Seen& b) { return a.worth > b.worth; });
  std::array<gr::GlassLamp, gr::kMaxGlassLamps> lamps;
  const size_t lit = std::min(seen.size(), lamps.size());
  for (size_t i = 0; i < lit; ++i) lamps[i] = seen[i].lamp;

  std::vector<std::array<double, 3>> bodies;
  bodies.reserve(drawn.size() + fx.game_bodies.size());
  for (const std::span<const Placed> some : {drawn, std::span<const Placed>(fx.game_bodies)})
    for (const Placed& p : some) {
      const ge::camera::Vec3 at = engine_point(p.origin);
      bodies.push_back({at.x, at.y, at.z});
    }
  const bool own = fx.has_self && f.picture->draw_entities && !f.from_above;
  ba::prepare_bsp_glass(d, f.bsp, *f.glass, view, f.staged,
                        std::span<const gr::GlassLamp>(lamps.data(), lit), bodies, own);
  return f.glass->glass.mirror.on;
}

void encode_world_glass(ge::gpu::Device& d, WorldDraw& f, wgpu::CommandEncoder& e) {
  if (!f.glass || !f.glass->on) return;
  const bool engine_sky = !f.bsp.options.pack_sky && !f.bsp.options.sky_played;
  ba::encode_bsp_glass(f.bsp, *f.glass, f.pipelines, f.rec, e, engine_sky ? &f.skypass : nullptr);
  const gr::GlassMirror& mirror = f.glass->glass.mirror;
  if (!mirror.on) return;
  gr::FrameTargets into;
  into.width = mirror.width;
  into.height = mirror.height;
  into.hdr_view = mirror.colour_view;
  into.depth_view = mirror.depth_view;
  into.motion_view = mirror.motion_view;
  draw_mirrored_models(f.models, f.pipelines, f.rec, e, into, f.glass_figures_frame);
  if (f.materials)  // a 46 map's game draws its own figures (world_things.hpp)
    encode_materials_mirror(d, *f.materials, f.pipelines, f.rec, e, mirror, f.frame);
}

}  // namespace shooters_edge::client::detail::world_draw
