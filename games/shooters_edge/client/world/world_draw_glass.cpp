// THE WINDOWS IN THE WORLD'S FRAME (world_draw_internal.hpp, r_glass): the panes bsp/windows.hpp
// planned, made at the level the player asks for, handed the moment's lights and told who stands
// before them, and the figures drawn once more as a pane mirrors them.
//
// THE TELEPORTERS stand among them as water (render/portal_water.hpp, r_teleports): stirred by what
// the effects say went through or off beside it (FxFrame::portals) and by whoever stands near.
//
// ge:summary The map's windows and teleporters' water in the frame: what they mirror and meet
// ge:keywords r_glass window glass pane mirror own-reflection take_world_glass prepare_world_glass
// ge:keywords encode_world_glass glass_settings portal teleporter water prepare_world_portals
// ge:skill render bsp shooter
// ge:test tests/bsp_windows_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "bsp/app/bsp_glass.hpp"
#include "bsp/windows.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/glass.hpp"
#include "render/portal_water.hpp"
#include "shooters_edge/classic/teleporters.hpp"
#include "shooters_edge/client/figures/figure_box.hpp"
#include "shooters_edge/client/figures/figures_living.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace {

// Of a burst's light, what its mirror image shines with: the picture of the burst itself is no
// brighter than the screen's white, where a lamp that small lighting a room so would blind.
constexpr float kGlint = 0.012f;
constexpr double kLensM = 0.06;  // m: a flashlight seen in a pane

// Added to a level of r_glass whose panes mirror the level alone (r_mirrors 2): no figure, and the
// rooms as kept, which hold none of the moment's lights.
constexpr int kLevelAlone = 16;

// What a level of r_glass keeps (render/glass.hpp's GlassSettings).
gr::GlassSettings glass_settings(int level) {
  if (level >= kLevelAlone) {
    gr::GlassSettings s = glass_settings(level - kLevelAlone);
    s.figures = false;
    return s;
  }
  gr::GlassSettings s;
  // Three times what bare glass throws back: a game's rooms are lit far more evenly than a real
  // one by day, and a true 4 % of one shows nowhere.
  s.reflect = 4;
  s.sky = 2;     // drawn no brighter than the screen's white, a sky outshines a room far more
  s.behind = 2;  // a stained window stands out against its own lit wall, as day does through one
  if (level <= 1) {
    s.size = 192;
    s.rooms = 3;
    s.refresh_frames = 0;
    s.figures = false;
  } else if (level >= 3) {
    s.size = 1024;  // kept at 512 (`fine`): drawn twice as fine and averaged, so no edge steps
    s.fine = 2;
    s.rooms = 8;
    s.refresh_frames = 6;
  }
  return s;
}

int level_of(const WorldDraw& f) {
  if (f.picture == nullptr || f.picture->mirrors == 0) return 0;
  return int(std::lround(std::clamp(f.picture->glass, 1.0, 3.0))) +
         (look::mirrors_level(*f.picture) ? kLevelAlone : 0);
}

// warm_portals: how far off a teleporter its eye stands, the time between its frames, and the
// frames a face takes past its stands' own: the first splash, and the water once more with it in
// the air.
constexpr double kWarmEyeM = 1.5, kWarmStepS = 0.03;
constexpr uint32_t kWarmFrames = 2;

// A blast beside a teleporter's water pushes the whole of it in.
constexpr double kBlastM = 2.5, kBlastPush = 3.2, kBlastWide = 0.4;
void blow_portals(gr::PortalWater& water, const double at[3]) {
  for (gr::PortalWater::Pool& p : water.pools) {
    const ge::glass::Sheet& s = water.plan.sheets[p.front];
    const double d[3] = {at[0] - s.middle.x, at[1] - s.middle.y, at[2] - s.middle.z};
    const auto along = [&](const ge::core::Vec3& a) {
      return d[0] * a.x + d[1] * a.y + d[2] * a.z;
    };
    const double x = along(s.across), y = along(s.up), z = along(s.normal);
    const double in[2] = {std::clamp(x, -s.half[0], s.half[0]),
                          std::clamp(y, -s.half[1], s.half[1])};
    const double off = ge::core::hypot3(x - in[0], y - in[1], z);
    if (off >= kBlastM) continue;
    ge::water::stir_standing(p.water, in[0], in[1],
                             (z > 0 ? -1 : 1) * kBlastPush * (1 - off / kBlastM), kBlastWide);
  }
}

}  // namespace

