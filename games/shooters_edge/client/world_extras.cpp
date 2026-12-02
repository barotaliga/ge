// The modern look's extra passes in the window (world_extras.hpp).
//
// ge:summary The window's water, lava, slime, flames and weather passes, each behind its switch
// ge:keywords world-extras water liquids flames weather precip switches create_extras
// ge:skill render shooter classicenhance
#include "shooters_edge/client/world_extras.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "brush/app/bsp_flames.hpp"
#include "brush/app/bsp_liquids.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/survey.hpp"
#include "render/flame.hpp"
#include "render/liquid.hpp"
#include "render/liquid_wade.hpp"
#include "render/precip.hpp"
#include "render/underwater.hpp"
#include "render/water.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "water/float.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace gr = ge::render;

constexpr double kDegree = 3.14159265358979323846 / 180;
// The rms slope of the swell the pools keep from the players in them (rad): low, so a pool no one
// is in lies nearly still, the way a hall's water does.
constexpr double kPoolChop = 0.02;
// A round's ring goes on the water body whose level is within this of where it went in, m.
constexpr double kWaterLevelReachM = 0.5;

struct WorldExtras {
  const ba::Scene* scene = nullptr;
  const ge::classic::Switches* on = nullptr;
  const ba::WeatherCvars* weather = nullptr;
  const shooters_edge::look::Stops* stops = nullptr;
  bool flames_drawn = true;  // r_drawflame
  ba::LiquidRows rows;
  ba::LiquidWorld world;
  gr::Water water;
  gr::Underwater under;              // the view from under the water's level
  double motes = 0;                  // the pool look's own specks, before r_water_specks
  double warp = 0;                   // the pool look's own wobble, before r_waterwarp
  ba::BspViews views;                // the map drawn again for the water: its mirror, the view up
  gr::WaterViews handed;             // what the water was last handed of them
  const ba::BspDraw* bsp = nullptr;  // this frame's (prepare_extras), for the views' pass
  double wind = -1, from = 0;        // the air the waves were last laid under (m/s, rad)
  double pace = ba::kPoolPace;       // the pace the pools were last staged at (r_water_speed)
  uint32_t height = 1;               // the targets' rows
  gr::Liquids liquids;
  gr::LiquidWading wading;  // the players' tracks through the lava and the slime (r_wade)
  std::vector<gr::LiquidWader> waders;  // this frame's
  // The things not players last seen (a ball of lava hurled out of it, a grenade): where, and
  // whether in lava or slime, so one crossing the surface is a plunge (wade_extras).
  struct Thrown {
    int entity = 0;
    sh::Vec3f origin;
    bool in = false;
    bool seen = false;
  };
  std::vector<Thrown> thrown;
  struct Splash {
    int body = 0;
    double at[3] = {0, 0, 0};
    uint32_t seed = 0;
  };
  std::vector<Splash> splashes;  // this frame's, thrown by extras_births
  // The water bodies a round set a ring off on this frame (slot, world index): their rings sent
  // to the draw as the frame is prepared.
  std::vector<std::pair<int, int>> rung;
  std::vector<ba::Kind> liquid_kinds;  // each liquid slot's: kLava or kSlime
  gr::Flames flames;
  std::vector<gr::Flame> fires;
  std::vector<gr::Flame> mark_fires;  // this frame's hot marks' (burn_extras)
  ba::FireLook fire_look;             // this frame's: bonfires or not, the wind
  double sparks_t = -1;               // the time the last sparks were thrown to (< 0: none yet)
  gr::Precip precip;
  ba::WeatherState state;
  ba::WeatherFrame now;
  bool raining = false;               // this frame's weather is on and switched on
  std::vector<gr::LiquidStir> stirs;  // this frame's (stir_extras)
};

void WorldExtrasDeleter::operator()(WorldExtras* x) const { delete x; }

