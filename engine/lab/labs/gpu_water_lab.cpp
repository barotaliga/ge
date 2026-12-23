// LAB `gpu-water`: THE WATER'S SURFACE DRAWN (render/water.hpp), on the software adapter, over
// two scenes: a lake in a bowl of hills (its shore shelving from the sand to 25 m) and a sea off
// a beach. Named views: the calm lake and the same lake in a fresh wind; the lake in a light and a
// heavy rain (its drops' rings); the lake at night in the rain under a street lamp, the spray
// off its post lit (render/lights.hpp), the lamp off and on; the sea under a light
// air, a fresh breeze and a gale; the sea at sunset into the sun's path; the shallows from above
// in six looks (the colour from what is in the water, water/optics.hpp); the gale's whitecaps
// and a whitecap's trail, the surf on the beach and its wet sand by day and under a full moon
// (render/water.hpp's `foam_of`); and a slow fly-out
// over the sea, every distance's band in one strip; the surface's pass timed with each of its dear
// parts off (`--cost=1`: `cost.<part>`). It holds the GPU's crest to the
// simulation's (the depth read back looking straight down against `surface_at` with the same
// waves kept) and the detail band's slope variance to the spectrum's, and fails on a GPU error,
// a pipeline made after the load, or a view with no water in it.
//
// ge:summary Lab: the water's surface drawn: lake, sea by wind, sunset, looks, the fly-out
// ge:keywords lab gpu water surface lake sea sunset glitter fresnel refraction looks fly-out
// ge:keywords crest detail-waves picture software-adapter rain rain-rings street-lamp night
// ge:keywords lamp-glitter whitecaps foam-trail surf wet-band moonlit-surf
// ge:skill render water labs
// ge:test tests/render_water_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "core/heightfield.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/cloud_stack.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/frame.hpp"
#include "render/lights.hpp"
#include "render/night.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/terrain.hpp"
#include "render/water.hpp"
#include "render/water_stream.hpp"
#include "water/float.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"
#include "wind/precip.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace gw = ge::water;
namespace lm = ge::core::libm;
using ge::lab::water_scene::draw;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::make_scene;
using ge::lab::water_scene::paste;
using ge::lab::water_scene::placeholders;
using ge::lab::water_scene::Scene;
using ge::lab::water_scene::view_at;
using gl::Det;
constexpr double kPi = 3.14159265358979323846;

// THE LAKE: a bowl 1 km across, its surface at 100 m, 25 m deep in the middle and the shore at
// 320 m from it; the hills rising beyond.
constexpr double kLakeLevel = 100, kLakeX = 512, kLakeZ = 512;
float lake_ground(double x, double z) {
  const double dx = x - kLakeX, dz = z - kLakeZ, r = std::sqrt(dx * dx + dz * dz);
  const double bowl = 75 + 25 * (r / 320) * (r / 320);
  return static_cast<float>(bowl + 2.5 * lm::sin(x / 37) * lm::cos(z / 53));
}
// THE SEA: the sea floor 40 m down, rising to a beach from z = 7600 m (the field is 8 km
// across, so the copies the terrain mirrors past its edge lie beyond the clipmap's reach).
constexpr double kBeach = 7600;
float sea_ground(double x, double z) {
  const double rise = z < kBeach ? -40 : -40 + (z - kBeach) * 0.12;
  return static_cast<float>(rise + 1.5 * lm::sin(x / 29) * lm::cos(z / 41));
}

// THE FALLS: a river down a valley onto a 12 m cliff at z = 300 m and into a pool at its foot,
// the valley's sides rising 6 m either side; the field 512 m across.
constexpr double kRiverX = 256, kCliff = 300, kTop = 130, kFoot = 118;
double falls_height(double x, double z) {
  const double across = (x - kRiverX) / 6;
  const double carve = lm::exp(-across * across);
  const double side = (x - kRiverX) / 60;
  const double valley = 6 * (1 - lm::exp(-side * side)) + 0.6 * lm::sin(z / 23) * lm::cos(x / 31);
  const double top = kTop + 0.02 * (kCliff - z) - 2.4 * carve;
  const double dz = z - (kCliff + 9), dx = x - kRiverX;
  const double pool = lm::exp(-(dx * dx + dz * dz) / 120);
  const double foot = kFoot - 0.01 * (z - kCliff) - 1.6 * carve - 3.5 * pool;
  const double u = std::clamp((z - (kCliff - 0.5)) / 1.5, 0.0, 1.0);
  return valley + top + (foot - top) * u * u * (3 - 2 * u);
}
float falls_ground(double x, double z) { return static_cast<float>(falls_height(x, z)); }
double falls_bed(const void*, double x, double z) { return falls_height(x, z); }

// A lake world under `wind` m/s from the west, in `look`.
gw::World lake_world(double wind, const std::string& look) {
  ge::wind::Field field;
  field.mean = wind;
  field.from = 1.5 * kPi;
  gw::World world(field);
  std::vector<gw::Point> shore;
  for (int i = 0; i < 48; ++i) {
    const double a = 2 * kPi * i / 48;
    shore.push_back({kLakeX + 330 * lm::cos(a), kLakeZ + 330 * lm::sin(a)});
  }
  gw::add_lake(world, shore, kLakeLevel, {.look = look}, {}, 25);
  return world;
}

gw::World sea_world(double wind, const std::string& look) {
  ge::wind::Field field;
  field.mean = wind;
  field.from = 0.0;  // from the north: onshore, the waves running toward the beach
  gw::World world(field);
  gw::add_ocean(world, 0, {.look = look, .density = 1025});
  return world;
}

// The share of a picture's pixels that differ from another's by more than a few levels.
double changed(const gl::Picture& a, const gl::Picture& b) {
  size_t n = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4) {
    int dmax = 0;
    for (size_t c = 0; c < 3; ++c)
      dmax = std::max(dmax, std::abs(int{a.rgba[i + c]} - int{b.rgba[i + c]}));
    n += dmax > 6;
  }
  return static_cast<double>(n) * 4 / static_cast<double>(a.rgba.size());
}