void make_world_glass(ge::gpu::Device& d, WorldDraw& f) {
  const int level = level_of(f);
  ge::bsp::WindowPlan& windows = f.glass ? f.glass->windows : f.windows;
  if (level == 0 || windows.empty()) return;
  GE_ZONE("load.glass");
  auto made = std::make_unique<ba::BspGlass>();
  ba::create_bsp_glass(d, f.pipelines, *made, f.layout, f.skypass, glass_settings(level));
  ba::set_bsp_glass(d, *made, std::move(windows));
  f.portals.reset();  // it binds the glass's kept rooms
  if (made->windows.portals > 0) {
    f.portals = std::make_unique<gr::PortalWater>();
    gr::create_portal_water(d, f.pipelines, *f.portals, made->glass);
    gr::set_portals(*f.portals, made->windows.plan);
  }
  f.glass = std::move(made);
  f.glass_level = level;
  f.glass_figures_frame = gr::frame_group(d, f.layout, f.glass->glass.mirror.uniforms, f.skypass);
}

void bind_world_glass(ge::gpu::Device& d, WorldDraw& f) {
  if (f.glass) gr::bind_glass_targets(d, f.glass->glass, f.w, f.h);
  if (f.portals) gr::bind_portal_targets(d, *f.portals, f.targets);
}

void take_world_glass(ge::gpu::Device& d, WorldDraw& f, ba::Options& o) {
  if (!f.exits_read) f.exits = ge::classic::teleport_exits(f.scene.map);
  f.exits_read = true;
  f.models.exits = f.exits;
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
  // The teleporters as water where their light field would be (r_teleports), unless the player
  // looks through them at the far end (r_teleports_view), the map has one no sheet can stand for,
  // or nothing may mirror the room or be seen through (r_mirrors, r_water_clear).
  const bool still =
      f.picture != nullptr && (f.picture->mirrors != 1 || f.picture->water_clear != 1);
  const bool water = !still && f.portals && o.teleport_field && !o.teleport_view && !f.from_above &&
                     f.glass->windows.portals_left == 0;
  if (f.glass) ba::take_panes(f.bsp, *f.glass, on, water);
  o.teleport_water = f.glass && f.glass->portals;
  f.models.portals = o.teleport_water ? &f.glass->windows.plan : nullptr;
}

bool near_world_portal(const WorldDraw& f, const double at[3], double within) {
  return f.models.portals != nullptr &&
         ge::bsp::near_portal(*f.models.portals, at, within).sheet >= 0;
}

void prepare_world_portals(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const gr::FrameView& view) {
  if (!f.portals || f.models.portals == nullptr) return;
  GE_ZONE("world.portals");
  gr::PortalWater& water = *f.portals;
  for (const PortalShot& s : fx.portals.shots) gr::shoot_portals(water, s.from, s.to, s.weight);
  for (const PortalCrossing& c : fx.portals.crossings)
    gr::cross_portal(water, c.at, c.way, c.leaving);
  for (const std::array<double, 3>& at : fx.portals.blasts) blow_portals(water, at.data());
  std::vector<gr::PortalBody> bodies;
  for (const FigureBox& b : f.figures) {
    if (b.crate || b.matter != ge::water::Matter::flesh) continue;
    gr::PortalBody p;
    p.id = uint32_t(b.entity);
    for (int k = 0; k < 3; ++k) p.at[k] = 0.5 * (double(b.lo[k]) + double(b.hi[k]));
    if (!near_world_portal(f, p.at, kPortalBodyM)) continue;
    // Half its mean width: arms and a gun held out are no part of what the water closes round.
    p.half_wide = std::clamp(0.25 * double(b.hi[0] - b.lo[0] + b.hi[2] - b.lo[2]), 0.25, 0.9);
    p.half_high = std::clamp(0.5 * double(b.hi[1] - b.lo[1]), 0.15, 1.6);
    bodies.push_back(p);
  }
  gr::prepare_portal_water(d, water, f.glass->glass, view, f.staged, bodies, f.glass->hidden);
}