WorldExtrasPtr new_extras(const ba::Scene& scene, const ge::classic::Switches& switches,
                          const ba::WeatherCvars& weather,
                          const shooters_edge::look::Stops& stops) {
  WorldExtrasPtr x(new WorldExtras);
  x->scene = &scene;
  x->on = &switches;
  x->weather = &weather;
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
    x.motes = x.under.look.motes;
    x.warp = x.under.look.warp;
  } else if (part == 1) {
    gr::create_liquid(d, pipelines, x.liquids, frame);
    // A player dropped in the slime sees a few metres round them, not the two centimetres a toxic
    // ooze lets through; in the lava a thick light-red glowing goo, not the opaque melt.
    x.liquids.under_reach = kUnderReach;
  } else if (part == 2) {
    const ba::WeatherCvars& weather = *x.weather;
    gr::create_flames(d, pipelines, x.flames, frame);
    gr::PrecipSettings precip;
    precip.particles = ba::weather_particles(precip, weather.density);
    gr::create_precip(d, pipelines, x.precip, frame, precip);
    // The waves under the weather's wind as far as each pool is open to it (re-laid when it
    // changes).
    x.wind = x.on->wind ? weather.wind : 0;
    x.from = weather.wind_from * kDegree;
    // A deathmatch map's pools are jumped into all game long: never glass, wind or none.
    x.rows.chop = kPoolChop;
    x.world = ba::liquid_world(*x.scene, x.rows, x.wind, x.from);
    ba::add_bsp_liquids(d, x.water, x.liquids, x.world, x.rows);
    ba::create_bsp_views(d, x.views, frame, sky);
    // The liquid slots in the order add_bsp_liquids made them: every body that is not water and
    // whose row is known.
    for (const ba::Kind k : x.world.kinds) {
      if (k == ba::kWater) continue;
      if (gr::find_liquid_look(k == ba::kLava ? x.rows.lava : x.rows.slime))
        x.liquid_kinds.push_back(k);
    }
  }
}

WorldExtrasPtr create_extras(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines,
                             const wgpu::BindGroupLayout& frame, const ba::Scene& scene,
                             const ge::classic::Switches& switches, const ba::WeatherCvars& weather,
                             const shooters_edge::look::Stops& stops, const gr::Sky& sky) {
  WorldExtrasPtr x = new_extras(scene, switches, weather, stops);
  for (int part = 0; part < kExtrasParts; ++part)
    create_extras_part(d, pipelines, frame, sky, *x, part);
  return x;
}

void bind_extras_targets(ge::gpu::Device& d, WorldExtras& x, const gr::FrameTargets& targets) {
  gr::create_water_targets(d, x.water, targets);
  gr::bind_underwater(d, x.under, x.water);
  ba::create_bsp_view_targets(d, x.views, targets.width, targets.height);
  x.handed = {};
  gr::set_water_views(d, x.water, x.handed);
  x.height = targets.height;
  gr::create_liquid_targets(d, x.liquids, targets);
  gr::bind_flame_targets(d, x.flames, targets);
  gr::bind_precip_targets(d, x.precip, targets);
}

void dress_extras(WorldExtras& x, gr::FrameView& view, ba::Options& options, double dt) {
  const ge::classic::Switches& on = *x.on;
  const bool v2 = options.mode == ba::Mode::v2;
  options.portal_lights = options.portal_lights && on.teleports;
  options.bonfires = v2 && on.flames && on.bonfires && x.flames_drawn;
  x.fire_look.bonfires = options.bonfires;
  x.fire_look.pace = options.fire_pace;
  for (double& a : x.fire_look.air) a = 0;
  if (on.wind) ba::wind_air(*x.weather, view.time_s, x.fire_look.air);
  if (!on.lava) options.lava_glow = 0;
  if (!on.slime) options.slime_glow = 0;
  // A liquid switched off is the pack's own warped surface, as the classic draws it.
  options.warped_water = !on.water;
  options.warped_slime = !on.slime;
  options.warped_lava = !on.lava;
  // Under the water (last frame's eye) the room over the surface must be drawn for the view up
  // through it, and a map's visibility is often worked out with the liquids opaque.
  if (v2 && on.water && x.water.eye_under >= 0) options.pvs = false;
  x.raining = v2 && on.weather && x.weather->on;
  if (!x.raining) return;
  x.now = ba::step_weather(*x.weather, x.state, view.eye, view.time_s, 0.2);
  ba::apply_weather(x.now, *x.weather, view, options, on.fog);
  x.now.draw.dt = dt;
  x.now.draw.near_m = view.near_m;
}

