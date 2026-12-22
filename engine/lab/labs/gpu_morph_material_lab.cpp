// LAB `gpu-morph-material`: THE MODELS OF A SCENE LIT AS MATERIALS (render/morph.hpp's material
// look), on the software adapter. The material labs' weapon (material_weapon.hpp) stands over
// flagstones beside two crates that share one skin, one of them see-through. The view `looks`:
// each by its colour alone and as a material, in the sun, at night between two coloured lamps, and
// indoors by the light a game samples, reflecting a room given as a cube. Checks: the material and
// the room show, a skin that is matte all over looks as its colour alone does, no GPU error, no
// pipeline after the load. Without an adapter it notes that, with a grey card.
//
// ge:summary Lab: models in the world lit by normal, roughness, metal and occlusion pictures
// ge:keywords lab gpu morph material weapon crate normal-map roughness metalness reflection
// ge:keywords room cube lamps shared-skin see-through matte
// ge:skill render labs
// ge:test tests/render_morph_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/camera_sketch.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/material_weapon.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/morph.hpp"
#include "render/room_probe.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace ls = ge::lab::lit_scene;
namespace mw = ge::lab::material_weapon;
namespace libm = ge::core::libm;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

// The models, by index.
enum : uint8_t { kWeapon, kCrate, kSteel, kMatte, kMatteColour, kModels };

struct Scene : ls::Scene {
  gr::Morph morph;
  gr::RoomProbe room;
};

gr::MorphSkin skin_of(const ge::viewmodel::Skin& s) {
  gr::MorphSkin out;
  out.width = static_cast<uint32_t>(s.image.width);
  out.height = static_cast<uint32_t>(s.image.height);
  out.rgba = s.image.rgba;
  out.normal = s.normal;
  out.surface = s.surface;
  out.emissive = s.emissive;
  std::copy_n(s.emissive_rgb, 3, out.emissive_rgb);
  return out;
}

// A crate a unit wide on its base, each side reading the pictures' steel; no skin of its own.
gr::MorphModel crate() {
  gr::MorphModel m;
  m.positions.resize(1);
  m.normals.resize(1);
  for (int axis = 0; axis < 3; ++axis) {
    for (const float side : {-1.0f, 1.0f}) {
      const auto base = static_cast<uint32_t>(m.uv.size() / 2);
      const int a = (axis + 1) % 3, b = (axis + 2) % 3;
      for (const auto& corner : {std::array{0, 0}, {1, 0}, {1, 1}, {0, 1}}) {
        float p[3], n[3] = {0, 0, 0};
        p[axis] = 0.5f * side;
        p[a] = float(corner[0]) - 0.5f;
        p[b] = float(corner[1]) - 0.5f;
        n[axis] = side;
        p[1] += 0.5f;
        m.positions[0].insert(m.positions[0].end(), p, p + 3);
        m.normals[0].insert(m.normals[0].end(), n, n + 3);
        m.uv.insert(m.uv.end(), {float(corner[0]), 0.01f + 0.58f * float(corner[1])});
      }
      // The corners run from a to b, a right hand's turn about the axis.
      const uint32_t out[6] = {0, 1, 2, 0, 2, 3}, in[6] = {0, 2, 1, 0, 3, 2};
      for (const uint32_t k : side > 0 ? out : in) m.indices.push_back(base + k);
    }
  }
  return m;
}

std::vector<gr::MorphModel> models() {
  std::vector<gr::MorphModel> all(kModels);
  const ge::viewmodel::HeldModel gun = mw::weapon();
  all[kWeapon].positions = {gun.frames[0].positions};
  all[kWeapon].normals = {gun.frames[0].normals};
  all[kWeapon].uv = gun.uv;
  all[kWeapon].indices = gun.indices;
  all[kWeapon].skin = skin_of(gun.skin);
  all[kCrate] = crate();
  all[kCrate].skin.width = all[kCrate].skin.height = 1;
  all[kCrate].skin.rgba.assign(4, 128);
  all[kSteel].skin = all[kWeapon].skin;  // a skin alone, worn by both crates
  // One colour, matte all over: as a material, and as the plain skin it must look like.
  gr::MorphSkin& matte = all[kMatte].skin;
  matte.width = matte.height = 4;
  matte.rgba.assign(64, 160);
  matte.marks.assign(16, gr::kMarkPlain);
  matte.surface.width = matte.surface.height = 4;
  for (int i = 0; i < 16; ++i)
    matte.surface.rgba.insert(matte.surface.rgba.end(), {255, 255, 0, 255});
  all[kMatteColour].skin = matte;
  all[kMatteColour].skin.surface = {};
  return all;
}

