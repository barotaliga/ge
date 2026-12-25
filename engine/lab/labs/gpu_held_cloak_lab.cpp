// LAB `gpu-held-cloak`: THE HELD WEAPON OF A PLAYER NOBODY SEES (render/viewmodel.hpp's
// `HeldDraw::cloak`), on the software adapter. The material labs' weapon, held in front of a row of
// painted columns and crates by the noon sun and at night between a warm and a blue lamp. Named
// views: `glass`, the place with no gun, with the gun solid and with it cloaked, in either light,
// by its colour alone, in the left hand, half under a liquid's level and bright before a dim wall;
// `sweep`, the power taken and running out, as viewmodel/cloak.hpp times it. Checks: a draw with
// no cloak is the picture it was before the first cloaked one, bit for bit, and makes no copy; a
// cloaked gun shows the world behind it and is still told from it; no GPU error, no pipeline after
// the load. Without an adapter it notes that, with grey cards.
//
// ge:summary Lab: a cloaked held weapon as clear, rippling glass, by day, by lamps, and its sweep
// ge:keywords lab gpu viewmodel held weapon cloak invisible glass refraction see-through sweep
// ge:keywords falter left-hand liquid
// ge:skill render labs
// ge:test tests/viewmodel_cloak_test.cpp tests/render_viewmodel_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/camera_sketch.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/material_weapon.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/viewmodel.hpp"
#include "viewmodel/cloak.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/place.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace vm = ge::viewmodel;
namespace ls = ge::lab::lit_scene;
namespace libm = ge::core::libm;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

// Columns in three paints before a pale wall, crates between them: edges to see bent.
std::vector<gr::Instance> props() {
  std::vector<gr::Instance> p;
  p.push_back(ls::at(ls::kCx, 0, ls::kCz + 8, 16, 5, 0.4f, 0, 0));
  for (int i = -5; i <= 5; ++i) {
    const double x = ls::kCx + i * 0.95;
    p.push_back(ls::at(x, 0, ls::kCz + 5.5, 0.34f, 3.4f, 0.34f, 2, 1 + uint32_t(i + 6) % 3));
    if (i % 2 == 0) p.push_back(ls::at(x + 0.45, 0, ls::kCz + 3.8, 0.7f, 0.7f, 0.7f, 0, 1));
  }
  return p;
}

gl::Picture sheet(std::vector<gl::Picture> panels, const std::vector<std::string>& labels,
                  int cols) {
  auto label = labels.begin();
  for (gl::Picture& p : panels) {
    gl::fill_rect(p, 0, 0, gl::text_width(*label) + 6, gl::kGlyphH + 4, {0, 0, 0, 150});
    gl::draw_text(p, 3, 2, *label++, {240, 240, 240});
  }
  return gl::camera_sketch::sheet(panels, cols, panels[0].width, panels[0].height);
}

