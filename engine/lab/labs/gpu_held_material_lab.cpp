// LAB `gpu-held-material`: A HELD WEAPON LIT AS A MATERIAL (render/viewmodel.hpp's material look),
// on the software adapter. A weapon turned and bevelled in code wears pictures painted in code: a
// brushed steel body with engraved lines, rivets and worn edges, a rubber grip cut in diamonds, a
// brass ring and a strip that glows past white. Named views: `reference`, the look on the CPU
// (viewmodel/material.hpp) beside the GPU's with their difference, a left hand's among them;
// `looks`, the same weapon by its colour alone, as a material, and as a material that reflects a
// room given as a cube, held right, centred and left; `far`, small on the screen with its pictures'
// mips. Checks: the GPU within the stated difference of the CPU, a left hand's picture the right
// hand's flipped, the room seen in it, no GPU error, no pipeline after the load. Without an adapter
// it notes that, with grey cards.
//
// ge:summary Lab: a held weapon's normal, roughness, metal and occlusion pictures lit on the GPU
// ge:keywords lab gpu viewmodel held weapon material normal-map orm roughness metalness occlusion
// ge:keywords reflection room cube left-hand centred reference compare emissive
// ge:skill render labs
// ge:test tests/viewmodel_material_test.cpp tests/render_material_maps_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "camera/to_view.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/camera_sketch.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/material_weapon.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/room_probe.hpp"
#include "render/shadows.hpp"
#include "render/viewmodel.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/place.hpp"
#include "viewmodel/raster.hpp"
#include "viewmodel/stage.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace vm = ge::viewmodel;
namespace ls = ge::lab::lit_scene;
namespace libm = ge::core::libm;
using ge::lab::material_weapon::paint_room;
using ge::lab::material_weapon::weapon;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

// ── Drawing it ──

struct Scene : ls::Scene {
  gr::HeldModels held;
  ge::gpu::Target resolved;
  wgpu::Texture depth;
  wgpu::TextureView depth_view;
  gr::RoomProbe room;
};

gl::Picture shoot(ge::gpu::Device& d, Scene& s, const gr::FrameView& v, const gr::HeldDraw& draw,
                  double* ms = nullptr) {
  s.rec.begin_frame(d);
  gr::fill_uniforms(s.staged, v, s.w, s.h);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  gr::prepare_lights(d, s.lights, {}, v, s.w, s.h);
  gr::prepare_viewmodel(d, s.held, std::span<const gr::HeldDraw>(&draw, 1), v, s.w, s.h);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  gr::encode_viewmodel_resolved(s.held, s.pipelines, s.rec, e, s.resolved.view, s.depth_view, s.w,
                                s.h, s.frame);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.resolved);
  s.rec.wait(d);
  if (ms && s.rec.timed) {
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.name == "viewmodel.resolved") *ms = p.gpu_ms;
    }
  }
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

gl::Picture reference(const vm::HeldModel& gun, const vm::Placement& place,
                      const vm::Lighting& light, double fov_y, int w, int h) {
  const float black[3] = {0, 0, 0};
  vm::ViewTarget t = vm::make_target(w, h, 1, black);
  std::vector<float> p, n;
  vm::place_held(gun, place, 0, 0, 0, p, n);
  vm::DrawLit g;
  g.positions = p;
  g.normals = n;
  g.indices = gun.indices;
  g.uv = gun.uv;
  g.skin = &gun.skin;
  g.fov_y = fov_y;
  g.near_m = gr::kHeldNearM;
  g.mirror = place.mirror;
  vm::draw_lit(t, g, light);
  gl::Picture out{w, h, vm::resolve(t, 1.0)};
  for (size_t i = 0; i < t.depth.size(); ++i)
    out.rgba[i * 4 + 3] = t.depth[i] < std::numeric_limits<float>::infinity() ? 255 : 0;
  return out;
}

