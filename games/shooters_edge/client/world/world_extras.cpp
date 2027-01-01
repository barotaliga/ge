// The modern look's extra passes in the window (world_extras.hpp).
//
// ge:summary The window's water, lava, slime and flames passes, each behind its switch
// ge:keywords world-extras water liquids flames wind switches create_extras
// ge:skill render shooter enhance
#include "shooters_edge/client/world/world_extras.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

#include "bsp/app/bsp_flames.hpp"
#include "bsp/app/bsp_liquids.hpp"
#include "bsp/app/bsp_living.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/survey.hpp"
#include "core/prng.hpp"
#include "render/flame.hpp"
#include "render/liquid.hpp"
#include "render/liquid_wade.hpp"
#include "render/underwater.hpp"
#include "render/water.hpp"
#include "render/water_stream.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_extras_internal.hpp"
#include "water/entry.hpp"
#include "water/float.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace gr = ge::render;

constexpr double kDegree = 3.14159265358979323846 / 180;
// The rms slope of the swell the pools keep from the players in them (rad): low, so a pool no one
// is in lies nearly still, the way a hall's water does.
constexpr double kPoolChop = 0.02;
// A round's ring goes on the water body whose level is within this of where it went in, m.
constexpr double kWaterLevelReachM = 0.5;
// Drawn over a liquid: a lava's smoke, a slime's gas, a lump thrown up.
constexpr double kLavaAirM = gr::kAirTop, kSlimeAirM = gr::kShimmerHeight + 0.5;

void WorldExtrasDeleter::operator()(WorldExtras* x) const {
  if (x == nullptr) return;
  hush_acid(x->ears);
  hush_lava(x->lava_ears);
  delete x;
}

WorldExtrasPtr new_extras(const ba::Scene& scene, const ge::classic::Switches& switches,
                          const ba::AirCvars& air, const shooters_edge::look::Stops& stops,
                          double water_lit) {
  WorldExtrasPtr x(new WorldExtras);
  x->water_lit = water_lit;
  x->scene = &scene;
  x->on = &switches;
  x->air = &air;
  x->stops = &stops;
  return x;
}

void create_extras_part(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines,
                        const wgpu::BindGroupLayout& frame, const gr::Sky& sky, WorldExtras& x,
                        int part) {
  if (part == 0) {
    gr::create_water(d, pipelines, x.water, frame);
    gr::create_underwater(d, pipelines, x.under, frame);
    // The maps' pools are indoors: the water lit by the room, rippled, caustics on its walls and
    // the ceiling over it.
    gr::underwater_look("pool", x.under.look);
    // As clear as the classic games' own view under water (a tint, the room seen to its far
    // wall): a third of the pool look's fog, so a swimmer sees across a deathmatch map's pool.
    x.under.look.fog *= kUnderClear;
    x.motes = x.under.look.motes;
    x.warp = x.under.look.warp;
    x.waterline = x.under.look.waterline;
  } else if (part == 1) {
    gr::create_liquid(d, pipelines, x.liquids, frame);
    // A player dropped in the slime sees a few metres round them, not the two centimetres a toxic
    // ooze lets through; in the lava a thick light-red glowing goo, not the opaque melt.
    x.liquids.under_reach = kUnderReach;
  } else if (part == 2) {
    const ba::AirCvars& air = *x.air;
    gr::create_flames(d, pipelines, x.flames, frame);
    // The waves under the map's wind as far as each pool is open to it (re-laid when it changes).
    x.wind = x.on->wind ? ba::ground_wind(air) : 0;
    x.from = ba::ground_from(air) * kDegree;
    x.rows = ba::rows_of(x.scene->map.family);
    // A deathmatch map's pools are jumped into all game long: never glass, wind or none.
    x.rows.chop = kPoolChop;
    x.rows.water_lit = x.water_lit;
    x.world = ba::liquid_world(*x.scene, x.rows, x.wind, x.from);
    // A pool's ripples as real pool water keeps them: down to a few centimetres long (the
    // surface draws only those its pixels can show), damped by the surface film, never steeper
    // than a ripple stands (water/wake.hpp).
    x.world.world.wakes.shortest = kRippleShortestM;
    x.world.world.wakes.viscosity = ge::water::kPondViscosity;
    x.world.world.wakes.steepest = ge::water::kRippleSteepest;
    ba::add_bsp_liquids(d, x.water, x.liquids, x.world, x.rows);
    for (ba::BspViews& views : x.views) ba::create_bsp_views(d, views, frame, sky);
    create_mirrored(d, pipelines, x, frame, sky);
    // The liquid slots in the order add_bsp_liquids made them: every body that is not water and
    // whose row is known.
    for (size_t i = 0; i < x.world.kinds.size(); ++i) {
      const ba::Kind k = x.world.kinds[i];
      if (k == ba::kWater || !gr::find_liquid_look(k == ba::kLava ? x.rows.lava : x.rows.slime))
        continue;
      x.liquid_kinds.push_back(k);
      x.liquid_moves.push_back(x.world.patches[i].model != 0);
      const gr::LiquidGpuBody& b = x.liquids.bodies[x.liquid_airs.size()].staged;
      x.liquid_airs.push_back(ba::pool_surface(x.scene->map, b.box, b.info[0],
                                               k == ba::kLava ? kLavaAirM : kSlimeAirM));
    }
  }
}

WorldExtrasPtr create_extras(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines,
                             const wgpu::BindGroupLayout& frame, const ba::Scene& scene,
                             const ge::classic::Switches& switches, const ba::AirCvars& air,
                             const shooters_edge::look::Stops& stops, const gr::Sky& sky) {
  WorldExtrasPtr x = new_extras(scene, switches, air, stops);
  for (int part = 0; part < kExtrasParts; ++part)
    create_extras_part(d, pipelines, frame, sky, *x, part);
  return x;
}