// The body the water's views are drawn for this frame: with the eye in the water, the nearest
// surface over it; else the nearest over whose level the eye stands or under whose underside it
// stands (`underside`: a pool hung over open air, seen from the air under it; -1: none drawn, or
// none within reach).
int view_body(const WorldExtras& x, const gr::FrameView& view, int eye_in, bool& underside) {
  underside = false;
  if (eye_in >= 0) {
    // In the water: the surface nearest the eye of those over it, its top's box at its level (in
    // a flooded passage, the pool the eye is swimming toward once it is the nearer surface,
    // whichever the eye is counted in).
    int near = eye_in;
    double near_d = 1e300;
    for (size_t i = 0; i < x.water.bodies.size(); ++i) {
      const gr::Water::Slot& s = x.water.bodies[i];
      if (s.hidden || view.eye[1] >= s.staged.info[0] || view.eye[1] <= s.floor) continue;
      const double dx =
          std::max({s.staged.box[0] - view.eye[0], 0.0, view.eye[0] - s.staged.box[2]});
      const double dz =
          std::max({s.staged.box[1] - view.eye[2], 0.0, view.eye[2] - s.staged.box[3]});
      const double dy = s.staged.info[0] - view.eye[1];
      const double d = dx * dx + dz * dz + dy * dy;
      if (d < near_d) {
        near_d = d;
        near = int(i);
      }
    }
    return near;
  }
  int best = -1;
  double best_d = 60 * 60;  // m^2: past 60 m a pool's reflection is a few pixels
  for (size_t i = 0; i < x.water.bodies.size(); ++i) {
    const gr::Water::Slot& s = x.water.bodies[i];
    if (s.hidden || view.eye[1] <= s.staged.info[0]) continue;
    const double dx = std::max({s.staged.box[0] - view.eye[0], 0.0, view.eye[0] - s.staged.box[2]});
    const double dz = std::max({s.staged.box[1] - view.eye[2], 0.0, view.eye[2] - s.staged.box[3]});
    const double dy = view.eye[1] - s.staged.info[0];
    const double d = dx * dx + dz * dz + dy * dy;
    if (d < best_d) {
      best_d = d;
      best = int(i);
    }
  }
  for (size_t i = 0; i < x.water.bodies.size(); ++i) {
    const gr::Water::Slot& s = x.water.bodies[i];
    if (s.hidden || !s.draw.open_below || view.eye[1] >= s.floor) continue;
    const double dx = std::max({s.staged.box[0] - view.eye[0], 0.0, view.eye[0] - s.staged.box[2]});
    const double dz = std::max({s.staged.box[1] - view.eye[2], 0.0, view.eye[2] - s.staged.box[3]});
    const double dy = s.floor - view.eye[1];
    const double d = dx * dx + dz * dz + dy * dy;
    if (d < best_d) {
      best_d = d;
      best = int(i);
      underside = true;
    }
  }
  return best;
}