void encode_world_portals(WorldDraw& f, wgpu::CommandEncoder& e) {
  if (!f.portals || f.models.portals == nullptr) return;
  gr::encode_portal_water(*f.portals, f.glass->glass, f.pipelines, f.rec, e, f.targets, f.frame);
}

void warm_portals(ge::gpu::Device& d, WorldDraw& f, gr::FrameView view) {
  if (!f.portals || f.portals->pools.empty()) return;
  GE_ZONE("load.portals");
  const ba::BspGlass* const made = f.glass.get();
  gr::Glass& glass = f.glass->glass;
  // Every teleporter's faces, as far as there are rooms to keep what they mirror.
  std::vector<uint32_t> faces;
  uint32_t stands = 0;
  for (const gr::PortalWater::Pool& p : f.portals->pools)
    for (const int face : {int(p.front), p.back}) {
      if (face < 0 || stands >= glass.settings.rooms) continue;
      faces.push_back(uint32_t(face));
      stands += f.glass->windows.plan.sheets[size_t(face)].stands;
    }
  PortalEvents told;
  const int cubes = std::exchange(f.warm_cubes, 0);
  const int one_by_one = std::exchange(glass.settings.faces_a_frame, 6);
  f.warm_water = &told;
  for (const uint32_t face : faces) {
    const ge::glass::Sheet& s = f.glass->windows.plan.sheets[face];
    const double off = std::max(s.round[0], s.round[1]) + kWarmEyeM;
    const ge::core::Vec3 &m = s.middle, &n = s.normal;
    view.eye[0] = m.x + n.x * off, view.eye[1] = m.y + n.y * off, view.eye[2] = m.z + n.z * off;
    view.heading = std::atan2(-n.x, -n.z);
    view.pitch = -std::atan2(n.y, std::hypot(n.x, n.z));
    PortalCrossing c;  // somebody comes out of it: its drops are drawn too
    c.at[0] = m.x, c.at[1] = m.y, c.at[2] = m.z;
    c.way[0] = 5 * n.x, c.way[1] = 5 * n.y, c.way[2] = 5 * n.z;
    c.leaving = true;
    told.crossings.push_back(c);
    const uint32_t frames = s.stands + kWarmFrames;
    for (uint32_t i = 0; i < frames && f.glass.get() == made; ++i) {
      draw_world(d, f, view, FxFrame{}, nullptr, 0, ge::ui::DrawList{}, {});
      told.clear();
    }
    // Not drawn as water in this look, or the panes were made anew at another level.
    if (f.models.portals == nullptr || f.glass.get() != made) break;
  }
  f.warm_water = nullptr;
  f.warm_cubes = cubes;
  if (f.glass.get() != made) return;
  glass.settings.faces_a_frame = one_by_one;
  // Rooms never looked at again are kept as the first frame that wants them sees them.
  if (glass.settings.refresh_frames <= 0) std::ranges::fill(glass.kept, gr::Glass::Kept{});
  gr::set_portals(*f.portals, f.glass->windows.plan);  // the splash forgotten: lying still
}

void encode_warm_water(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                       wgpu::CommandEncoder& e) {
  if (!f.portals || f.models.portals == nullptr) return;
  FxFrame fx;
  fx.portals = *f.warm_water;
  // The water's own clock runs on, so the drops are in the air.
  gr::FrameView later = view;
  if (fx.portals.crossings.empty()) later.time_s = f.portals->clock + kWarmStepS;
  f.figures.clear();
  prepare_world_portals(d, f, fx, later);
  encode_world_glass(d, f, e);
  encode_world_portals(f, e);
  gr::OverPass over{f.rec, e, f.targets, "over"};
  gr::draw_glass(f.glass->glass, f.pipelines, over, f.frame);
  over.end();
}