void bind_extras_targets(ge::gpu::Device& d, WorldExtras& x, const gr::FrameTargets& targets) {
  gr::create_water_targets(d, x.water, targets);
  gr::bind_underwater(d, x.under, x.water);
  for (size_t k = 0; k < x.views.size(); ++k) {
    ba::size_bsp_views(x.views[k], targets.width, targets.height);
    x.handed[k] = {};
    gr::set_water_views(d, x.water, x.handed[k], int(k));
  }
  x.height = targets.height;
  gr::create_liquid_targets(d, x.liquids, targets);
  gr::bind_flame_targets(d, x.flames, targets);
}

void dress_switches(const ge::classic::Switches& on, ba::Options& options) {
  options.portal_lights = options.portal_lights && on.teleports;
  options.teleport_field = on.teleports;
  options.teleport_lit = on.teleports_lit;
  // Asked for: world_tele_view.hpp keeps it on only on a frame that draws a view.
  options.teleport_view = on.teleports_view;
  options.bonfires = false;  // only a world with its flames made (dress_extras) has them
  if (!on.lava) options.lava_glow = 0;
  if (!on.slime) options.slime_glow = 0;
  // A liquid switched off is the pack's own warped surface, as the classic draws it.
  options.warped_water = !on.water;
  options.warped_slime = !on.slime;
  options.warped_lava = !on.lava;
}

void dress_extras(WorldExtras& x, const gr::FrameView& view, ba::Options& options) {
  const ge::classic::Switches& on = *x.on;
  const bool v2 = options.mode == ba::Mode::v2;
  std::copy(view.eye, view.eye + 3, x.eye);
  if (v2)
    find_pools(x);
  else
    x.pools.clear(), x.lavas.clear();
  dress_switches(on, options);
  options.bonfires = v2 && on.flames && on.bonfires && x.flames_drawn;
  x.fire_look.bonfires = options.bonfires;
  x.fire_look.pace = options.fire_pace;
  for (double& a : x.fire_look.air) a = 0;
  if (on.wind) ba::wind_air(*x.air, view.time_s, x.fire_look.air);
  // A map's visibility is often worked out with the liquids opaque, so from either side of a
  // surface the leaves past it are not in the eye's set: under the water the room over it must be
  // drawn for the view up, and an eye over a level but within its waterline band shows the water
  // under the line through the lens, the pool's walls and floor with it (culled, the frame showed
  // the map's far rooms from behind through the pool, a white flash on surfacing). This frame's
  // eye, not the last one's, so the frame the eye crosses the level is drawn whole too.
  // The waterline band: the eye up to kWaterlineBand (and a quarter metre for the frame's move)
  // over a drawn pool's level, inside its plan.
  const double* e = view.eye;
  const auto band = [e](const gr::Water::Slot& pool) {
    const float* plan = pool.staged.box;
    const double over = e[1] - pool.staged.info[0];
    const bool in_plan = plan[0] <= e[0] && e[0] <= plan[2] && plan[1] <= e[2] && e[2] <= plan[3];
    return !pool.hidden && in_plan && over >= 0 && over <= gr::kWaterlineBand + 0.25;
  };
  const bool wet = x.scene && ba::eye_water_body(x.scene->map, x.world, e) != -1;
  if (v2 && on.water && (wet || std::any_of(x.water.bodies.begin(), x.water.bodies.end(), band)))
    options.pvs = false;
  // The pools the lights shine through (bsp.wgsl's across_pools): the drawn water bodies, the
  // light's own fall in each (its optics' diffuse attenuation, the mean of the three) and its
  // surface's rms slope (the laid waves', the detail's and the chop's) for the ripples' wobble.
  options.pools.clear();
  if (v2 && on.water) {
    // The nearest to the eye where there are more: a pool cut round a dry floor is several bodies.
    std::vector<std::pair<double, const gr::Water::Slot*>> near;
    for (const gr::Water::Slot& pool : x.water.bodies) {
      if (pool.hidden) continue;
      const float* b = pool.staged.box;
      const double away[3] = {e[0] - std::clamp(e[0], double(b[0]), double(b[2])),
                              e[1] - pool.staged.info[0],
                              e[2] - std::clamp(e[2], double(b[1]), double(b[3]))};
      near.push_back({away[0] * away[0] + away[1] * away[1] + away[2] * away[2], &pool});
    }
    const size_t kept = std::min(near.size(), size_t(ba::kShadowPools));
    std::partial_sort(near.begin(), near.begin() + std::ptrdiff_t(kept), near.end());
    for (size_t n = 0; n < kept; ++n) {
      const gr::Water::Slot& pool = *near[n].second;
      ba::Options::Pool w;
      for (int i = 0; i < 4; ++i) w.box[i] = pool.staged.box[i];
      w.level = pool.staged.info[0];
      w.extinction = (pool.staged.kd[0] + pool.staged.kd[1] + pool.staged.kd[2]) / 3.0;
      w.chop = std::clamp(std::sqrt(pool.mss), 0.02, 0.25);
      options.pools.push_back(w);
    }
  }
}

// Water body `i`'s top (`over`: seen from above it) or underside, as the map has it.
const ba::PoolSurface& surface_of(WorldExtras& x, size_t i, bool over) {
  if (x.surfaces.size() <= i) x.surfaces.resize(x.water.bodies.size());
  const gr::Water::Slot& s = x.water.bodies[i];
  const double level = over ? double(s.staged.info[0]) : double(s.floor);
  std::optional<ba::PoolSurface>& kept = x.surfaces[i][over ? 0 : 1];
  if (!kept || kept->level != level ||
      !std::equal(kept->box.begin(), kept->box.end(), s.staged.box))
    kept = ba::pool_surface(x.scene->map, s.staged.box, level);
  return *kept;
}