void prepare_extras(ge::gpu::Device& d, WorldExtras& x, const ba::BspDraw& bsp,
                    const gr::FrameView& view, const ba::Options& options,
                    const gr::FrameUniforms& uniforms) {
  const ge::classic::Switches& on = *x.on;
  const bool v2 = options.mode == ba::Mode::v2;
  x.bsp = &bsp;
  for (gr::Water::Slot& s : x.water.bodies) s.hidden = !v2 || !on.water;
  for (size_t i = 0; i < x.liquids.bodies.size() && i < x.liquid_kinds.size(); ++i) {
    const bool shown = x.liquid_kinds[i] == ba::kLava ? on.lava : on.slime;
    x.liquids.bodies[i].hidden = !v2 || !shown;
  }
  // The weather's wind changed (sv_wind, sv_wind_dir, r_wind): the waves laid again under it.
  const double wind = on.wind ? x.weather->wind : 0, from = x.weather->wind_from * kDegree;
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
  ba::relay_liquid_amounts(x.liquids, x.rows, options.lava_bright, options.slime_fumes);
  ba::light_rooms(x.water, x.liquids, x.world, x.rows, options.minlight, options.brightness);
  // The caustics and the shafts only where the sun reaches the water (found again as it moves).
  const double sun[3] = {uniforms.sun[0], uniforms.sun[1], uniforms.sun[2]};
  ba::light_pools_by_sun(x.water, x.scene->map, x.world, sun);
  // The eye in the water when the map's leaf there is water: at any depth, in any passage.
  const int eye_in = ba::eye_water_body(x.scene->map, x.world, view.eye);
  // The water's stop: what the surface sums and reads, and whether the map is drawn again for it.
  using shooters_edge::look::Stop;
  const Stop stop = x.stops->water;
  x.water.quality = {.chop = stop >= Stop::medium,
                     .sunlight = stop == Stop::high,
                     .reflect = stop >= Stop::medium,
                     .shore = stop >= Stop::medium};
  const bool planar = v2 && on.water && stop == Stop::high;
  bool underside = false;
  const int body = planar ? view_body(x, view, eye_in, underside) : -1;
  const double top = body >= 0 ? x.water.bodies[size_t(body)].staged.info[0] : 0;
  // From under a pool's underside: the mirror in its floor's plane, the view up from its top.
  const double level = underside ? x.water.bodies[size_t(body)].floor : top;
  const float no_box[4] = {0, 0, 0, 0};
  const float* box = body >= 0 ? x.water.bodies[size_t(body)].staged.box : no_box;
  ba::prepare_bsp_views(d, x.views, uniforms, body, level, body >= 0 && (eye_in >= 0 || underside),
                        box, top);
  const gr::WaterViews handed = ba::water_views(x.views);
  if (handed.body != x.handed.body || handed.below != x.handed.below ||
      handed.has_up != x.handed.has_up || handed.level != x.handed.level) {
    x.handed = handed;
    gr::set_water_views(d, x.water, x.handed);
  }
  gr::set_water_up_view(x.water, handed.up_view_proj);
  for (const auto& [ring_slot, ring_body] : x.rung) {
    // Rings outlive their frame: older ones fade on the water's own clock (Wakes::life).
    if (ring_slot < static_cast<int>(x.water.bodies.size()))
      gr::set_water_wakes(d, x.water, ring_slot, x.world.world.wakes, ring_body);
  }
  x.rung.clear();
  gr::prepare_water(d, x.water, view, eye_in);
  // The specks suspended in the water, as many as r_water_specks keeps (round a swimmer they
  // read as bubbles).
  x.under.look.motes = x.motes * options.water_specks;
  x.under.look.warp = options.water_warp ? x.warp : 0;  // r_waterwarp
  gr::prepare_underwater(d, x.under, x.water, view, x.height);
  x.liquids.shimmer = on.heathaze;
  x.liquids.fumes = on.fumes;
  gr::set_liquid_stirs(x.liquids, x.stirs);
  gr::prepare_liquid(d, x.liquids, view);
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
  const gr::PrecipShelter shelter = ba::bsp_shelter(bsp);
  gr::bind_precip_shelter(d, x.precip, x.raining ? &shelter : nullptr);
  gr::PrecipFrame fall;  // nothing falls: the passes keep their rows, empty
  if (x.raining && x.weather->draw) fall = x.now.draw;
  fall.near_m = view.near_m;
  gr::prepare_precip(d, x.precip, fall);
}