// The mean largest channel's difference of two pictures over the pixels where `mask` leaves
// `bare`: over the gun alone, levels.
double over_gun(const gl::Picture& a, const gl::Picture& b, const gl::Picture& bare,
                const gl::Picture& mask) {
  auto most = [](const gl::Picture& p, const gl::Picture& q, size_t i) {
    int m = 0;
    for (size_t k = 0; k < 3; ++k) m = std::max(m, std::abs(p.rgba[i + k] - q.rgba[i + k]));
    return m;
  };
  double sum = 0;
  size_t n = 0;
  for (size_t i = 0; i < bare.rgba.size(); i += 4) {
    if (most(mask, bare, i) < 6) continue;
    sum += most(a, b, i);
    ++n;
  }
  return n > 0 ? sum / static_cast<double>(n) : 0;
}

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = static_cast<uint32_t>(lab.arg_num("height"));
  const vm::HeldModel models[] = {gl::material_weapon::weapon()};
  lab.metric("weapon.triangles", static_cast<double>(models[0].indices.size()) / 3, "count");
  auto device = ge::gpu::create_device({.label = "gpu-held-cloak", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"glass", "sweep"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  ls::Scene s;
  gr::HeldModels held;
  const gr::Surface surfaces[] = {
      gr::Surface{.albedo = {0.5f, 0.47f, 0.42f}}, gr::Surface{.albedo = {0.5f, 0.12f, 0.07f}},
      gr::Surface{.albedo = {0.08f, 0.24f, 0.4f}}, gr::Surface{.albedo = {0.55f, 0.42f, 0.1f}}};
  auto more = [&] { return gr::create_viewmodel(d, s.pipelines, held, s.layout, models); };
  if (!ls::make_scene(d, s, surfaces, props(), w, h, "gpu-held-cloak", more)) {
    lab.fail("the cloak's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  s.last = [&](wgpu::CommandEncoder& e) {
    gr::encode_viewmodel(held, s.pipelines, s.rec, e, s.targets, s.frame);
  };

  // The night's two lamps, near enough to light the gun as well as the columns.
  std::vector<gr::LocalLight> lamps(2);
  const float colours[2][3] = {{1, 0.62f, 0.3f}, {0.35f, 0.55f, 1}};
  for (size_t i = 0; i < 2; ++i) {
    lamps[i].position[0] = ls::kCx + (i == 0 ? -1.4 : 1.8);
    lamps[i].position[1] = 2.1;
    lamps[i].position[2] = ls::kCz + 2.6;
    std::copy_n(colours[i], 3, lamps[i].colour);
    lamps[i].candela = 70;
    lamps[i].range_m = 14;
  }
  gr::HeldDraw gun;
  {
    const double turn = -0.35, c = libm::cos(turn), t = libm::sin(turn);
    const double m[12] = {c, 0, t, 0.15, 0, 1, 0, -0.15, -t, 0, c, 0.42};
    std::copy(m, m + 12, gun.now.m);
    gun.last = gun.now;
    gun.fov_y = 0.9;
    gun.light.floor = 0.02f;
    gun.outdoor = 1;
    gun.smooth = true;
  }
  auto shoot = [&](bool night, double time, std::span<const gr::HeldDraw> draws, bool dim = false) {
    gr::FrameView v = ls::view_at(ls::kCx, 1.6, ls::kCz, 0, -0.06, night, time);
    const std::span<const gr::LocalLight> lit(lamps.data(), night ? lamps.size() : 0);
    for (size_t i = 0; i < 2; ++i) lamps[i].candela = dim ? 8.0f : 70.0f;
    if (night) v.lamp_lux = gr::lamp_lux_at(lamps, v.eye, v.time_s);
    gr::prepare_viewmodel(d, held, draws, v, w, h);
    return ls::draw(d, s, v, lit);
  };
  auto one = [](const gr::HeldDraw& g) { return std::span<const gr::HeldDraw>(&g, 1); };
  constexpr double kTime = 2.0;

  // 1. No gun, the gun, the gun cloaked.
  std::vector<gl::Picture> panels;
  std::vector<std::string> labels;
  const gl::Picture first = shoot(false, kTime, one(gun));
  const bool copied = held.behind != nullptr;
  struct Row {
    const char* name;
    bool night, material, left, wet, bright;
  };
  const Row rows[] = {{"NOON", false, true, false, false, false},
                      {"LAMPS AT NIGHT", true, true, false, false, false},
                      {"BY COLOUR ALONE", false, false, false, false, false},
                      {"LEFT HAND", false, true, true, false, false},
                      {"HALF UNDER A LEVEL", false, true, false, true, false},
                      {"BRIGHT BY A DIM WALL", true, true, false, false, true}};
  for (const Row& row : rows) {
    gr::HeldDraw solid = gun;
    solid.material = row.material;
    solid.now.mirror = solid.last.mirror = row.left;
    solid.liquid.on = row.wet;
    solid.liquid.level = 1.6 - 0.12;
    if (row.bright) std::fill_n(solid.light.ambient, 3, 0.9f);
    gr::HeldDraw clear = solid;
    clear.cloak = 1;
    const gl::Picture bare = shoot(row.night, kTime, {}, row.bright);
    const gl::Picture whole = shoot(row.night, kTime, one(solid), row.bright);
    const gl::Picture glass = shoot(row.night, kTime, one(clear), row.bright);
    // How far the glass is from the bare place, against how far the solid gun is.
    const double seen = over_gun(glass, bare, bare, whole);
    const double solid_seen = over_gun(whole, bare, bare, whole);
    std::string key(row.name);
    for (char& c : key) c = c == ' ' ? '-' : static_cast<char>(c + ('a' - 'A'));
    lab.metric(key + ".solid-from-bare", solid_seen, "levels", Det::measured);
    lab.metric(key + ".glass-from-bare", seen, "levels", Det::measured);
    if (!(seen > 3 && seen < 0.75 * solid_seen)) {
      lab.fail(std::string("cloaked (") + row.name + ") the gun is " + fixed(seen, 1) +
                   " levels from the place behind it, the solid gun " + fixed(solid_seen, 1) +
                   ": it should be over 3 and under three quarters of the solid one's",
               "Check cloak_over in viewmodel.wgsl and the copy in encode_viewmodel. Skill: "
               "render.");
    }
    panels.insert(panels.end(), {bare, whole, glass});
    labels.insert(labels.end(), {std::string(row.name) + ", NO GUN", "SOLID", "CLOAKED"});
  }
  lab.shot(
      {"glass",
       "THE GUN OF A PLAYER NOBODY SEES",
       "The place with no gun, with the gun, and with the gun cloaked (HeldDraw::cloak 1): by "
       "the noon sun, at night between a warm and a blue lamp, drawn by its colour alone, in "
       "the left hand, with a liquid's level crossing it (no water drawn), and brightly lit "
       "before a dim wall.",
       "right: clear glass in the gun's shape, the columns behind it bent at its edges, enough "
       "of its colours, highlights and glowing strip to tell the gun, a thin bright edge; none "
       "of its far side showing through its near one",
       {{"cloak", "1"}}},
      sheet(panels, labels, 3), Det::measured);

  const bool same = shoot(false, kTime, one(gun)).rgba == first.rgba;
  lab.metric("solid-unchanged", same ? 1 : 0, "bool");
  if (!same || copied) {
    lab.fail(copied ? "a draw with no cloak made the world's copy"
                    : "the solid gun's picture changed once a cloaked one had been drawn",
             "A draw with cloak 0 takes the plain pipelines and group. Skill: render.");
  }

  // 2. The power taken, and its last seconds.
  {
    std::vector<gl::Picture> shots;
    std::vector<std::string> names;
    vm::Cloak c;
    constexpr double kDt = 1.0 / 60, kLasts = 6;
    double next = 0;
    size_t at = 0;
    const double when[] = {0.0, 0.1, 0.2, 0.3, 0.45, 0.6, 3.6, 4.6, 5.3, 5.7, 6.1, 6.25};
    for (int k = 0; at < std::size(when); ++k) {
      const double now = k * kDt;
      if (k > 0) vm::step_cloak(c, now < kLasts, kLasts - now, kDt);
      next = when[at];
      if (now + 1e-9 < next) continue;
      gr::HeldDraw g = gun;
      g.cloak = c.share;
      g.cloak_falter = c.falter;
      shots.push_back(shoot(false, kTime + now, one(g)));
      names.push_back(fixed(now, 2) + " S");
      ++at;
    }
    lab.shot(
        {"sweep",
         "THE POWER TAKEN AND RUNNING OUT",
         "A power of six seconds, stepped by viewmodel/cloak.hpp: taken at 0 s, it sweeps from "
         "the grip to the muzzle in 0.55 s; from 3 s left it falters; at 6 s it sweeps back.",
         "top: glass growing up the gun behind a soft bright front; middle and bottom: whole "
         "glass, then patches of the gun showing, then the gun again from the muzzle down",
         {{"lasts", "6 s"}}},
        sheet(shots, names, 4), Det::measured);
  }

  const uint32_t errors = d.errors.load();
  lab.metric("gpu-errors", errors, "count");
  if (errors != 0 || d.pipelines_after_load != 0) {
    lab.fail(
        std::to_string(errors) + " GPU errors, " + std::to_string(d.pipelines_after_load) +
            " pipelines made after the load",
        "Read the gpu: lines above; every pipeline belongs in create_viewmodel. Skill: render.");
  }
}

const gl::LabSpec kSpec{
    "gpu-held-cloak",
    gl::LabKind::picture,
    "engine",
    "engine/viewmodel/cloak.hpp",
    "render",
    "Is a cloaked held weapon clear glass that still says which weapon it is, by day and by lamps, "
    "and does it sweep on and falter out?",
    {
        {"width", "640", "each view's width, px"},
        {"height", "360", "each view's height, px"},
    },
    "--width=160 --height=90",
    run,
};
GE_LAB(kSpec);

}  // namespace