// The levels of water that have a mirror and a view up this frame, the map drawn again for each and
// handed to the water (render/water_views.hpp's choice, by what is seen; none unless `planar`). A
// pool the map's visibility rules out is kept from it: until a frame has been drawn of it, the
// choice can only take it to show.
void draw_water_views(ge::gpu::Device& d, WorldExtras& x, const gr::FrameView& view,
                      const gr::FrameUniforms& uniforms, int eye_in, bool planar) {
  gr::WaterPicks picks;
  if (planar) {
    std::vector<size_t> past;
    // An eye in the water is asked nothing: a map's visibility often stops at the water's surface.
    for (size_t i = 0; eye_in == -1 && i < x.water.bodies.size(); ++i) {
      const gr::Water::Slot& s = x.water.bodies[i];
      if (s.hidden) continue;
      const bool over = view.eye[1] > s.staged.info[0];
      if (!ba::pool_may_show(x.scene->map, surface_of(x, i, over), uniforms.view_proj, view.eye))
        past.push_back(i);
    }
    for (const size_t i : past) x.water.bodies[i].hidden = true;
    picks = gr::pick_water_views(d, x.water, view, eye_in);
    for (const size_t i : past) x.water.bodies[i].hidden = false;
  } else if (x.water.picker.on) {
    x.water.picker = {};
  }
  for (size_t k = 0; k < picks.size(); ++k) {
    const auto [body, below, share] = picks[k];
    const float no_box[4] = {0, 0, 0, 0};
    const float* box = no_box;
    double level = 0, top = 0;
    if (body >= 0) {
      const gr::Water::Slot& s = x.water.bodies[size_t(body)];
      box = s.staged.box;
      top = s.staged.info[0];
      // From the air under a pool's underside: the mirror in its floor's plane, the view up from
      // its top.
      level = below && eye_in == -1 ? s.floor : top;
    }
    ba::prepare_bsp_views(d, x.views[k], uniforms, body, level, below, box, top, x.mirrors == 2,
                          gr::wants_view_up(x.water, picks[k]));
    const gr::WaterViews now = ba::water_views(x.views[k]);
    gr::WaterViews& was = x.handed[k];
    if (now.body != was.body || now.below != was.below || now.has_up != was.has_up ||
        now.level != was.level) {
      was = now;
      gr::set_water_views(d, x.water, was, int(k));
    }
    gr::set_water_up_view(x.water, now.up_view_proj, int(k));
  }
}

namespace {

// The lavas and slimes past the map's walls hidden: a lake is drawn up anew every frame it may show
// (its rafts, its heat), and the renderer knows the screen's sides alone. Their slots as they stood
// into `was`, for whoever asks after a pool that nobody sees: its sound, who wades in it.
void hide_unseen_liquids(WorldExtras& x, const double eye[3], std::vector<uint8_t>& was) {
  was.clear();
  for (size_t i = 0; i < x.liquids.bodies.size() && i < x.liquid_airs.size(); ++i) {
    gr::Liquids::Slot& slot = x.liquids.bodies[i];
    was.push_back(slot.hidden ? 1 : 0);
    if (slot.hidden || x.liquid_moves[i] != 0) continue;
    const ba::PoolSurface& air = x.liquid_airs[i];
    const bool in_it = eye[1] < air.level && eye[0] > air.box[0] && eye[0] < air.box[2] &&
                       eye[2] > air.box[1] && eye[2] < air.box[3];
    slot.hidden = !in_it && !ba::pool_in_set(x.scene->map, air, eye);
  }
}

}  // namespace

void wait_extras_living(WorldExtras& x) { x.living.wait = true; }

namespace {

// Whether water body `i` (the world's index) is drawn with nothing to be seen through it: every one
// under r_water_clear 0, and under 2 each whose map does not paint it see-through.
bool is_solid(const WorldExtras& x, size_t i) {
  if (x.clear == 1 || i >= x.world.pools.size()) return false;
  const float alpha = x.world.pools[i].alpha;
  return x.clear == 0 || alpha < 0 || alpha >= 1;
}

// The world's index of water slot `slot`; past the bodies when there is none.
size_t water_of(const WorldExtras& x, int slot) {
  for (size_t i = 0; i < x.world.kinds.size(); ++i)
    if (x.world.kinds[i] == ba::kWater && slot-- == 0) return i;
  return x.world.kinds.size();
}

// A solid water holds back all light within a hair of its surface, so it shows its own colour and
// what it mirrors, and nothing under it. Its own colour is what so much of it would show over a
// dark bed: a depth without end would leave the scattered blue alone, with nothing to grey it. To
// a swimmer (`swims`) each keeps its own: the water round the eye is mixed of all those it is in.
void make_solid(WorldExtras& x, bool swims) {
  constexpr float kHoldsBack = 2000;  // a metre's share: nothing past 2 mm
  constexpr double kShownM = 1.5;
  size_t slot = 0;
  for (size_t i = 0; i < x.world.kinds.size() && slot < x.water.bodies.size(); ++i) {
    if (x.world.kinds[i] != ba::kWater) continue;
    const bool solid = !swims && is_solid(x, i);
    float* const deep = x.water.bodies[slot].staged.deep;
    float* const c = x.water.bodies[slot++].staged.c;
    const ge::water::Rgb& own = x.world.world.bodies[i].optics.c;
    const ge::water::Rgb& scattered = x.world.world.bodies[i].optics.deep;
    c[0] = solid ? kHoldsBack : float(own.r);
    c[1] = solid ? kHoldsBack : float(own.g);
    c[2] = solid ? kHoldsBack : float(own.b);
    const auto shown = [solid](double full, double held_back) {
      return float(solid ? full * (1 - std::exp(-held_back * kShownM)) : full);
    };
    deep[0] = shown(scattered.r, own.r);
    deep[1] = shown(scattered.g, own.g);
    deep[2] = shown(scattered.b, own.b);
  }
}

}  // namespace