// The mean over the pixels both drew of the largest channel's difference, levels.
double apart(const gl::Picture& a, const gl::Picture& b, gl::Picture* heat = nullptr) {
  if (heat) *heat = gl::create_picture(a.width, a.height, {0, 0, 0});
  double sum = 0;
  size_t n = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4) {
    if (a.rgba[i + 3] < 128 || b.rgba[i + 3] < 128) continue;
    int most = 0;
    for (size_t k = 0; k < 3; ++k)
      most = std::max(most, std::abs(int(a.rgba[i + k]) - int(b.rgba[i + k])));
    if (heat)
      for (size_t k = 0; k < 3; ++k)
        heat->rgba[i + k] = static_cast<uint8_t>(std::min(255, most * 4));
    sum += most;
    ++n;
  }
  return n > 0 ? sum / static_cast<double>(n) : 0;
}

gl::Picture flipped(const gl::Picture& p) {
  gl::Picture out = p;
  for (int y = 0; y < p.height; ++y)
    for (int x = 0; x < p.width; ++x)
      std::copy_n(&p.rgba[size_t(y * p.width + x) * 4], 4,
                  &out.rgba[size_t(y * p.width + p.width - 1 - x) * 4]);
  return out;
}

// Panels in a sheet, each with its label in its own corner.
gl::Picture sheet(std::vector<gl::Picture> panels, const std::vector<std::string>& labels,
                  int cols) {
  auto label = labels.begin();
  for (gl::Picture& p : panels) {
    gl::fill_rect(p, 0, 0, gl::text_width(*label) + 6, gl::kGlyphH + 4, {0, 0, 0, 150});
    gl::draw_text(p, 3, 2, *label++, {240, 240, 240});
  }
  return gl::camera_sketch::sheet(panels, cols, panels[0].width, panels[0].height);
}