void wade_extras(WorldExtras& x, std::span<const Placed> models, const Placed* self, double t_s) {
  // A player's feet under his origin (units); the liquids are the map's cells, either family's.
  using ge::brush::Cell;
  constexpr float kFeetUnits = -24;
  constexpr double kPlayerHeightM = 1.4;
  x.waders.clear();
  auto add = [&](const Placed& p) {
    // In it when the point a few units over his feet is lava or slime.
    const float probe[3] = {p.origin.x, p.origin.y, p.origin.z + kFeetUnits + 6};
    const Cell c = ge::brush::cell_at(x.scene->map, probe);
    if (c != Cell::slime && c != Cell::lava) return;
    const ge::camera::Vec3 feet = engine_point({p.origin.x, p.origin.y, p.origin.z + kFeetUnits});
    x.waders.push_back({p.entity, {feet.x, feet.y, feet.z}, kPlayerHeightM});
  };
  const bool on = x.on->wade && (x.on->lava || x.on->slime);
  for (const Placed& p : models)
    if (p.entity > 0 && p.entity <= ge::shooter::kMaxClients) add(p);
  if (self != nullptr) add(*self);
  // A thing crossing the surface (a ball of lava hurled out of it on a map's fire spout, falling
  // back): out of the liquid it heaves it, into it it punches a crater and splashes. Crossed
  // between the frame before and this one at the height where the line between them meets the
  // contents' change, found by halving it.
  constexpr float kThrownJumpUnits = 128;  // moved further in a frame: another thing in that slot
  // A ball hurled out of the lava heaves it half again a wader's stride; one coming down hits it
  // two and a half times as hard.
  constexpr double kOutStrength = 1.5, kDownStrength = 2.5;
  x.splashes.clear();
  for (auto& k : x.thrown) k.seen = false;
  auto liquid = [&](sh::Vec3f q) {
    const float pt[3] = {q.x, q.y, q.z};
    const Cell c = ge::brush::cell_at(x.scene->map, pt);
    return c == Cell::slime || c == Cell::lava;
  };
  for (const Placed& p : models) {
    if (p.entity <= ge::shooter::kMaxClients || p.modelindex <= 0) continue;
    const bool in = liquid(p.origin);
    auto k = std::find_if(x.thrown.begin(), x.thrown.end(),
                          [&](const WorldExtras::Thrown& h) { return h.entity == p.entity; });
    if (k == x.thrown.end()) {
      x.thrown.push_back({p.entity, p.origin, in, true});
      continue;
    }
    k->seen = true;
    const sh::Vec3f a = k->origin, b = p.origin;
    const bool was = k->in;
    k->origin = b;
    k->in = in;
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    if (was == in || !on || dx * dx + dy * dy + dz * dz > kThrownJumpUnits * kThrownJumpUnits)
      continue;
    float lo = 0, hi = 1;  // `was` at lo, `in` at hi
    for (int i = 0; i < 8; ++i) {
      const float m = 0.5f * (lo + hi);
      (liquid({a.x + m * dx, a.y + m * dy, a.z + m * dz}) == was ? lo : hi) = m;
    }
    const float f = 0.5f * (lo + hi);
    const ge::camera::Vec3 at = engine_point({a.x + f * dx, a.y + f * dy, a.z + f * dz});
    const int body = gr::plunge_liquid(x.liquids, x.wading, at.x, at.y, at.z, t_s, was,
                                       was ? kOutStrength : kDownStrength);
    if (body >= 0 && !was)
      x.splashes.push_back(
          {body, {at.x, at.y, at.z}, uint32_t(p.entity) * 2654435761u ^ uint32_t(t_s * 1000)});
  }
  std::erase_if(x.thrown, [](const WorldExtras::Thrown& h) { return !h.seen; });
  gr::wade_liquids(x.liquids, x.wading, x.waders, t_s, on);
}