void prepare_extras(ge::gpu::Device& d, WorldExtras& x, ba::BspDraw& bsp, const gr::FrameView& view,
                    const ba::Options& options, const gr::FrameUniforms& uniforms,
                    std::span<const ba::Mover> movers, std::span<const ge::bake::Light> guests) {
  const ge::classic::Switches& on = *x.on;
  const bool v2 = options.mode == ba::Mode::v2;
  x.bsp = &bsp;
  for (gr::Water::Slot& s : x.water.bodies) s.hidden = !v2 || !on.water;
  for (size_t i = 0; i < x.liquids.bodies.size() && i < x.liquid_kinds.size(); ++i) {
    const bool shown = x.liquid_kinds[i] == ba::kLava ? on.lava : on.slime;
    x.liquids.bodies[i].hidden = !v2 || !shown;
  }
  ba::move_liquids(bsp, x.liquids, x.world, x.rows);
  // The map's wind changed (sv_wind, sv_wind_dir, r_wind): the waves laid again under it.
  const double wind = on.wind ? ba::ground_wind(*x.air) : 0,
               from = ba::ground_from(*x.air) * kDegree;
  if (wind != x.wind || from != x.from) {
    x.wind = wind;
    x.from = from;
    ba::relay_liquid_wind(d, x.water, x.world, wind, from);
  }
  // The pools' pace changed (r_water_speed): their waves staged again at it.
  if (options.water_pace != x.pace) {
    x.pace = options.water_pace;
    ba::relay_liquid_pace(d, x.water, x.world, x.pace);
  }
  // The liquids' own light, as bright against the rooms by day as by night.
  const double gain = options.own_light > 0 ? options.own_light : ba::own_light_gain(view);
  if (gain != x.own_light) ba::relay_own_light(x.liquids, x.own_light, gain);
  x.own_light = gain;
  ba::relay_liquid_amounts(x.liquids, x.rows, options.lava_bright * gain, options.slime_fumes);
  ba::light_rooms(x.water, x.liquids, x.world, x.rows, options.minlight, options.brightness);
  ba::light_living_pools(x.living, x.scene->map, bsp, options, x.water, x.liquids, x.world, x.rows,
                         x.mirrors == 2 ? std::span<const ge::bake::Light>() : guests);
  // The eye in the water when the map's leaf there is water: at any depth, in any passage.
  const int eye_in = ba::eye_water_body(x.scene->map, x.world, view.eye);
  make_solid(x, eye_in != -1);
  // In water with no surface over the eye (a flooded tunnel) there is no telling whose it is.
  const bool closed = eye_in >= 0 ? is_solid(x, water_of(x, eye_in)) : eye_in != -1 && x.clear != 1;
  // The caustics and the shafts only where the sun reaches the water (found again as it moves).
  const double sun[3] = {uniforms.sun[0], uniforms.sun[1], uniforms.sun[2]};
  ba::light_pools_by_sun(x.water, x.scene->map, x.world, sun);
  // The water's stop: what the surface sums and reads, and whether the map is drawn again for it.
  using shooters_edge::look::Stop;
  const Stop stop = x.stops->water;
  x.water.quality = {.chop = stop >= Stop::medium,
                     .sunlight = stop == Stop::high,
                     .reflect = stop >= Stop::medium,
                     .shore = stop >= Stop::medium,
                     .screen = x.mirrors != 2,
                     .window = x.window && !closed};
  const bool planar = v2 && on.water && stop == Stop::high;
  draw_water_views(d, x, view, uniforms, eye_in, planar);
  // A slot whose first ring is done is handed its rings again without it.
  for (size_t i = 0; i < x.water.bodies.size(); ++i) {
    const gr::Water::Slot& slot = x.water.bodies[i];
    if (slot.rings_until <= view.time_s) x.rung.push_back({static_cast<int>(i), slot.rings_body});
  }
  std::sort(x.rung.begin(), x.rung.end());
  x.rung.erase(std::unique(x.rung.begin(), x.rung.end()), x.rung.end());
  for (const auto& [ring_slot, ring_body] : x.rung) {
    // Rings outlive their frame: older ones fade on the water's own clock (Wakes::life).
    if (ring_slot < static_cast<int>(x.water.bodies.size()))
      gr::set_water_wakes(d, x.water, ring_slot, x.world.world.wakes, ring_body, view.time_s);
  }
  x.rung.clear();
  gr::prepare_water(d, x.water, view, eye_in);
  // The specks suspended in the water, as many as r_water_specks keeps (round a swimmer they
  // read as bubbles).
  x.under.look.motes = x.motes * options.water_specks;
  x.under.look.warp = options.water_warp ? x.warp : 0;  // r_waterwarp
  // No picture half in the water and half in the air where nothing may be seen through the surface.
  x.under.look.waterline = x.window && x.clear == 1 ? x.waterline : 0;
  gr::prepare_underwater(d, x.under, x.water, view, x.height);
  x.liquids.shimmer = on.heathaze;
  x.liquids.fumes = on.fumes;
  if (x.mirrors == 2) x.stirs.clear();  // nor what anybody stirs up
  gr::set_liquid_stirs(x.liquids, x.stirs);
  std::vector<uint8_t>& was = x.liquids_hidden;
  hide_unseen_liquids(x, view.eye, was);
  if (on.fumes) ba::lid_lava_air(x.scene->map, movers, x.liquids, x.world, x.rows);
  gr::prepare_liquid(d, x.liquids, view);
  for (size_t i = 0; i < was.size(); ++i) x.liquids.bodies[i].hidden = was[i] != 0;
  // The rooms' light off the lava flickers with it, a frame behind.
  bsp.lava_levels.clear();
  if (bsp.living) bsp.living->glows.clear();
  if (v2 && on.lava)
    (ba::living_now(bsp, options) ? ba::level_lava_glows : ba::level_lava_lamps)(
        bsp, x.liquids, x.world, x.rows, view.eye);
  bsp.fire_bends = x.passing.bends;  // their shadows lean a frame behind, as the lava's light
  x.fires.clear();
  if (v2 && on.flames && x.flames_drawn)
    ba::bsp_fires(*x.scene, view.time_s, options.brightness * options.fire_glow, x.fires,
                  x.fire_look);
  // The hot marks' small flames (r_decals: the modern look's already), in the map's fires' light.
  for (gr::Flame f : x.mark_fires) {
    f.relative = static_cast<float>(ba::kFireGlow * options.brightness * options.fire_glow);
    x.fires.push_back(f);
  }
  gr::prepare_flames(d, x.flames, x.fires, view);
  prepare_mirrored(d, x, view, uniforms);
}