double apart(const gl::Picture& a, const gl::Picture& b) {
  double sum = 0;
  size_t n = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4) {
    int most = 0;
    for (size_t k = 0; k < 3; ++k)
      most = std::max(most, std::abs(int(a.rgba[i + k]) - int(b.rgba[i + k])));
    if (most == 0) continue;  // the ground and the sky, the same in both
    sum += most;
    ++n;
  }
  return n > 0 ? sum / static_cast<double>(n) : 0;
}

constexpr double kMatteMost = 6;  // levels: what a matte surface's faint sheen adds

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  auto device = ge::gpu::create_device({.label = "gpu-morph-material", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"looks"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  Scene s;
  const std::vector<gr::MorphModel> all = models();
  gr::TintRamps ramps;
  const float grey[3] = {0.5f, 0.5f, 0.5f};
  gr::ramp_from(ramps, grey);
  const gr::Surface surfaces[] = {gr::Surface{.albedo = {0.4f, 0.4f, 0.4f}}};
  const std::vector<gr::Instance> props = {ls::at(ls::kCx, 0, ls::kCz + 9, 1, 1, 1, 0, 0)};
  if (!ls::make_scene(d, s, surfaces, props, w, h, "gpu-morph-material", [&] {
        gr::create_room_probe(d, s.pipelines, s.room, gr::kRoomProbeSize, true);
        return gr::create_morph(d, s.pipelines, s.morph, s.layout, all, ramps);
      })) {
    lab.fail("the models' pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  s.morph.see_through = gr::MorphSeeThrough::blend;
  s.over = [&](wgpu::CommandEncoder& e) {
    gr::encode_morph(s.morph, s.pipelines, s.rec, e, s.targets, s.frame);
  };

  enum class Light : uint8_t { sun, lamps, indoors };
  auto stand = [&](uint32_t model, double x, double y, double z, float scale, double turn) {
    gr::MorphDraw g;
    g.model = model;
    g.now.position[0] = ls::kCx + x;
    g.now.position[1] = y;
    g.now.position[2] = ls::kCz + z;
    g.now.scale = scale;
    g.now.rotation[1] = static_cast<float>(libm::sin(turn / 2));
    g.now.rotation[3] = static_cast<float>(libm::cos(turn / 2));
    g.last = g.now;
    return g;
  };
  auto shoot = [&](Light light, bool material, bool matte = false) {
    std::vector<gr::MorphDraw> draws = {stand(kWeapon, -0.35, 0.75, 1.9, 2.6f, 1.25),
                                        stand(kCrate, 0.85, 0, 2.6, 0.7f, 0.5),
                                        stand(kCrate, 1.0, 0, 1.75, 0.4f, -0.3)};
    draws[1].skin = draws[2].skin = kSteel;
    draws[2].alpha = 0.5f;
    if (matte)
      for (gr::MorphDraw& g : draws) g.skin = material ? kMatte : kMatteColour;
    for (gr::MorphDraw& g : draws) {
      g.material = material;
      if (light != Light::indoors) continue;
      g.outdoor = 0;
      g.light_in_white = true;
      for (int k = 0; k < 3; ++k) {
        g.ambient[k] = 0.35f;
        g.shade[k] = 0.6f;
      }
      g.shade_dir[0] = -0.48f, g.shade_dir[1] = 0.8f, g.shade_dir[2] = -0.36f;
    }
    const gr::FrameView v = ls::view_at(ls::kCx, 1.35, ls::kCz, 0, -0.32, light == Light::lamps, 3);
    gr::prepare_morph(d, s.morph, draws, v);
    std::vector<gr::LocalLight> lamps;
    if (light == Light::lamps) {
      for (const float side : {-1.0f, 1.0f}) {
        gr::LocalLight l;
        l.position[0] = ls::kCx + 1.6 * side;
        l.position[1] = 1.7;
        l.position[2] = ls::kCz + 1.2;
        l.colour[0] = side < 0 ? 1.0f : 0.35f;
        l.colour[1] = 0.6f;
        l.colour[2] = side < 0 ? 0.3f : 1.0f;
        l.candela = 2;
        l.range_m = 12;
        lamps.push_back(l);
      }
    }
    return ls::draw(d, s, v, lamps);
  };

  std::vector<gl::Picture> panels;
  std::vector<std::string> labels;
  const struct {
    Light light;
    const char* name;
  } lights[] = {{Light::sun, "SUN"}, {Light::lamps, "TWO LAMPS"}, {Light::indoors, "INDOORS"}};
  double least = 255, matte = 0;
  for (const auto& l : lights) {
    const gl::Picture plain = shoot(l.light, false), made = shoot(l.light, true);
    least = std::min(least, apart(plain, made));
    matte = std::max(matte, apart(shoot(l.light, false, true), shoot(l.light, true, true)));
    panels.insert(panels.end(), {plain, made});
    labels.insert(labels.end(),
                  {std::string("COLOUR ALONE, ") + l.name, std::string("MATERIAL, ") + l.name});
  }
  mw::paint_room(d, s.room, s.pipelines, s.rec,
                 static_cast<float>(s.staged.world[1] / ge::core::kPi));
  gr::set_morph_probe(d, s.morph, &s.room.cube_view);
  panels.push_back(shoot(Light::indoors, true));
  labels.push_back("MATERIAL IN A ROOM, INDOORS");
  const double room = apart(panels[5], panels[6]);
  gr::set_morph_probe(d, s.morph, nullptr);
  lab.metric("looks.material-from-colour", least, "levels", Det::measured);
  lab.metric("looks.room-from-material", room, "levels", Det::measured);
  lab.metric("looks.matte-from-colour", matte, "levels", Det::measured);
  for (size_t i = 0; i < panels.size(); ++i) {
    gl::Picture& p = panels[i];
    gl::fill_rect(p, 0, 0, gl::text_width(labels[i]) + 6, gl::kGlyphH + 4, {0, 0, 0, 150});
    gl::draw_text(p, 3, 2, labels[i], {240, 240, 240});
  }
  lab.shot({"looks",
            "MODELS IN THE WORLD, BY COLOUR AND AS MATERIALS",
            "A weapon and two crates that share a skin, the near one half see-through: by their "
            "colour alone and as materials, in the sun, at night between a warm and a cool lamp, "
            "and indoors by a sampled light. The last one reflects a room.",
            "on the right cut lines and rivets stand out of the steel, each lamp glints on its own "
            "side, the strip on top glows, and the last shows the room's lamp in the steel",
            {{"matte stated", "<= " + fixed(kMatteMost, 0) + " levels"}}},
           gl::camera_sketch::sheet(panels, 2, static_cast<int>(w), static_cast<int>(h)),
           Det::measured);
  if (!(least > 4 && room > 2)) {
    lab.fail("the material or the room does not show (" + fixed(least, 1) + " and " +
                 fixed(room, 1) + " levels)",
             "Check morph.cpp's upload_materials and set_morph_probe. Skill: render.");
  }
  if (matte > kMatteMost) {
    lab.fail("a matte material is not lit as its colour alone (" + fixed(matte, 1) + " levels)",
             "Compare the two halves of morph.wgsl's fs_main. Skill: render.");
  }
  const uint32_t errors = d.errors.load();
  lab.metric("gpu-errors", errors, "count");
  if (errors != 0 || d.pipelines_after_load != 0) {
    lab.fail(std::to_string(errors) + " GPU errors, " + std::to_string(d.pipelines_after_load) +
                 " pipelines made after the load",
             "Read the gpu: lines above; every pipeline belongs in create_morph. Skill: render.");
  }
}

const gl::LabSpec kSpec{
    "gpu-morph-material",
    gl::LabKind::picture,
    "engine",
    "engine/render/morph.wgsl",
    "render",
    "Do weapons and boxes in the world read as the materials their pictures say, in the sun, by "
    "lamps and indoors, reflecting the room they are in?",
    {
        {"width", "640", "each view's width, px"},
        {"height", "360", "each view's height, px"},
    },
    "--width=320 --height=180",
    run,
};
GE_LAB(kSpec);

}  // namespace