// How far the GPU's look may be from the CPU's, levels: the GPU widens the roughness where the
// normals turn quickly and reads mips where the pictures shrink, which the CPU does not.
constexpr double kReferenceMost = 8.0;
constexpr double kFlippedMost = 1.0;

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = static_cast<uint32_t>(lab.arg_num("height"));
  const vm::HeldModel gun = weapon();
  lab.metric("weapon.triangles", static_cast<double>(gun.indices.size()) / 3, "count");
  auto device = ge::gpu::create_device({.label = "gpu-held-material", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"reference", "looks", "far"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  Scene s;
  const gr::Surface surfaces[] = {gr::Surface{.albedo = {0.4f, 0.4f, 0.4f}}};
  const vm::HeldModel models[] = {gun};
  auto more = [&] {
    gr::HeldSettings settings;
    settings.resolved = true;
    gr::create_room_probe(d, s.pipelines, s.room, gr::kRoomProbeSize, true);
    return gr::create_viewmodel(d, s.pipelines, s.held, s.layout, models, settings);
  };
  const std::vector<gr::Instance> props = {ls::at(ls::kCx, 0, ls::kCz + 9, 1, 1, 1, 0, 0)};
  if (!ls::make_scene(d, s, surfaces, props, w, h, "gpu-held-material", more)) {
    lab.fail("the held material's pipelines did not build",
             "Read the gpu: lines above. Skill: render.");
    return;
  }
  s.resolved = ge::gpu::create_target(d, "gpu-held-material.resolved", w, h);
  s.depth = gr::make_texture(d, "gpu-held-material.depth", w, h, 1, gr::kDepthFormat,
                             wgpu::TextureUsage::RenderAttachment);
  s.depth_view = s.depth.CreateView();

  ge::camera::Pose view;
  view.eye = {0, 1.6, 0};
  view.fov_y = ge::camera::fov_y_of(90.0 * ge::core::kPi / 180.0, 16.0 / 9.0);
  gr::FrameView fv;
  ge::camera::to_frame_view(view, fv);
  const int iw = static_cast<int>(w), ih = static_cast<int>(h);
  constexpr double kLens = 0.9;
  constexpr double kWhiteLux = 1000;

  // The weapon turned a little across the view, `x`, `y` and `z` m from the eye.
  auto held_at = [&](double x, double y, double z, double turn, bool mirror) {
    vm::Placement p;
    const double c = libm::cos(turn), t = libm::sin(turn);
    const double m[12] = {c, 0, t, x, 0, 1, 0, y, -t, 0, c, z};
    std::copy(m, m + 12, p.m);
    p.mirror = mirror;
    return p;
  };
  const vm::Placement right = held_at(0.16, -0.17, 0.42, -0.35, false);
  auto light_of = [&](vm::StageLight kind, bool mirror) {
    const float muzzle[3] = {0.1f, -0.15f, 0.9f};
    const float grip[3] = {mirror ? -0.16f : 0.16f, -0.17f, 0.42f};
    const vm::StageLights l = vm::stage_lights(kind, view, muzzle);
    vm::Lighting light = vm::light_held(l.probe, l.lights, view, grip, l.floor);
    if (mirror) vm::mirror_lighting(light);
    return light;
  };
  auto draw_of = [&](const vm::Lighting& light, const vm::Placement& place, bool material) {
    gr::HeldDraw g;
    g.now = g.last = place;
    g.fov_y = kLens;
    g.light = light;
    g.white_lux = kWhiteLux;
    g.material = material;
    g.smooth = true;
    return g;
  };

  // 1. The CPU's look, the GPU's and their difference; a left hand's too.
  {
    std::vector<gl::Picture> panels;
    std::vector<std::string> labels;
    double worst = 0;
    for (const vm::StageLight kind :
         {vm::StageLight::day, vm::StageLight::torch, vm::StageLight::coloured}) {
      for (const bool mirror : {false, true}) {
        if (mirror && kind != vm::StageLight::torch) continue;
        vm::Placement place = right;
        place.mirror = mirror;
        const vm::Lighting light = light_of(kind, mirror);
        const gl::Picture cpu = reference(gun, place, light, kLens, iw, ih);
        const gl::Picture gpu = shoot(d, s, fv, draw_of(light, place, true));
        gl::Picture heat;
        const double off = apart(cpu, gpu, &heat);
        worst = std::max(worst, off);
        const std::string name =
            std::string(vm::stage_light_name(kind)) + (mirror ? ", left hand" : "");
        panels.insert(panels.end(), {cpu, gpu, heat});
        labels.insert(labels.end(),
                      {"CPU " + name, "GPU " + name, "DIFF x4 MEAN " + fixed(off, 2)});
      }
    }
    lab.metric("reference.worst-mean", worst, "levels", Det::measured);
    lab.shot({"reference",
              "THE MATERIAL BESIDE ITS CPU REFERENCE",
              "A steel, rubber and brass weapon with a glowing strip by day, by a torch (in either "
              "hand) and between two coloured lamps: the CPU's material look, the GPU's, and their "
              "difference times four.",
              "each pair alike: engraved lines and rivets standing out of the steel, a cut rubber "
              "grip, brass rings, a bright strip; the difference only along edges and far detail",
              {{"stated", "mean <= " + fixed(kReferenceMost, 0) + " levels"}}},
             sheet(panels, labels, 3), Det::measured);
    if (worst > kReferenceMost) {
      lab.fail(
          "the GPU's material is past the stated difference from the CPU's (mean " +
              fixed(worst, 2) + " levels)",
          "Compare viewmodel.wgsl's material blocks with viewmodel/material.cpp. Skill: render.");
    }
  }

  // 2. The looks: by its colour, as a material, as a material in a room; right, centred, left.
  {
    paint_room(d, s.room, s.pipelines, s.rec,
               static_cast<float>(kWhiteLux * s.staged.world[1] / (gr::kSunLux * ge::core::kPi)));
    const vm::Placement centre = held_at(0, -0.2, 0.36, 0, false);
    vm::Placement left = right;
    left.mirror = true;
    std::vector<gl::Picture> panels;
    std::vector<std::string> labels;
    vm::Lighting light = light_of(vm::StageLight::day, false);
    light.gloss = 0.35f;
    const struct {
      const char* name;
      const vm::Placement* place;
    } hands[] = {{"RIGHT", &right}, {"CENTRED", &centre}, {"LEFT", &left}};
    gl::Picture lit[3][3];
    for (int look = 0; look < 3; ++look) {
      gr::set_viewmodel_probe(d, s.held, look == 2 ? &s.room.cube_view : nullptr);
      for (int k = 0; k < 3; ++k) {
        vm::Lighting l = light;
        if (hands[k].place->mirror) vm::mirror_lighting(l);
        double ms = std::numeric_limits<double>::quiet_NaN();
        const gr::HeldDraw draw = draw_of(l, *hands[k].place, look > 0);
        if (k == 0) (void)shoot(d, s, fv, draw);  // timed once the driver has met it
        lit[look][k] = shoot(d, s, fv, draw, &ms);
        if (k == 0) {
          const char* const names[] = {"gpu-ms.colour", "gpu-ms.material", "gpu-ms.room"};
          lab.metric(names[look], ms, "ms", Det::measured);
        }
        panels.push_back(lit[look][k]);
        const char* const looks[] = {"COLOUR ALONE, ", "MATERIAL, ", "MATERIAL IN A ROOM, "};
        labels.push_back(std::string(looks[look]) + hands[k].name);
      }
    }
    gr::set_viewmodel_probe(d, s.held, nullptr);
    lab.shot({"looks",
              "ONE WEAPON, THREE LOOKS, THREE PLACES",
              "The weapon by day: by its colour alone (HeldDraw::material off, as a classic look "
              "draws it), as a material reflecting the light it stands in, and as a material in a "
              "room with a warm lamp overhead and a cool window to the left; held right, centred "
              "and left.",
              "top flat and painted; middle steel with cut lines and rivets that catch the light; "
              "bottom the lamp and the window in the steel. In the left hand "
              "the light and the window stay where they are in the world",
              {{"light", "day"}}},
             sheet(panels, labels, 3), Det::measured);
    // The same light in the gun's own frame: a left hand's picture is the right one's flipped.
    const gl::Picture other = shoot(d, s, fv, draw_of(light, left, true));
    const double mirrored = apart(flipped(lit[1][0]), other);
    const double changed = apart(lit[0][0], lit[1][0]), room = apart(lit[1][0], lit[2][0]);
    lab.metric("looks.left-from-right", mirrored, "levels", Det::measured);
    lab.metric("looks.material-from-colour", changed, "levels", Det::measured);
    lab.metric("looks.room-from-material", room, "levels", Det::measured);
    if (mirrored > kFlippedMost) {
      lab.fail("the left hand's weapon is not the right hand's flipped (mean " +
                   fixed(mirrored, 2) + " levels apart)",
               "Check skin_normal's side in wgsl/skin_material.wgsl. Skill: render.");
    }
    if (!(changed > 4 && room > 2)) {
      lab.fail("the material or the room does not show (" + fixed(changed, 1) + " and " +
                   fixed(room, 1) + " levels)",
               "Check upload_materials and set_viewmodel_probe. Skill: render.");
    }
  }

  // 3. Far off: the pictures' mips.
  {
    const vm::Placement far = held_at(0.5, -0.3, 2.4, -0.9, false);
    const vm::Lighting light = light_of(vm::StageLight::day, false);
    lab.shot({"far",
              "SMALL ON THE SCREEN",
              "The same weapon 2.4 m off, where a texel is far smaller than a pixel: by its colour "
              "alone, and as a material through its pictures' mips.",
              "on the right a smooth sheen with no bright specks",
              {{"distance", "2.4 m"}}},
             sheet({shoot(d, s, fv, draw_of(light, far, false)),
                    shoot(d, s, fv, draw_of(light, far, true))},
                   {"COLOUR ALONE", "MATERIAL"}, 2),
             Det::measured);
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
    "gpu-held-material",
    gl::LabKind::picture,
    "engine",
    "engine/render/wgsl/skin_material.wgsl",
    "render",
    "Does a held weapon with normal, roughness, metal and occlusion pictures read as the materials "
    "it is made of, in either hand, reflecting the room it is in?",
    {
        {"width", "640", "each view's width, px"},
        {"height", "360", "each view's height, px"},
    },
    "--width=320 --height=180",
    run,
};
GE_LAB(kSpec);

}  // namespace