namespace {

// The players among `x.waders` who were not in lava a frame ago, each a blow as hard as he fell.
void plunge_waders(WorldExtras& x, double t_s) {
  constexpr double kGapS = 0.25;                  // no longer than this since the last frame
  constexpr double kJumpMs = 5, kStepped = 0.35;  // a jump's fall is a whole blow; a step's share
  const double dt = t_s - x.waded_t;
  const bool runs = dt > 0 && dt <= kGapS;
  for (const gr::LiquidWader& w : x.waders) {
    const auto same = [&](const gr::LiquidWader& k) { return k.id == w.id; };
    if (!runs || std::any_of(x.waded.begin(), x.waded.end(), same)) continue;
    const int body = gr::liquid_body_at(x.liquids, w.feet[0], w.feet[1], w.feet[2]);
    if (body < 0 || x.liquid_kinds[size_t(body)] != ba::kLava) continue;
    // How far under it he is after one frame says how fast he came.
    const double level = double(x.liquids.bodies[size_t(body)].staged.info[0]);
    const double strength = std::clamp((level - w.feet[1]) / (kJumpMs * dt), kStepped, 1.3);
    gr::plunge_liquid(x.liquids, x.wading, w.feet[0], level, w.feet[2], t_s, false, strength);
    x.splashes.push_back({body,
                          {w.feet[0], level, w.feet[2]},
                          uint32_t(w.id) * 2654435761u ^ uint32_t(int64_t(t_s * 1000)),
                          std::min(strength, 1.0)});
  }
  if (dt != 0) {
    x.waded = x.waders;
    x.waded_t = t_s;
  }
}

}  // namespace

void wade_extras(WorldExtras& x, std::span<const Placed> models,
                 std::span<const Placed> game_bodies, const Placed* self, double t_s) {
  // A player's feet under his origin (units); the liquids are the map's cells, either family's.
  using ge::bsp::Cell;
  constexpr float kFeetUnits = -24;
  constexpr double kPlayerHeightM = 1.4;
  x.waders.clear();
  auto add = [&](const Placed& p) {
    if (p.cut) return;  // the own body seen from his eyes: the self wades
    // In it when the point a few units over his feet is lava or slime.
    const float probe[3] = {p.origin.x, p.origin.y, p.origin.z + kFeetUnits + 6};
    const Cell c = ge::bsp::cell_at(x.scene->map, probe);
    const ge::camera::Vec3 feet = engine_point({p.origin.x, p.origin.y, p.origin.z + kFeetUnits});
    // The map's cells do not hold a pool it raises or drains: its box does.
    const auto in = [&](const AcidPool& q) {
      return q.moves && feet.x > q.box[0] && feet.x < q.box[2] && feet.z > q.box[1] &&
             feet.z < q.box[3] && feet.y < q.level - 0.15 && feet.y > q.floor;
    };
    if (c != Cell::slime && c != Cell::lava && std::none_of(x.pools.begin(), x.pools.end(), in) &&
        std::none_of(x.lavas.begin(), x.lavas.end(), in))
      return;
    x.waders.push_back({p.entity, {feet.x, feet.y, feet.z}, kPlayerHeightM});
  };
  // r_mirrors 2: nobody's furrow, which runs on past the corner they went round.
  const bool on = x.on->wade && (x.on->lava || x.on->slime) && x.mirrors != 2;
  for (const Placed& p : models)
    if (p.entity > 0 && p.entity <= ge::shooter::kMaxClients) add(p);
  for (const Placed& p : game_bodies) add(p);
  if (self != nullptr) add(*self);
  x.splashes.clear();
  // Into the lava with a leap: the crust broken under him, drops thrown up, his plunge heard.
  if (on && x.on->lava) plunge_waders(x, t_s);
  gr::wade_liquids(x.liquids, x.wading, x.waders, t_s, on);
}

namespace {

// A pool is often several bodies side by side, its surface one level: how far round a ring the
// other bodies take it, m; and how near their levels lie to be one surface.
constexpr double kRingReachM = 4, kSameLevelM = 0.05;

}  // namespace

void ring_across(WorldExtras& x, const ge::water::Ring& ring) {
  const auto& bodies = x.world.world.bodies;
  if (ring.body < 0 || size_t(ring.body) >= bodies.size()) return;
  const double level = bodies[size_t(ring.body)].level;
  int slot = 0;
  for (size_t i = 0; i < bodies.size() && slot < ba::kPoolBodies; ++i) {
    if (x.world.kinds[i] != ba::kWater) continue;
    const ge::water::Body& b = bodies[i];
    const bool near = ring.x >= b.box[0] - kRingReachM && ring.x <= b.box[2] + kRingReachM &&
                      ring.z >= b.box[1] - kRingReachM && ring.z <= b.box[3] + kRingReachM;
    if (near && std::abs(b.level - level) <= kSameLevelM) {
      ge::water::Ring r = ring;
      r.body = int(i);
      ge::water::emit_ring(x.world.world.wakes, r);
      x.rung.push_back({slot, int(i)});
    }
    ++slot;
  }
}