// The height the GPU's vertex keeps: the components at least `shortest` m long, faded in to
// twice that (water.wgsl's `height_at`).
double kept_height(const gw::Waves& waves, double x, double z, double t, double shortest) {
  double h = 0;
  for (int i = 0; i < waves.count; ++i) {
    const gw::Component& c = waves.c[i];
    const double len = 2 * kPi / c.k;
    double keep = std::clamp((len - shortest) / shortest, 0.0, 1.0);
    keep = keep * keep * (3 - 2 * keep);
    if (keep <= 0) continue;
    const double phi = c.kx * x + c.kz * z - c.w * t + std::fmod(c.phase, 2 * kPi);
    h += keep * (c.a * lm::sin(phi) - 0.5 * c.k * c.a * c.a * lm::cos(2 * phi));
  }
  return h;
}

bool checked(gl::Lab& lab, int errors, int late) {
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0 || late != 0) {
    lab.fail(std::to_string(errors) + " GPU errors, " + std::to_string(late) +
                 " pipelines after the load",
             "Read the gpu: lines above; add any pipeline to create_water's manifest "
             "(engine/render/water.cpp). Skill: render.");
    return false;
  }
  return true;
}

void detail(gl::Lab& lab) {
  gl::LabTable table{"The detail band past the simulation's waves",
                     {"wind m/s", "sim Hs m", "detail mss", "tail mss", "detail shortest m"},
                     {}};
  for (const double wind : {3.0, 10.0, 20.0}) {
    const gw::World world = sea_world(wind, "adriatic");
    const gw::Body& b = world.bodies[0];
    const gr::WaterDetail dt = gr::detail_waves(b.waves, gr::kWaterDetailWaves, 7);
    const double shortest = dt.waves.empty() ? 0 : 2 * kPi / dt.waves.back().k;
    table.rows.push_back({fixed(wind, 0), fixed(b.waves.sea.hs, 2), fixed(dt.mss, 4),
                          fixed(dt.tail_mss, 4), fixed(shortest, 3)});
    lab.metric("detail.mss." + fixed(wind, 0), dt.mss, "");
    lab.metric("detail.tail." + fixed(wind, 0), dt.tail_mss, "");
  }
  lab.table(table);
}