bool prepare_world_glass(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                         const gr::FrameView& view, const ba::Options& o,
                         std::span<const Placed> drawn, std::span<const effects::Light> lights) {
  if (!f.glass || !f.glass->on) return false;
  GE_ZONE("world.glass");
  // r_mirrors 2: nobody before the panes and none of the moment's lights in them.
  const bool alone = o.mirror_level;
  if (alone) drawn = {}, lights = {};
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
    // As it falls on the walls: a flashlight's cone, and softened close by. As a bare bulb's, its
    // light turned the water of a teleporter one flat white as he walked up to it.
    if (g.kind == ge::bake::LightKind::spot) {
      for (int k = 0; k < 3; ++k) s.lamp.dir[k] = float(g.dir[k]);
      for (int k = 0; k < 2; ++k) s.lamp.cone_cos[k] = float(g.cone_cos[k]);
    }
    s.lamp.core = float(g.core);
    s.lamp.reach = float(g.reach);
    s.lamp.size = 0.18 * g.core;  // a burst's bright middle, not a point
    s.lamp.in_white = true;
    s.lamp.image = kGlint;
    if (g.kind == ge::bake::LightKind::spot) {  // a lens, as bright as a burst's middle is
      s.lamp.image *= float(kLensM * kLensM / (s.lamp.size * s.lamp.size));
      s.lamp.size = kLensM;
    }
    s.worth = std::max({g.colour[0], g.colour[1], g.colour[2]}) / far2;
    if (s.worth > 0) seen.push_back(s);
  }
  std::ranges::stable_sort(seen, [](const Seen& a, const Seen& b) { return a.worth > b.worth; });
  std::array<gr::GlassLamp, gr::kMaxGlassLamps> lamps;
  const size_t lit = std::min(seen.size(), lamps.size());
  for (size_t i = 0; i < lit; ++i) lamps[i] = seen[i].lamp;

  std::vector<std::array<double, 3>> bodies;
  bodies.reserve(drawn.size() + fx.game_bodies.size());
  const std::span<const Placed> games = alone ? std::span<const Placed>() : fx.game_bodies;
  for (const std::span<const Placed> some : {drawn, games})
    for (const Placed& p : some) {
      const ge::camera::Vec3 at = engine_point(p.origin);
      bodies.push_back({at.x, at.y, at.z});
    }
  // A warm-up asks for the figures' mirror too, so its pictures are there before anybody looks.
  const bool own = f.warm_water != nullptr ||
                   (!alone && fx.has_self && f.picture->draw_entities && !f.from_above);
  ba::prepare_bsp_glass(d, f.bsp, *f.glass, view, f.staged,
                        std::span<const gr::GlassLamp>(lamps.data(), lit), bodies, own);
  return f.glass->glass.mirror.on;
}

void encode_world_glass(ge::gpu::Device& d, WorldDraw& f, wgpu::CommandEncoder& e) {
  if (!f.glass || !f.glass->on) return;
  const bool engine_sky = !f.bsp.options.pack_sky && !f.bsp.options.sky_played;
  ba::encode_bsp_glass(d, f.bsp, *f.glass, f.pipelines, f.rec, e,
                       engine_sky ? &f.skypass : nullptr);
  const gr::GlassMirror& mirror = f.glass->glass.mirror;
  if (!mirror.on) return;
  gr::FrameTargets into;
  into.width = mirror.width;
  into.height = mirror.height;
  into.hdr_view = mirror.colour_view;
  into.depth_view = mirror.depth_view;
  into.motion_view = mirror.motion_view;
  draw_mirrored_models(f.models, f.pipelines, f.rec, e, into, f.glass_figures_frame,
                       "glass.figures", 0, 1, true);
  if (f.materials)  // a 46 map's game draws its own figures (world_things.hpp)
    encode_materials_mirror(d, *f.materials, f.pipelines, f.rec, e, mirror, f.frame);
}

}  // namespace shooters_edge::client::detail::world_draw