int water_round(const WorldExtras& x, double px, double pz, double lo, double hi) {
  const auto& bodies = x.world.world.bodies;
  int best = -1;
  double best_d = 1e300;
  int slot = 0;
  for (size_t i = 0; i < bodies.size(); ++i) {
    if (x.world.kinds[i] != ba::kWater) continue;
    const bool drawn = slot < int(x.water.bodies.size()) && !x.water.bodies[size_t(slot)].hidden;
    ++slot;
    const ge::water::Body& b = bodies[i];
    if (!drawn || px < b.box[0] || px > b.box[2] || pz < b.box[1] || pz > b.box[3]) continue;
    if (b.level < lo - 0.1 || b.level > hi + 0.3) continue;
    const double d = std::abs(b.level - 0.5 * (lo + hi));
    if (d < best_d) {
      best_d = d;
      best = int(i);
    }
  }
  return best;
}

bool extras_water_near(const void* p, const double at[3]) {
  // A figure's origin within this of a water body's box and level, m: a tall one's feet reach it.
  constexpr double kNearM = 3;
  const WorldExtras& x = *static_cast<const WorldExtras*>(p);
  if (!x.on->water) return false;
  const auto& bodies = x.world.world.bodies;
  for (size_t i = 0; i < bodies.size(); ++i) {
    if (x.world.kinds[i] != ba::kWater) continue;
    const ge::water::Body& b = bodies[i];
    if (at[0] >= b.box[0] - kNearM && at[0] <= b.box[2] + kNearM && at[2] >= b.box[1] - kNearM &&
        at[2] <= b.box[3] + kNearM && std::abs(at[1] - b.level) <= kNearM)
      return true;
  }
  return false;
}

void swim_extras(WorldExtras& x, std::span<const FigureBox> figures, double t_s) {
  // A person in his gear: about as dense as the water (entry.hpp's player). Any other figure (a
  // monster, a gib, a limp body) by its box: a body fills about a third of the box round it.
  constexpr double kPersonKg = 90, kPersonM3 = 0.088, kFill = 0.35, kWaterKg = 1000;
  // A figure moved further than this in a frame went somewhere else (a teleport, a respawn), m;
  // and a frame longer than this is no measure of its speed, s.
  constexpr double kJumpM = 3, kLongestS = 0.5;
  // Coming out, the body must be rising this fast (m/s): wading out of a pool's edge steps out
  // slowly and drips, it does not splash.
  constexpr double kRiseMs = 0.8;
  // The rings a swimmer's strokes leave last this long (the shots' are 2.5 s): a wake behind him
  // across a pool, gone before the pool fills with them. Treading water, a ring this often and
  // this large.
  constexpr double kStrokeLifeS = 6, kTreadS = 0.9, kTreadM3 = 0.002, kTreadLifeS = 4;
  // A player swims stretched out, his length a person's, whatever his box (an upright box).
  constexpr double kSwimmerM = 1.8;
  // On the ground it wades while the water comes no higher than this share of it: the waist.
  constexpr double kWadesShare = 0.5;
  // A head this far under the surface still lifts it, m: a swimmer just under it.
  constexpr double kUnderReachM = 0.3;
  for (auto& w : x.swims) w.seen = false;
  if (!x.on->water) {
    x.swims.clear();
    return;
  }
  for (const FigureBox& f : figures) {
    if (f.crate) continue;
    const double c[3] = {0.5 * (f.lo[0] + f.hi[0]), 0.5 * (f.lo[1] + f.hi[1]),
                         0.5 * (f.lo[2] + f.hi[2])};
    // Where it stands, not its lowest point: a foot lifted out of the shallows is still wading.
    const double feet = stands_at(f);
    const bool afoot = ge::shooter::on_foot(x.steps, f.entity);
    const int body = water_round(x, c[0], c[2], feet, f.hi[1]);
    auto k = std::find_if(x.swims.begin(), x.swims.end(),
                          [&](const WorldExtras::Swim& w) { return w.entity == f.entity; });
    const double level = body >= 0 ? x.world.world.bodies[size_t(body)].level : -1e300;
    const bool wet = body >= 0 && feet < level;
    if (k == x.swims.end()) {
      WorldExtras::Swim w;
      w.entity = f.entity;
      std::copy(c, c + 3, w.c);
      w.t = t_s;
      w.wet = wet;
      w.seen = true;
      x.swims.push_back(w);
      continue;
    }
    WorldExtras::Swim& w = *k;
    w.seen = true;
    const double dt = t_s - w.t;
    const double v[3] = {(c[0] - w.c[0]) / std::max(dt, 1e-3), (c[1] - w.c[1]) / std::max(dt, 1e-3),
                         (c[2] - w.c[2]) / std::max(dt, 1e-3)};
    const double moved = std::hypot(c[0] - w.c[0], c[1] - w.c[1], c[2] - w.c[2]);
    const bool was = w.wet;
    std::copy(c, c + 3, w.c);
    w.t = t_s;
    w.wet = wet;
    if (dt <= 0 || dt > kLongestS || moved > kJumpM) {
      w.strokes = {};
      continue;
    }
    if (body < 0) continue;
    const double across[2] = {f.hi[0] - f.lo[0], f.hi[2] - f.lo[2]};
    const double box_m3 = across[0] * across[1] * double(f.hi[1] - f.lo[1]);
    ge::water::Entrant e{.mass = f.player ? kPersonKg : kFill * box_m3 * kWaterKg,
                         .volume = f.player ? kPersonM3 : kFill * box_m3,
                         .footprint = 0.5 * across[0] * across[1],
                         .x = c[0],
                         .y = level,
                         .z = c[2],
                         .vx = v[0],
                         .vy = v[1],
                         .vz = v[2]};
    // Its feet through the surface: going in, a crater and its ring; coming up out of it fast (a
    // jump out, a limp body tossed), a ring. No drops are thrown up: they read as sparks.
    if (wet != was && (wet || v[1] > kRiseMs)) {
      if (afoot) continue;  // it walked in or out: its steps ring (step_extras)
      e.leaving = !wet;
      w.through = t_s;
      const ge::water::Entry entry = ge::water::entry_of(e, body, t_s);
      if (entry.ring.volume > 0) ring_across(x, entry.ring);
      continue;
    }
    // On its feet in the shallows it does not swim: the water rings at its steps alone.
    if (afoot && level - feet < kWadesShare * (f.hi[1] - feet)) {
      w.strokes = {};
      w.still = t_s;
      continue;
    }
    // In it with the head at or over the surface: the strokes' wake while moving, a small ring
    // now and then treading water.
    if (!wet || f.hi[1] < level - kUnderReachM) continue;
    // His strokes and kicks and the bow wave as long as he is (water/wake.hpp's swim_strokes).
    ge::water::Wakes strokes;
    strokes.shortest = x.world.world.wakes.shortest;
    const double length = std::max(across[0], across[1]), beam = std::min(across[0], across[1]);
    const double draught = std::clamp(level - feet, 0.05, 0.6);
    ge::water::swim_strokes(strokes, w.strokes, body, c[0], c[2], v[0], v[2],
                            f.player ? kSwimmerM : std::max(length, beam), beam, draught, t_s,
                            kStrokeLifeS);
    for (const ge::water::Ring& r : strokes.rings) ring_across(x, r);
    if (strokes.rings.empty() && std::hypot(v[0], v[2]) < 0.3 && t_s - w.still > kTreadS) {
      w.still = t_s;
      ring_across(x, {.x = c[0],
                      .z = c[2],
                      .t0 = t_s,
                      .volume = kTreadM3 * std::min(1.0, e.volume / kPersonM3),
                      .size = 0.5 * beam,
                      .body = body,
                      .life = kTreadLifeS,
                      .edge = 1});
    }
  }
  std::erase_if(x.swims, [](const WorldExtras::Swim& w) { return !w.seen; });
}