void run(gl::Lab& lab) {
  detail(lab);
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  auto device = ge::gpu::create_device({.label = "gpu-water", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(
        lab, {"lake-calm",  "lake-fresh", "lake-clouds",    "wake",       "wake-high", "rings",
              "rain-light", "rain-heavy", "lamp-night-off", "lamp-night", "looks",     "sea-light",
              "sea-fresh",  "sea-gale",   "whitecaps",      "foam-trail", "surf",      "surf-night",
              "sunset",     "fly-out",    "river",          "waterfall"},
        w, h);
    return;
  }
  std::vector<std::unique_ptr<ge::gpu::Device>> devices;
  devices.push_back(std::move(device));
  const auto fresh = [&]() -> ge::gpu::Device& {
    devices.push_back(ge::gpu::create_device({.label = "gpu-water", .validation = 1}));
    return *devices.back();
  };
  ge::gpu::Device& d = *devices.front();

  // THE LAKE.
  Scene lake;
  lake.with_clouds = lab.wants("lake-clouds");
  if (!make_scene(d, lake, lake_ground, kLakeLevel, 4, w, h)) {
    lab.fail("the water's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  const gr::FrameView shore =
      view_at(kLakeX - 262, kLakeLevel + 3, kLakeZ - 125, 1.0, -0.07, 0.6, 2.2, 3.0);
  struct Case {
    std::string id, title, caption, look_for;
    double wind;
  };
  for (const Case& c : std::vector<Case>{
           {"lake-calm", "A LAKE IN A LIGHT AIR",
            "A lake 650 m across in a bowl of hills under a wind of 1.5 m/s from the west, seen "
            "from 3 m over its surface just off the shore; the sun 34 degrees up behind the "
            "camera's right.",
            "the sky mirrored in the far water, the near water seen into (the sandy bed under "
            "the shallows), the shore where the ground leaves the water with no hard edge",
            1.5},
           {"lake-fresh", "THE SAME LAKE IN A FRESH WIND",
            "The same view under 10 m/s from the west: the sea the wind grows over the lake's "
            "fetch, its waves the simulation's components.",
            "short choppy waves across the whole lake, the reflection broken up, darker water "
            "where the waves' faces turn from the sky",
            10.0}}) {
    if (!lab.wants(c.id)) continue;
    gw::World world = lake_world(c.wind, "nordic-clear");
    if (lake.water.bodies.empty()) {
      gr::add_water_body(d, lake.water, world.bodies[0]);
    } else {
      gr::set_water_body(d, lake.water, 0, world.bodies[0]);
    }
    const gl::Picture pic = draw(d, lake, shore);
    const gl::Picture dry = draw(d, lake, shore, false);
    const double share = changed(pic, dry);
    lab.metric(c.id + ".water-share", share, "", Det::measured);
    if (share < 0.05) {
      lab.fail("the " + c.id + " view shows no water (" + fixed(share * 100, 1) + "% changed)",
               "Check prepare_water's levels and the body's box (engine/render/water.cpp). "
               "Skill: render.");
    }
    lab.shot({c.id, c.title, c.caption, c.look_for, {{"wind", fixed(c.wind, 1) + " m/s"}}}, pic,
             Det::measured);
  }

  // THE CLOUD MIRRORED: the calm lake under towering heaps, the eye level over it.
  if (lab.wants("lake-clouds")) {
    gw::World world = lake_world(0.6, "nordic-clear");
    if (lake.water.bodies.empty()) {
      gr::add_water_body(d, lake.water, world.bodies[0]);
    } else {
      gr::set_water_body(d, lake.water, 0, world.bodies[0]);
    }
    gr::FrameView v = view_at(kLakeX - 262, kLakeLevel + 3, kLakeZ - 125, 1.0, 0.0, 0.6, 2.2, 3.0);
    gl::lay_clouds("congestus+cirrus", -1, 600, v);
    lake.mirror_clouds = lab.arg_bool("mirror-clouds");
    lab.shot({"lake-clouds",
              "THE CLOUDS IN THE LAKE",
              "The lake under an air of 0.6 m/s and a sky of towering heaps with ice above them, "
              "the eye 3 m over the water and level.",
              "every cloud over the hills upside down in the far water, as bright as the sky it "
              "hides, pulled out into streaks where the water moves",
              {{"wind", "0.6 m/s"}, {"clouds", "congestus+cirrus"}}},
             draw(d, lake, v), Det::measured);
  }

  // THE COST: the surface's pass ("water") timed in the fresh wind from 4 m up looking down at the
  // shallows, the water filling the picture, with each of its dear parts off in turn (the
  // quality's switches: the sun under it, the chop, the reflection, the shore's band), the median
  // of a few frames each. On a tiled GPU a pass's stamps may hold its neighbours' work, so what
  // each part takes off is the reading, not the pass's whole.
  if (lab.arg("cost") == "1") {
    gw::World world = lake_world(10.0, "nordic-clear");
    if (lake.water.bodies.empty()) {
      gr::add_water_body(d, lake.water, world.bodies[0]);
    } else {
      gr::set_water_body(d, lake.water, 0, world.bodies[0]);
    }
    const gr::FrameView v =
        view_at(kLakeX - 250, kLakeLevel + 4, kLakeZ - 118, 1.0, -0.45, 0.6, 2.2, 3.0);
    const auto water_ms = [&]() {
      std::vector<double> ms;
      for (int k = 0; k < 9; ++k) {
        draw(d, lake, v);
        lake.rec.wait(d);
        if (k < 2) continue;
        for (int i = 0; i < lake.rec.stats.count; ++i)
          if (lake.rec.stats.passes[size_t(i)].name == "water")
            ms.push_back(lake.rec.stats.passes[size_t(i)].gpu_ms);
      }
      std::sort(ms.begin(), ms.end());
      return ms.empty() || std::isnan(ms[ms.size() / 2]) ? std::nan("") : ms[ms.size() / 2];
    };
    struct Part {
      const char* id;
      void (*off)(gr::WaterQuality&);
    };
    static const Part kParts[] = {
        {"all", [](gr::WaterQuality&) {}},
        {"no-sun-under", [](gr::WaterQuality& q) { q.sunlight = false; }},
        {"no-chop", [](gr::WaterQuality& q) { q.chop = false; }},
        {"no-reflection", [](gr::WaterQuality& q) { q.reflect = false; }},
        {"no-shore", [](gr::WaterQuality& q) { q.shore = false; }},
    };
    std::string line = "water from 4 m up in a fresh wind (ms, median):";
    for (const Part& part : kParts) {
      lake.water.quality = {};
      part.off(lake.water.quality);
      const double ms = water_ms();
      if (std::isnan(ms)) {
        line = "water: this GPU has no timestamp queries: nothing timed";
        break;
      }
      lab.metric(std::string("cost.") + part.id, ms, "ms", Det::measured);
      line.append(" ").append(part.id).append(" ").append(fixed(ms, 2));
    }
    lake.water.quality = {};
    lab.note(line);
  }

  // THE WAKE: a 5 m boat across the calm lake at 5 m/s for 40 s, its rings summed as the
  // simulation sums them (water/wake.hpp); then crates dropped by the shore, their rings.
  if (lake.water.bodies.empty()) {
    gr::add_water_body(d, lake.water, lake_world(1.5, "nordic-clear").bodies[0]);
  }
  if (lab.wants("wake") || lab.wants("wake-high")) {
    gw::World world = lake_world(1.5, "nordic-clear");
    gw::Trail trail;
    const double x0 = kLakeX - 220, speed = 5;
    double t = 0;
    for (int i = 0; i <= 40 * 120; ++i) {
      t = i / 120.0;
      gw::wake_trail(world.wakes, trail, 0, x0 + speed * t, kLakeZ, speed, 0, 5, 2, 0.4, t);
    }
    gr::set_water_body(d, lake.water, 0, world.bodies[0]);
    gr::set_water_wakes(d, lake.water, 0, world.wakes, 0);
    const double bx = x0 + speed * t;
    const gr::FrameView behind =
        view_at(bx - 70, kLakeLevel + 7, kLakeZ - 12, 1.45, -0.12, 0.3, 1.3, t);
    if (lab.wants("wake")) {
      lab.shot(
          {"wake",
           "A BOAT'S WAKE ON THE CALM LAKE",
           "A 5 m boat across the lake at 5 m/s under a light air after 40 s, seen from 7 m up "
           "70 m behind it, looking along its track into a sun 17 degrees up: the rings it "
           "set off along its track summed into its wake.",
           "the arms spreading from the boat, short diverging crests along each breaking the "
           "calm mirror and catching the sun's glitter; the transverse waves across the "
           "track between them; the water outside the arms still",
           {{"speed", "5 m/s"}, {"wind", "1.5 m/s"}}},
          draw(d, lake, behind), Det::measured);
    }
    const gr::FrameView high =
        view_at(bx - 55, kLakeLevel + 12, kLakeZ - 30, 1.0, -0.22, 0.35, 2.6, t);
    if (lab.wants("wake-high")) {
      lab.shot({"wake-high",
                "THE WAKE FROM THE SIDE",
                "The same boat's wake from 12 m up, 55 m behind and to one side of it, the sun "
                "low on the right.",
                "the V of the wake opening behind the boat: short diverging crests feathered "
                "outward along each arm, the transverse waves curving across the track between "
                "them, still water outside",
                {{"speed", "5 m/s"}, {"wind", "1.5 m/s"}}},
               draw(d, lake, high), Det::measured);
    }
    gr::set_water_wakes(d, lake.water, 0, gw::Wakes{}, 0);
  }
  if (lab.wants("rings")) {
    gw::World drops = lake_world(0.5, "nordic-clear");
    const double sx = kLakeX - 240, sz = kLakeZ - 110;
    const double when[3] = {1.5, 3.5, 6.0};
    for (int i = 0; i < 3; ++i) {
      const gw::Splash crate{
          .x = sx + 12.0 * i, .y = kLakeLevel, .z = sz + 9.0 * (i % 2), .speed = 7, .size = 0.6};
      gw::splash_ring(drops.wakes, 0, crate, 8.0 - when[i]);
    }
    // A fourth crate going in a quarter of a second before: its ring just set off, its spray
    // in the air.
    const gw::Splash last{.x = sx - 10, .y = kLakeLevel, .z = sz - 8, .speed = 7, .size = 0.6};
    gw::splash_ring(drops.wakes, 0, last, 7.75);
    ge::core::Rng splash_rng = ge::core::make_rng(7);
    std::vector<gr::Particle> spray;
    gr::splash_spray(last, splash_rng, spray);
    for (int i = 0; i < 8; ++i) {
      fly(d, lake, spray, 1.0 / 32);
      spray.clear();
    }
    gr::set_water_body(d, lake.water, 0, drops.bodies[0]);
    gr::set_water_wakes(d, lake.water, 0, drops.wakes, 0);
    const gr::FrameView near = view_at(sx - 22, kLakeLevel + 7, sz - 18, 0.9, -0.3, 0.6, 2.2, 8.0);
    lab.shot({"rings",
              "CRATES DROPPED IN",
              "Crates dropped into the still lake 6, 3.5, 1.5 and a quarter of a second ago, "
              "seen from 7 m up: each splash one ring (water/float.hpp's splash_ring), its waves "
              "lengthening outward and its front running on at their group speed; the newest "
              "one's spray in the air (render/water_stream.hpp's splash_spray).",
              "rings of three sizes, the oldest the widest with the longest waves outside and "
              "short ones within; the mirror ringed, not noise; a crown of white drops over "
              "the newest splash",
              {{"wind", "0.5 m/s"}}},
             draw(d, lake, near), Det::measured);
    gr::set_water_wakes(d, lake.water, 0, gw::Wakes{}, 0);
    gr::clear_particles(d, lake.particles);
  }

  // THE RAIN on the calm lake: its drops' rings (water.wgsl's `rain_rings`), from a jetty 1.5 m
  // over the water, looking down at it from two metres out to the far shore, under an overcast.
  // A ring's crests are centimetres, so a narrow picture keeps only the nearest: each view fails
  // under its own share of the picture changed (the smoke's 256 px keeps a few light rings).
  if (lab.wants("rain-light") || lab.wants("rain-heavy")) {
    gw::World world = lake_world(0.5, "nordic-clear");
    gr::set_water_body(d, lake.water, 0, world.bodies[0]);
    gr::FrameView jetty =
        view_at(kLakeX - 290, kLakeLevel + 1.5, kLakeZ - 40, 1.2, -0.5, 0.5, 2.4, 12.0);
    jetty.weather.cover = 0.9;
    jetty.weather.sun_pass = 0.25;
    jetty.weather.deck_light = 0.7;
    const gl::Picture dry = draw(d, lake, jetty);
    for (const auto& [id, rate, least, title, look] :
         {std::tuple{"rain-light", 2.5, 0.001, "A LIGHT RAIN ON THE LAKE",
                     "rings scattered over the near water, each a few crests running out from "
                     "where a drop went in, the mirror between them still; farther off the "
                     "reflection only a little dulled"},
          std::tuple{"rain-heavy", 25.0, 0.02, "A HEAVY RAIN ON THE LAKE",
                     "the near water crowded with rings over one another, the reflection broken "
                     "up into a grey sheen; far off the lake a dull, even grey"}}) {
      if (!lab.wants(id)) continue;
      gr::FrameView v = jetty;
      v.weather.rain = rate;
      const gl::Picture pic = draw(d, lake, v);
      const double share = changed(pic, dry);
      lab.metric(std::string(id) + ".drops", ge::wind::drops_per_m2s(rate, 2.0), "/m2/s",
                 Det::measured);
      lab.metric(std::string(id) + ".ringed-share", share, "", Det::measured);
      if (share < least) {
        lab.fail(std::string("the ") + id + " view shows no rings (" + fixed(share * 100, 1) +
                     "% changed by the rain)",
                 "Check the frame's mist.z (render/frame.cpp) and rain_rings "
                 "(engine/render/water.wgsl). Skill: render.");
      }
      lab.shot({id,
                title,
                "The calm lake from a jetty 1.5 m over the water, looking down at it from two "
                "metres out to the far shore under an overcast, the rain at " +
                    fixed(rate, 1) + " mm/h: " + fixed(ge::wind::drops_per_m2s(rate, 2.0), 0) +
                    " drops of 2 mm and more a square metre a second, each setting off a "
                    "ring that runs out at 0.25 m/s for about a second.",
                look,
                {{"rain", fixed(rate, 1) + " mm/h"}, {"wind", "0.5 m/s"}}},
               pic, Det::measured);
    }
  }

  // THE LAMP AT NIGHT (render/lights.hpp on the water, the spray and the rain's rings): the calm
  // lake from the jetty on a moonless night in a light rain, a street lamp on a post at the
  // water's edge 6 m up throwing its cone onto the water, and the spray a wave throws off the
  // post's foot flown 1.5 s; drawn with the lamp off and on.
  if (lab.wants("lamp-night-off") || lab.wants("lamp-night")) {
    gw::World world = lake_world(0.5, "nordic-clear");
    gr::set_water_body(d, lake.water, 0, world.bodies[0]);
    gr::FrameView night =
        view_at(kLakeX - 290, kLakeLevel + 1.5, kLakeZ - 40, 1.2, -0.25, -0.35, 2.4, 12.0);
    gr::Moon none{-0.8, 1.0, 0.0, 384400};
    gr::set_night(night, none, 46, 120);
    night.weather.rain = 2.5;
    // The post 9 m ahead of the eye and 3 m to its left, the lamp over the water before it.
    const double ax = lm::sin(1.2), az = lm::cos(1.2);
    const double px = night.eye[0] + 9 * ax - 3 * az, pz = night.eye[2] + 9 * az + 3 * ax;
    gr::LocalLight lamp;
    lamp.position[0] = px + 0.8 * ax;
    lamp.position[1] = kLakeLevel + 6;
    lamp.position[2] = pz + 0.8 * az;
    lamp.direction[0] = static_cast<float>(0.26 * ax);
    lamp.direction[1] = -0.97f;
    lamp.direction[2] = static_cast<float>(0.26 * az);
    lamp.colour[0] = 1.0f;
    lamp.colour[1] = 0.86f;
    lamp.colour[2] = 0.66f;
    lamp.candela = 1000;
    lamp.inner_deg = 40;
    lamp.outer_deg = 72;
    lamp.range_m = 30;
    lamp.radius_m = 0.15f;
    ge::core::Rng rng = ge::core::make_rng(39);
    gr::clear_particles(d, lake.particles);
    std::vector<gr::Particle> births;
    for (int i = 0; i < 45; ++i) {
      births.clear();
      for (int k = 0; k < 24; ++k) {
        const double a = 6.2831853 * ge::core::next(rng), up = 2 + 3 * ge::core::next(rng),
                     out = 0.5 + ge::core::next(rng);
        gr::Particle q{};
        q.p[0] = static_cast<float>(px + 0.3 * lm::cos(a));
        q.p[1] = static_cast<float>(kLakeLevel + 0.1);
        q.p[2] = static_cast<float>(pz + 0.3 * lm::sin(a));
        q.v[0] = static_cast<float>(out * lm::cos(a));
        q.v[1] = static_cast<float>(up);
        q.v[2] = static_cast<float>(out * lm::sin(a));
        q.life = static_cast<float>(1.0 + 0.6 * ge::core::next(rng));
        q.size = 0.03f;
        q.drag = 0.6f;
        q.fall = 1;
        q.streak = 0.02f;
        q.albedo = 0.8f;
        q.opacity = 0.7f;
        births.push_back(q);
      }
      fly(d, lake, births, 1.0 / 30);
    }
    // The eye adapted to a fiftieth of the lamp's light on the water under it (the dark lake round
    // it holds the eye lower), as a game's would be, the same with the lamp off so the two compare.
    const double under[3] = {lamp.position[0] + 3 * ax, kLakeLevel, lamp.position[2] + 3 * az};
    night.lamp_lux = 0.02 * gr::lamp_lux_at(std::span(&lamp, 1), under, night.time_s);
    lab.metric("lamp-night.eye-lux", night.lamp_lux, "lx", Det::measured);
    lake.lamps.clear();
    const gl::Picture off = draw(d, lake, night);
    lake.lamps.push_back(lamp);
    const gl::Picture on = draw(d, lake, night);
    lake.lamps.clear();
    gr::clear_particles(d, lake.particles);
    const double share = changed(on, off);
    lab.metric("lamp-night.lit-share", share, "", Det::measured);
    if (share < 0.01) {
      lab.fail(
          "the street lamp lights none of the night lake (" + fixed(share * 100, 1) + "% changed)",
          "Check water_light.wgsl's lamps, particles.wgsl's lamps_through and that "
          "water_scene's frame_group binds Lights::buffer. Skill: render.");
    }
    const std::string caption =
        "The calm lake from the jetty on a moonless night in a light rain (2.5 mm/h), a street "
        "lamp of 1000 cd 6 m up on a post at the water's edge, its cone tipped out over the "
        "water; spray thrown off the post's foot flown 1.5 s; the eye adapted to the lamp's light "
        "on the water.";
    lab.shot({"lamp-night-off",
              "THE LAKE AT NIGHT, THE LAMP OFF",
              caption,
              "the lake nearly black, the rain's rings and the spray unseen",
              {}},
             off, Det::measured);
    lab.shot({"lamp-night",
              "THE LAKE AT NIGHT UNDER A STREET LAMP",
              caption,
              "the lamp's glitter a broken road of warm light down the water toward the camera, "
              "the rain's rings catching it, the shallows under the cone seen into, the spray "
              "lit against the dark",
              {{"lamp", "1000 cd"}, {"rain", "2.5 mm/h"}}},
             on, Det::measured);
  }

  // THE LOOKS: the shallows from above, a sandy shelf from 0 to 6 m deep.
  if (lab.wants("looks")) {
    const int tw = static_cast<int>(w / 2), th = static_cast<int>(h / 2);
    Scene small;
    ge::gpu::Device& ds = fresh();
    make_scene(ds, small, lake_ground, kLakeLevel, 4, static_cast<uint32_t>(tw),
               static_cast<uint32_t>(th));
    const std::vector<std::string> looks = {"nordic-brown", "nordic-clear",      "baltic",
                                            "adriatic",     "tropical-shallows", "glacial",
                                            "algal-pond",   "muddy-river",       "lava"};
    gl::Picture sheet = gl::create_picture(3 * tw + 40, 3 * (th + 14) + 10, {250, 250, 248});
    const gr::FrameView over =
        view_at(kLakeX + 230, kLakeLevel + 12, kLakeZ - 180, 0.66, -0.55, 0.9, 2.6, 2.0);
    for (size_t i = 0; i < looks.size(); ++i) {
      gw::World world = lake_world(3, looks[i]);
      if (small.water.bodies.empty()) {
        gr::add_water_body(ds, small.water, world.bodies[0]);
      } else {
        gr::set_water_body(ds, small.water, 0, world.bodies[0]);
      }
      const gl::Picture pic = draw(ds, small, over);
      const int ox = 10 + static_cast<int>(i % 3) * (tw + 10),
                oy = 4 + static_cast<int>(i / 3) * (th + 14);
      gl::draw_text(sheet, ox, oy, looks[i], {24, 26, 32});
      paste(sheet, pic, ox, oy + 10);
    }
    lab.shot({"looks",
              "THE SHALLOWS IN NINE LOOKS",
              "A sandy shelf from the water's edge to 6 m deep, from 12 m up, in each named "
              "look: the colour comes from what is in the water (water/optics.hpp), the bed "
              "seen through it dimmed by the light's way down and back.",
              "the brown lake amber over the sand and black where deep; the clear lakes and "
              "the sea blue to green-blue with the sand visible far out; the tropical "
              "shallows turquoise; the glacial milky; the mud opaque within centimetres; the "
              "lava glowing",
              {}},
             sheet, Det::measured);
  }

  // THE SEA.
  Scene sea;
  ge::gpu::Device& dsea = fresh();
  make_scene(dsea, sea, sea_ground, 0, 32, w, h);
  const double shore_z = kBeach + 330;
  const gr::FrameView deck = view_at(4000, 8, shore_z, kPi, -0.08, 0.5, kPi + 0.35, 4.0);
  for (const Case& c : std::vector<Case>{
           {"sea-light", "THE SEA IN A LIGHT AIR",
            "The open sea off a beach under 3 m/s, from 8 m "
            "up on the beach looking out; the sun 29 degrees up, ahead and a little right.",
            "a long low swell of short wavelets, the sun's path a narrow glitter", 3.0},
           {"sea-fresh", "A FRESH BREEZE", "The same under 10 m/s, the fully grown sea.",
            "waves of a metre or two, the glitter spread into a broad path", 10.0},
           {"sea-gale", "A GALE", "The same under 20 m/s.",
            "a heavy sea, the long waves' faces dark, the glitter wide and broken", 20.0}}) {
    if (!lab.wants(c.id)) continue;
    gw::World world = sea_world(c.wind, "adriatic");
    if (sea.water.bodies.empty()) {
      gr::add_water_body(dsea, sea.water, world.bodies[0]);
    } else {
      gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    }
    const gl::Picture pic = draw(dsea, sea, deck);
    lab.shot({c.id, c.title, c.caption, c.look_for, {{"wind", fixed(c.wind, 0) + " m/s"}}}, pic,
             Det::measured);
  }
  // THE FOAM (render/water.hpp's `foam_of`): the gale's whitecaps and their trails, from 15 m up
  // looking across the wind, drawn with the foam and without; the share of the water it whitens
  // against the whitecap law's cover at the sea's wind. The foam is off by default
  // (WaterDraw::foam): these views turn it on, and the surf's turns it off again after.
  {
    gw::World world = sea_world(20, "adriatic");
    // The sea's body exists only once a sea view drew it (--shots may have skipped them all).
    if (sea.water.bodies.empty()) gr::add_water_body(dsea, sea.water, world.bodies[0]);
    sea.water.bodies[0].draw.foam = true;
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const gr::WaterFoam foam = gr::foam_of(world.bodies[0].waves);
    const gr::FrameView across =
        view_at(4000, 15, kBeach - 600, 0.5 * kPi, -0.22, 0.5, kPi + 0.9, 6.0);
    const gl::Picture pic = draw(dsea, sea, across);
    sea.water.bodies[0].draw.foam = false;
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const gl::Picture bare = draw(dsea, sea, across);
    sea.water.bodies[0].draw.foam = true;
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const double white = changed(pic, bare);
    lab.metric("whitecaps.law", foam.cover, "", Det::measured);
    lab.metric("whitecaps.drawn", white, "", Det::measured);
    if (white < 0.25 * foam.cover) {
      lab.fail("the gale's whitecaps whiten " + fixed(white * 100, 2) +
                   "% of the picture against " + fixed(foam.cover * 100, 1) +
                   "% by the whitecap law",
               "Check foam_of's fold (engine/render/water.cpp) and foam_at "
               "(engine/render/wgsl/water_surface.wgsl). Skill: render.");
    }
    lab.shot({"whitecaps",
              "WHITECAPS IN A GALE",
              "The open sea under 20 m/s from 15 m up, looking across the wind with the sun "
              "behind the camera: a crest breaks white where the surface "
              "folds (the waves' Jacobian under its threshold), set so the whitecap law's cover (" +
                  fixed(foam.cover * 100, 1) +
                  "% of the face, trails included) is three twentieths crests breaking now, the "
                  "rest their trails; each patch "
                  "fades over a few seconds as it drifts downwind, drawn as lace.",
              "white lace on the crests of the bigger waves, scattered across the sea and "
              "thinning into streaks behind them; holes in each patch; far off a faint even "
              "whitening, no sparkle",
              {{"wind", "20 m/s"}, {"cover", fixed(foam.cover * 100, 1) + "%"}}},
             pic, Det::measured);
    // A trail in three moments, from 8 m over the water looking down: a crest breaking and the
    // foam it leaves fading behind it as the wave runs on.
    const int tw = static_cast<int>(w / 2), th = static_cast<int>(h / 2);
    Scene small;
    ge::gpu::Device& dt = fresh();
    make_scene(dt, small, sea_ground, 0, 32, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    gr::WaterDraw foamy;
    foamy.foam = true;
    gr::add_water_body(dt, small.water, world.bodies[0], foamy);
    gl::Picture sheet = gl::create_picture(3 * tw + 40, th + 26, {250, 250, 248});
    for (int i = 0; i < 3; ++i) {
      const double t = 6.0 + 0.8 * i;
      const gr::FrameView v = view_at(4000, 8, kBeach - 620, 0.0, -0.75, 0.6, kPi + 0.9, t);
      gl::draw_text(sheet, 10 + i * (tw + 10), 4, "T = " + fixed(t, 1) + " S", {24, 26, 32});
      paste(sheet, draw(dt, small, v), 10 + i * (tw + 10), 16);
    }
    lab.shot({"foam-trail",
              "A WHITECAP'S TRAIL",
              "The gale's sea from 8 m up looking downwind and down at the water, at three "
              "moments 0.8 s apart: the foam is the waves' own past worked out again, so the same "
              "view drawn alone at any moment shows the trails a crest has left.",
              "patches of lace that stay nearly where they are while the crests that made them "
              "run on, thinning and opening into holes from one moment to the next; new white "
              "where a crest folds",
              {{"wind", "20 m/s"}}},
             sheet, Det::measured);
  }
  // THE SURF AND THE WET SHORE: the fresh breeze's sea onto the beach (shelving 1 in 8), from 2 m
  // up on the sand looking along the waterline; by day and under a full moon.
  {
    gw::World world = sea_world(10, "adriatic");
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const gr::WaterFoam foam = gr::foam_of(world.bodies[0].waves);
    const double line_z = kBeach + 40.0 / 0.12;
    gr::FrameView beach =
        view_at(4000, 2.2 + 0.12 * 12, line_z + 12, 0.5 * kPi + 0.55, -0.12, 0.45, 0.3, 5.0);
    const gl::Picture pic = draw(dsea, sea, beach);
    sea.water.bodies[0].draw.foam = false;
    sea.water.bodies[0].draw.wet_band = false;
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const gl::Picture bare = draw(dsea, sea, beach);
    sea.water.bodies[0].draw.foam = true;
    sea.water.bodies[0].draw.wet_band = true;
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const double share = changed(pic, bare);
    lab.metric("surf.changed", share, "", Det::measured);
    lab.metric("surf.runup", foam.runup, "m", Det::measured);
    if (share < 0.02) {
      lab.fail("the beach shows no surf and no wet band (" + fixed(share * 100, 1) +
                   "% changed by them)",
               "Check foam_at's surf (engine/render/wgsl/water_surface.wgsl) and fs_shore "
               "(engine/render/water_shore.wgsl). Skill: render.");
    }
    lab.shot({"surf",
              "SURF ON THE BEACH",
              "The fresh breeze's sea (Hs " + fixed(foam.hs, 1) +
                  " m) onto a beach shelving 1 in 8, from 3.6 m up on the sand 12 m from the "
                  "waterline looking along it out to sea: each wave breaks where it stands over "
                  "0.78 of the depth, its foam kept a few seconds; a line of foam where the water "
                  "laps the sand, and the sand dark over the " +
                  fixed(foam.runup, 1) + " m the waves run up.",
              "white water along the shallows where the waves break, lace trailing back from "
              "it; a ragged white line at the water's edge; the beach darker in a band over the "
              "waterline, fading up the sand",
              {{"wind", "10 m/s"}, {"run-up", fixed(foam.runup, 1) + " m"}}},
             pic, Det::measured);
    gr::Moon full{0.5, 0.3, 1.0, 384400};
    gr::FrameView moonlit = beach;
    moonlit.sun_elevation = -0.35;
    gr::set_night(moonlit, full, 46, 120);
    lab.shot({"surf-night",
              "SURF UNDER A FULL MOON",
              "The same beach at night, the sun 20 degrees under the horizon and a full moon 29 "
              "degrees up.",
              "the breaking water and the line at the edge grey-white against dark water, the "
              "moon's glitter on the sea beyond; the wet band a darker strip of sand",
              {{"wind", "10 m/s"}, {"moon", "full"}}},
             draw(dsea, sea, moonlit), Det::measured);
    sea.water.bodies[0].draw.foam = false;
  }
  // The crest: straight down from 6 m over the open sea, the depth read back against the
  // simulation's surface with the waves the vertex keeps at level 0 (0.5 m quads: 2 m and longer).
  {
    gw::World world = sea_world(10, "adriatic");
    if (sea.water.bodies.empty()) {
      gr::add_water_body(dsea, sea.water, world.bodies[0]);
    } else {
      gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    }
    const double t = 5.0;
    // Over a crest, not a node: the point of the highest kept surface along a line.
    double best = 0, bx = 4000.0;
    for (int i = 0; i < 200; ++i) {
      const double x = 4000.0 + 0.1 * i;
      const double hk = kept_height(world.bodies[0].waves, x, (kBeach - 400), t, 4 * 0.5);
      if (hk > best) {
        best = hk;
        bx = x;
      }
    }
    gr::FrameView down = view_at(bx, 6, (kBeach - 400), 0, -1.5707, 0.6, 2.2, t);
    draw(dsea, sea, down);
    const std::vector<float> dist = gr::read_distance(dsea, sea.targets, down);
    const float centre = dist[static_cast<size_t>(h / 2) * w + w / 2];
    const double gpu_y = down.eye[1] - centre;
    const double cpu_y = kept_height(world.bodies[0].waves, down.eye[0], down.eye[2], t, 4 * 0.5);
    lab.metric("crest.gpu", gpu_y, "m", Det::measured);
    lab.metric("crest.cpu", cpu_y, "m", Det::measured);
    if (std::fabs(gpu_y - cpu_y) > 0.03) {
      lab.fail("the drawn surface stands " + fixed(gpu_y - cpu_y, 3) +
                   " m off the simulation's under the eye",
               "Hold water.wgsl's height_at to water/waves.cpp's surface_at. Skill: render.");
    }
  }

  if (lab.wants("sunset")) {
    gw::World world = sea_world(7, "adriatic");
    gr::set_water_body(dsea, sea.water, 0, world.bodies[0]);
    const gr::FrameView sunset = view_at(4000, 6, shore_z, kPi, -0.02, 0.05, kPi, 4.0);
    lab.shot({"sunset",
              "THE SEA AT SUNSET",
              "7 m/s, the sun 3 degrees over the horizon straight ahead.",
              "the sun's path a column of glitter down to the camera, the water dark beside it",
              {}},
             draw(dsea, sea, sunset), Det::measured);
  }
  // THE FLY-OUT: the same sea from 2, 20, 200 and 2000 m, one strip.
  if (lab.wants("fly-out")) {
    gw::World world = sea_world(10, "adriatic");
    const int tw = static_cast<int>(w / 2), th = static_cast<int>(h / 2);
    Scene small;
    ge::gpu::Device& df = fresh();
    make_scene(df, small, sea_ground, 0, 32, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    gr::add_water_body(df, small.water, world.bodies[0]);
    gl::Picture sheet = gl::create_picture(4 * tw + 50, th + 26, {250, 250, 248});
    const double heights[4] = {2, 20, 200, 2000};
    for (int i = 0; i < 4; ++i) {
      const gr::FrameView v =
          view_at(4000, heights[i], kBeach - 100, kPi, -0.1 - 0.12 * i, 0.5, kPi + 0.35, 4.0);
      const gl::Picture pic = draw(df, small, v);
      gl::draw_text(sheet, 10 + i * (tw + 10), 4, fixed(heights[i], 0) + " M UP", {24, 26, 32});
      paste(sheet, pic, 10 + i * (tw + 10), 16);
    }
    lab.shot({"fly-out",
              "THE SEA FROM 2 M TO 2 KM",
              "A fresh breeze from 2, 20, 200 and 2000 m up: the near water's waves are "
              "geometry, the far water's are folded into its roughness.",
              "the glitter one smooth path at every height, no shimmering grain or moire far "
              "out, the horizon a clean line",
              {}},
             sheet, Det::measured);
  }
  // THE RIVER AND THE FALLS: a channel down the valley (water/world.hpp's add_river), then a
  // flow region over the cliff (water/flow.hpp), its sheets drawn as curtains.
  if (lab.wants("river") || lab.wants("waterfall")) {
    ge::wind::Field wind;
    wind.mean = 3;
    gw::World world(wind);
    std::vector<gw::ChannelPoint> line;
    for (int i = 0; i <= 14; ++i) {
      const double z = kCliff - 170 + 10.0 * i;
      line.push_back({kRiverX, z, falls_height(kRiverX, z) + 1.6, 10, 1.6});
    }
    gw::add_river(world, line, 6, {.look = "glacial"}, {falls_bed, nullptr});
    gw::FlowSpec spec;
    spec.nx = 64;
    spec.nz = 64;
    spec.cell = 1;
    spec.x0 = kRiverX - 32;
    spec.z0 = kCliff - 30;
    spec.open = gw::kNorth;
    gw::Flow flow = gw::make_flow(spec);
    gw::set_bed(flow, falls_bed, nullptr);
    flow.sources.push_back({kRiverX, kCliff - 28.5, 6});
    gw::add_flow(world, std::move(flow), {.look = "glacial"});
    const double dt = 1.0 / 30;
    double t = 0;
    for (int i = 0; i < 60 * 30; ++i) {
      gw::step_flows(world, dt);
      t += dt;
    }
    const gw::Flow& f = world.flows[0];
    double sheets = 0;
    for (const gw::Fall& fall : f.falls) sheets += fall.discharge;
    lab.metric("falls.sheets", static_cast<double>(f.falls.size()), "count", Det::measured);
    lab.metric("falls.discharge", sheets, "m3/s", Det::measured);
    if (f.falls.empty()) {
      lab.fail("no sheet leaves the cliff's lip after 60 s of a 6 m3/s river",
               "Check the region's bed and source (water/flow.hpp's falls). Skill: water.");
    }
    Scene fs;
    ge::gpu::Device& dfl = fresh();
    make_scene(dfl, fs, falls_ground, kFoot, 2, w, h);
    gr::StreamMesh mesh;
    gr::build_water_streams(world, t, mesh);
    gr::prepare_water_streams(dfl, fs.water, mesh, world);
    lab.metric("streams.triangles", static_cast<double>(mesh.indices.size()) / 3, "count",
               Det::measured);
    // The mist and the spray where the sheets land, flown for 4 s before the pictures.
    ge::core::Rng spray_rng = ge::core::make_rng(24);
    std::vector<gr::Particle> births;
    size_t thrown = 0;
    for (int i = 0; i < 4 * 30; ++i) {
      births.clear();
      gr::waterfall_spray(f, dt, spray_rng, births);
      thrown += births.size();
      fly(dfl, fs, births, dt);
    }
    lab.metric("falls.spray", static_cast<double>(thrown), "count", Det::measured);
    const gr::FrameView bank =
        view_at(kRiverX + 10, kTop + 4.5, kCliff - 125, -0.25, -0.16, 0.6, 2.2, t);
    if (lab.wants("river")) {
      lab.shot({"river",
                "A RIVER DOWN THE VALLEY",
                "A glacial river of 6 m3/s down a valley falling 1 in 50, from 4 m up on its bank: "
                "a channel (water/world.hpp's add_river) drawn as a ribbon, its ripples carried "
                "downstream by a flow map in two phases.",
                "the river's surface falling away down the valley between its banks, the ripples "
                "finer and rougher mid-stream where it runs fastest, foam lace only where it is "
                "fast; the water's milky green-blue",
                {{"discharge", "6 m3/s"}}},
               draw(dfl, fs, bank), Det::measured);
    }
    const gr::FrameView pool =
        view_at(kRiverX + 7, kFoot + 3, kCliff + 34, kPi - 0.2, 0.08, 0.6, 2.2, t);
    if (lab.wants("waterfall")) {
      lab.shot({"waterfall",
                "THE FALLS FROM THE POOL",
                "The same river over a 12 m cliff into a pool, from 3 m up 34 m downstream: the "
                "flow region's sheets (water/flow.hpp) drawn as a curtain along their ballistic "
                "path, white water where they land and the stream running on, the mist and spray "
                "thrown up where it lands (render/water_stream.hpp's waterfall_spray).",
                "a white curtain from the lip to the pool, streaked down its height; a haze of "
                "mist and drops round its foot; foam round where it lands thinning downstream; the "
                "pool's surface rough below the falls and "
                "calmer beyond",
                {{"discharge", "6 m3/s"}, {"drop", "12 m"}}},
               draw(dfl, fs, pool), Det::measured);
    }
  }

  int errors = 0, late = 0;
  for (const auto& dev : devices) {
    errors += static_cast<int>(dev->errors.load());
    late += static_cast<int>(dev->pipelines_after_load);
  }
  checked(lab, errors, late);
}

const gl::LabSpec kSpec{
    "gpu-water",
    gl::LabKind::picture,
    "engine",
    "engine/render/water.hpp",
    "render",
    "Does the water's surface draw a lake and a sea by their wind, the rain's rings by its rate, "
    "at sunset, in every look and at every distance, with the simulation's crest?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"mirror-clouds", "1", "0: the water mirrors the sky's model without its cloud"},
     {"cost", "0", "1: also time the surface's pass with each of its dear parts off (cost.*)"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