void shot_extras(WorldExtras& x, std::span<const LiquidHit> hits, double t_s) {
  // A round is a small, fast body: a crater in lava and slime; on water a ring the size of a
  // pellet's splash that dies within a few seconds, so it ripples the water round it and eases
  // out long before it reaches across a pool (water/wake.hpp: the ring's own life).
  constexpr double kRingM = 0.06, kRingSpeed = 6, kRingStrength = 1, kRingLifeS = 2.5,
                   kCraterStrength = 0.6;
  // How far round the hit a pool's other bodies take its ring (a map's pool is often several
  // bodies side by side, its surface one level), m; and how near their levels lie to be one.
  constexpr double kRingReachM = 4, kSameLevelM = 0.05;
  for (const LiquidHit& h : hits) {
    if (h.lava || h.slime) {
      const bool shown = h.lava ? x.on->lava : x.on->slime;
      if (!shown) continue;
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
    // The ring on that body and on every body of the same surface within its reach (the world's
    // index for its rings, the slot for its draw), so it runs on across the pool's seams.
    const double level = x.world.world.bodies[size_t(best)].level;
    const ge::water::Splash sp{
        .x = h.at[0], .y = h.at[1], .z = h.at[2], .speed = kRingSpeed, .size = kRingM};
    int slot = 0;
    for (size_t i = 0; i < x.world.world.bodies.size() && slot < gr::kWaterBodies; ++i) {
      if (x.world.kinds[i] != ba::kWater) continue;
      const ge::water::Body& b = x.world.world.bodies[i];
      const bool near = h.at[0] >= b.box[0] - kRingReachM && h.at[0] <= b.box[2] + kRingReachM &&
                        h.at[2] >= b.box[1] - kRingReachM && h.at[2] <= b.box[3] + kRingReachM;
      if (near && std::abs(b.level - level) <= kSameLevelM) {
        ge::water::splash_ring(x.world.world.wakes, int(i), sp, t_s, kRingStrength, kRingLifeS);
        x.rung.push_back({slot, int(i)});
      }
      ++slot;
    }
  }
}

void set_extras_air_draws(WorldExtras& x, int n) { x.liquids.air_draws = n; }
void set_extras_flames(WorldExtras& x, bool on) { x.flames_drawn = on; }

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

void extras_births(WorldExtras& x, double t_s, std::vector<gr::Particle>& out) {
  // A jump back in time (a replay's seek, a new map's clock) or a first frame throws none: the
  // next frame takes up from here.
  const double t0 = x.sparks_t;
  x.sparks_t = t_s;
  for (const WorldExtras::Splash& sp : x.splashes)
    gr::liquid_splash(x.liquids, sp.body, sp.at, 1, sp.seed, out);
  x.splashes.clear();
  if (t0 < 0 || t_s <= t0 || t_s - t0 > 1) return;
  ba::bonfire_sparks(*x.scene, t0, t_s, x.fire_look, out);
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

void encode_extras_sim(const WorldExtras& x, const ge::gpu::PipelineSet& pipelines,
                       gr::FrameRecorder& rec, wgpu::CommandEncoder& e) {
  gr::encode_precip_sim(x.precip, pipelines, rec, e);
}

void encode_extras(const WorldExtras& x, const ge::gpu::PipelineSet& pipelines,
                   gr::FrameRecorder& rec, wgpu::CommandEncoder& e, const gr::FrameTargets& targets,
                   const gr::FrameGroup& frame) {
  if (x.bsp) ba::encode_bsp_views(*x.bsp, x.views, pipelines, rec, e);
  gr::encode_flames(x.flames, pipelines, rec, e, targets, frame);
  gr::encode_water(x.water, pipelines, rec, e, targets, frame);
  gr::encode_underwater(x.under, pipelines, rec, e, targets, frame);
  gr::encode_liquid(x.liquids, pipelines, rec, e, targets, frame);
  gr::encode_precip(x.precip, pipelines, rec, e, targets, frame);
}

}  // namespace shooters_edge::client