void shot_extras(WorldExtras& x, std::span<const LiquidHit> hits, double t_s) {
  // A round is a small, fast body: a crater in lava; on water a ring the size of a
  // pellet's splash that dies within a few seconds, so it ripples the water round it and eases
  // out long before it reaches across a pool (water/wake.hpp: the ring's own life).
  constexpr double kRingM = 0.06, kRingSpeed = 6, kRingStrength = 1, kRingLifeS = 2.5,
                   kCraterStrength = 0.6;
  for (const LiquidHit& h : hits) {
    if (h.slime) continue;
    if (h.lava) {
      if (!x.on->lava) continue;
      const int body = gr::plunge_liquid(x.liquids, x.wading, h.at[0], h.at[1], h.at[2], t_s, false,
                                         kCraterStrength);
      if (body >= 0)
        x.splashes.push_back({body,
                              {h.at[0], h.at[1], h.at[2]},
                              uint32_t(t_s * 1000) * 2654435761u ^ uint32_t(x.splashes.size())});
      continue;
    }
    // The water body the round went into: the one whose box holds the point and whose level is
    // nearest it.
    int best = -1;
    double best_d = kWaterLevelReachM;
    for (size_t i = 0; i < x.world.world.bodies.size(); ++i) {
      if (x.world.kinds[i] != ba::kWater) continue;
      const ge::water::Body& b = x.world.world.bodies[i];
      const bool inside =
          h.at[0] >= b.box[0] && h.at[0] <= b.box[2] && h.at[2] >= b.box[1] && h.at[2] <= b.box[3];
      const double d = std::abs(b.level - h.at[1]);
      if (inside && d < best_d) {
        best_d = d;
        best = static_cast<int>(i);
      }
    }
    if (best < 0) continue;
    // The ring on that body and on every body of the same surface within its reach.
    const ge::water::Splash sp{
        .x = h.at[0], .y = h.at[1], .z = h.at[2], .speed = kRingSpeed, .size = kRingM};
    ge::water::Wakes one;
    ge::water::splash_ring(one, best, sp, t_s, kRingStrength, kRingLifeS);
    for (ge::water::Ring r : one.rings) {
      r.edge = 1;  // a round's sharp splash: a train of short ripples
      ring_across(x, r);
    }
  }
}

void set_extras_air_draws(WorldExtras& x, int n) { x.liquids.air_draws = n; }
void set_extras_flames(WorldExtras& x, bool on) { x.flames_drawn = on; }
void set_extras_mirrors(WorldExtras& x, int mirrors, int clear, bool window) {
  x.liquids.reflections = mirrors == 1;  // off the finished screen, whoever is on it
  x.mirrors = mirrors;
  x.clear = clear;
  x.window = window;
}

void burn_extras(WorldExtras& x, std::span<const gr::Flame> fires) {
  x.mark_fires.assign(fires.begin(), fires.end());
}

void stir_extras(WorldExtras& x, std::span<const gr::LiquidStir> stirs,
                 std::span<const gr::LiquidStir> fell_in, double t_s) {
  x.stirs.assign(stirs.begin(), stirs.end());
  for (const gr::LiquidStir& f : fell_in) {
    const int at = gr::liquid_body_at(x.liquids, f.x, f.y, f.z);
    if (at >= 0 && !x.liquids.bodies[size_t(at)].hidden)
      gr::break_liquid_crust(x.liquids, at, f.x, f.z, f.radius_m, t_s);
  }
}

double extras_level_at(const void* p, const double at[3]) {
  const WorldExtras& x = *static_cast<const WorldExtras*>(p);
  const int i = gr::liquid_body_at(x.liquids, at[0], at[1], at[2], 3);
  return i < 0 ? -1e9 : double(x.liquids.bodies[size_t(i)].staged.info[0]);
}

size_t extras_births(WorldExtras& x, double t_s, std::vector<gr::Particle>& out) {
  const size_t before = out.size();
  // A jump back in time (a replay's seek, a new map's clock) or a first frame throws none: the
  // next frame takes up from here.
  const double t0 = x.sparks_t;
  x.sparks_t = t_s;
  for (const WorldExtras::Splash& sp : x.splashes)
    gr::liquid_splash(x.liquids, sp.body, sp.at, sp.strength, sp.seed, out);
  x.splashes.clear();
  // The acid's own: a crown off each bubble that burst, spits off what it is eating.
  if (x.heard_t == t_s && t_s > t0 && t_s - t0 < 1)
    gr::slime_spatter(x.liquids, t_s - t0, uint32_t(int64_t(t_s * 1000)) * 2654435761u, out);
  const size_t thick = out.size() - before;
  if (t0 < 0 || t_s <= t0 || t_s - t0 > 1) return thick;
  ba::bonfire_sparks(*x.scene, t0, t_s, x.fire_look, out);
  return thick;
}

bool extras_want_room(WorldExtras& x, double t_s) {
  constexpr double kKeptS = 1;  // a glance away does not draw the whole cube again
  if (x.water.quality.screen) return false;
  if (x.water.eye_under < 0 && std::ranges::any_of(x.water.bodies, [](const gr::Water::Slot& s) {
        return s.shown && s.seen;
      }))
    x.room_until = t_s + kKeptS;
  // A clock gone back (another map, a demo sought) lets it go.
  return t_s <= x.room_until && x.room_until - t_s <= kKeptS;
}

void set_extras_probe(ge::gpu::Device& d, WorldExtras& x, const wgpu::TextureView* cube) {
  gr::set_water_probe(d, x.water, cube);
}

bool extras_held_liquid(const WorldExtras& x, const double eye[3], float lit, gr::HeldLiquid& out) {
  const gr::Water::Slot* best = nullptr;
  double best_d = 1.0;  // m: a surface farther under the eye than this is out of the gun's reach
  for (const gr::Water::Slot& s : x.water.bodies) {
    if (s.hidden || eye[1] <= s.floor) continue;
    if (eye[0] < s.staged.box[0] || eye[0] > s.staged.box[2] || eye[2] < s.staged.box[1] ||
        eye[2] > s.staged.box[3])
      continue;
    const double level = s.staged.info[0];
    const double d = level > eye[1] ? 0.0 : eye[1] - level;  // the eye in it: this one
    if (d < best_d) {
      best_d = d;
      best = &s;
    }
  }
  if (best == nullptr) return false;
  out.on = true;
  out.level = best->staged.info[0];
  for (int k = 0; k < 3; ++k) {
    out.c[k] = best->staged.c[k];
    out.kd[k] = best->staged.kd[k];
    out.veil[k] = best->veil[k] * lit;
  }
  return true;
}

bool liquid_round_eye(const WorldExtras& x) { return x.liquids.eye_under >= 0; }

bool mirrors_sky(const WorldExtras& x, bool overhead) {
  return x.water.quality.reflect &&
         std::ranges::any_of(x.water.bodies, [&](const gr::Water::Slot& s) {
           return s.seen && (s.shown || s.from_under) && s.mirror_set >= 0 &&
                  (!overhead || s.draw.open_sky > 0);
         });
}

namespace {

// Whether a pool's or a stream's surface, a liquid's or the view from inside one is drawn.
bool liquid_on_screen(const WorldExtras& x) {
  return x.under.active || x.water.eye_under >= 0 || x.liquids.eye_under >= 0 ||
         x.water.streams.count > 0 ||
         std::ranges::any_of(
             x.water.bodies,
             [](const gr::Water::Slot& s) { return s.seen && (s.shown || s.from_under); }) ||
         std::ranges::any_of(x.liquids.bodies,
                             [](const gr::Liquids::Slot& s) { return s.shown && s.seen; });
}

}  // namespace

void draw_extras_flames(const WorldExtras& x, const ge::gpu::PipelineSet& pipelines,
                        gr::OverPass& over, const wgpu::BindGroup& frame) {
  gr::draw_flames(x.flames, pipelines, over, frame);
}

bool nothing_between(const WorldExtras& x, const ba::BspDraw* over) {
  return !(over && ba::over_drawn(*over)) && !liquid_on_screen(x);
}

bool encode_extras(const WorldExtras& x, const ge::gpu::PipelineSet& pipelines,
                   gr::FrameRecorder& rec, wgpu::CommandEncoder& e, const gr::FrameTargets& targets,
                   const gr::FrameGroup& frame, const ba::BspDraw* over,
                   const WorldModels& models) {
  if (x.bsp) ba::encode_bsp_views(*x.bsp, x.views, pipelines, rec, e);
  encode_mirrored(x, models, pipelines, rec, e);
  const bool flames_later = nothing_between(x, over);
  if (!flames_later) gr::encode_flames(x.flames, pipelines, rec, e, targets, frame);
  if (over) ba::encode_bsp_over(*over, pipelines, rec, e, targets, frame);
  gr::encode_water(x.water, pipelines, rec, e, targets, frame);
  gr::encode_underwater(x.under, pipelines, rec, e, targets, frame);
  gr::encode_liquid(x.liquids, pipelines, rec, e, targets, frame);
  return flames_later;
}

}  // namespace shooters_edge::client
