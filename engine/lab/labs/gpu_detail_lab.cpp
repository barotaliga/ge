// LAB `gpu-detail`: BRUSH DETAIL DRAWN ON THE GPU, against the CPU's picture of it. The test hall
// (engine/detail/test_hall.hpp) bevelled as the `detail-bevel` lab bevels it, marked by the fire
// fight the `detail-decals` lab presses (detail_view.hpp's `hall_fire_fight`), drawn through the
// renderer on the software adapter: the hall's faces as one instanced mesh in its materials
// (flagstones, ashlar, timber, the wet basin), lit by the sun and a warm lamp, and the decals as
// the beams pass's burns (render/marks.hpp's `mark_burns`: the scorches' soot, the bullet holes'
// relief, the blood as paint). Each view is drawn both ways and set side by side: the CPU's
// (detail_view, per-pixel lit, the stone's joints painted) above or left, the GPU's beside it.
//
// Measured: the hall's triangles, the decals placed and the burn vertices they gave (exact); the
// burns pass's GPU time and how far the two pictures' mean brightness lie apart (measured). Fails
// on a GPU error, a pipeline made after the load, or a fight that leaves no burn.
//
// ge:summary Lab: the bevelled test hall and its decals drawn on the GPU beside the CPU's picture
// ge:keywords lab gpu detail bevel decal scorch bullet-hole blood test-hall burns marks
// ge:keywords cpu-vs-gpu software-adapter gpu-detail
// ge:skill detail labs render
// ge:test tests/render_marks_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "core/heightfield.hpp"
#include "core/libm/libm.hpp"
#include "detail/decals.hpp"
#include "detail/mesh.hpp"
#include "detail/receivers.hpp"
#include "detail/test_hall.hpp"
#include "detail_view.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/beams.hpp"
#include "render/frame.hpp"
#include "render/hiz.hpp"
#include "render/instances.hpp"
#include "render/lights.hpp"
#include "render/marks.hpp"
#include "render/mesh.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/surface.hpp"
#include "render/terrain.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace gd = ge::detail;
namespace dv = ge::lab::detail_view;
namespace libm = ge::core::libm;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::paste;
using ge::lab::water_scene::placeholders;
using gl::Det;

constexpr double kPi = 3.14159265358979323846;
// The hall's origin in the world (the ground's middle), so the terrain lies round it.
constexpr double kCx = 128, kCz = 128;
// The moment the hall is drawn: every mark pressed its age before it.
constexpr double kNow = 200;
constexpr uint32_t kMarks = 64;
const gl::Rgba kSky{38, 42, 52};

// The hall's materials by its faces' tags (detail/test_hall.hpp's HallTag), each the mean of
// detail_view's `hall_paint` for that tag: flagstones, ashlar, timber, the basin's wet floor.
std::vector<gr::Surface> surfaces() {
  const float floor[3] = {0.40f, 0.38f, 0.34f}, wall[3] = {0.46f, 0.43f, 0.38f};
  const float timber[3] = {0.30f, 0.18f, 0.10f}, basin[3] = {0.10f, 0.12f, 0.115f};
  return {gr::stone_surface(floor), gr::stone_surface(wall), gr::wood_surface(timber),
          gr::wet_floor_surface(basin)};
}

// The hall's triangles as one mesh, a part a tag (hall metres).
std::vector<gr::MeshSource> meshes(const gd::TriMesh& hall) {
  gr::MeshData m;
  for (uint32_t t = 0; t < hall.triangles(); ++t) {
    float p[3][3];
    for (int k = 0; k < 3; ++k) {
      const gd::Vec3& v = gd::corner(hall, t, k);
      p[k][0] = static_cast<float>(v.x);
      p[k][1] = static_cast<float>(v.y);
      p[k][2] = static_cast<float>(v.z);
    }
    gr::add_triangle(m, p[0], p[1], p[2], static_cast<uint8_t>(hall.tag[t]));
  }
  std::vector<gr::MeshSource> out(1);
  out[0].lods = {{m, 0}};
  return out;
}

// The same triangles moved into the world, for the decals' receivers.
gd::TriMesh in_world(gd::TriMesh m) {
  for (gd::Vec3& p : m.pos) {
    p.x += kCx;
    p.z += kCz;
  }
  return m;
}

struct Scene {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  ::ge::render::FrameGroup frame;
  wgpu::BindGroup post_group, light;
  gr::Sky sky;
  gr::Terrain terrain;
  gr::Hiz hiz;
  gr::InstancePipelines ip;
  gr::InstanceFamily hall;
  gr::Lights lights;
  gr::Beams beams;
  gr::Post post;
  gr::FrameRecorder rec;
  ge::core::Heightfield field;
  std::vector<uint8_t> albedo;
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
};

bool make_scene(ge::gpu::Device& d, Scene& s, const gd::TriMesh& hall, uint32_t w, uint32_t h) {
  s.w = w;
  s.h = h;
  s.field = ge::core::create_heightfield(0, 0, 1, 257, 257);
  s.albedo.assign(size_t{257} * 257 * 4, 70);
  for (float& v : s.field.data) v = -1.5f;  // under the hall's slab and its basin
  s.targets = gr::create_targets(d, "gpu-detail", w, h);
  s.uniforms = gr::make_buffer(d, "gpu-detail.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  s.layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  gr::TerrainSource src;
  src.height = &s.field;
  src.albedo = &s.albedo;
  src.base_spacing = 1.0;
  src.levels = 6;
  gr::create_terrain(d, s.pipelines, s.terrain, src, s.layout);
  gr::create_hiz_pipelines(d, s.pipelines, s.hiz);
  gr::create_instance_pipelines(d, s.pipelines, s.ip, s.layout);
  gr::create_beams(d, s.pipelines, s.beams, s.layout, gr::mark_beam_settings(kMarks));
  gr::create_post(d, s.pipelines, s.post, s.layout, wgpu::TextureFormat::RGBA8Unorm);
  if (!s.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  gr::create_lights(d, s.lights);
  s.frame = gr::frame_group(d, s.layout, s.uniforms, s.sky, s.lights.buffer);
  gr::create_hiz_targets(d, s.hiz, s.targets);
  gr::bind_beam_targets(d, s.beams, s.targets);
  s.post_group = gr::post_group(d, s.post, s.targets.hdr_view);
  const std::vector<gr::Surface> surf = surfaces();
  gr::create_family(d, s.ip, s.hall, "gpu-detail.hall", meshes(hall), std::span(surf), 4);
  gr::bind_family_hiz(d, s.ip, s.hall, s.hiz);
  s.light = gr::instance_light_group(d, s.ip, s.terrain);
  s.rec.init(d, "gpu-detail.timer", 16);
  s.out = ge::gpu::create_target(d, "gpu-detail.final", w, h);
  return true;
}

// A detail_view camera (hall metres, its vertical field in degrees) as the renderer's view.
gr::FrameView view_of(const dv::Cam& cam) {
  const double dx = cam.target.x - cam.eye.x, dy = cam.target.y - cam.eye.y,
               dz = cam.target.z - cam.eye.z;
  gr::FrameView v;
  v.eye[0] = kCx + cam.eye.x;
  v.eye[1] = cam.eye.y;
  v.eye[2] = kCz + cam.eye.z;
  v.heading = libm::atan2(dx, dz);
  v.pitch = libm::atan2(dy, std::sqrt(dx * dx + dz * dz));
  v.fov_y = cam.fov_deg * kPi / 180;
  v.near_m = 0.05;
  v.sun_elevation = 0.75;  // a high sun over the open side and the right wall, as the CPU's key
  v.sun_azimuth = 3.5;
  v.altitude_m = 300;
  v.time_s = kNow;
  return v;
}

// The warm lamp the CPU's view hangs in the hall, as a light.
std::vector<gr::LocalLight> lamps() {
  gr::LocalLight l;
  l.position[0] = kCx - 2.0;
  l.position[1] = 3.2;
  l.position[2] = kCz + 7.0;
  l.colour[0] = 1.0f;
  l.colour[1] = 0.72f;
  l.colour[2] = 0.45f;
  l.candela = 900;
  l.range_m = 14;
  l.radius_m = 0.2f;
  return {l};
}

struct Timed {
  gl::Picture pic;
  double burns_ms = 0;
};

Timed draw(ge::gpu::Device& d, Scene& s, const gr::FrameView& v,
           std::span<const gr::BurnVertex> burns) {
  gr::Instance in;
  in.position[0] = kCx;
  in.position[2] = kCz;
  const std::vector<gr::Instance> hall = {in};
  const std::vector<gr::LocalLight> lights = lamps();
  s.rec.begin_frame(d);
  gr::set_instances(d, s.hall, 0, hall);
  gr::fill_uniforms(s.staged, v, s.w, s.h);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  gr::prepare_terrain(d, s.terrain, v);
  gr::prepare_family(d, s.hall, v, s.h, false);
  gr::prepare_lights(d, s.lights, lights, v, s.w, s.h);
  gr::prepare_beams(d, s.beams, {}, burns, v, gr::kHotEmberCd);
  gr::InstanceFamily* families[] = {&s.hall};
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  gr::encode_terrain_cull(s.terrain, s.pipelines, s.rec, e, s.frame);
  gr::encode_instances_cull(families, s.ip, s.pipelines, s.rec, e, s.frame, false);
  gr::encode_terrain_horizon(s.terrain, s.pipelines, s.rec, e);
  gr::encode_terrain_depth(s.terrain, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_instances_depth(families, s.ip, s.pipelines, s.rec, e, s.targets, s.frame, s.light,
                             false);
  gr::encode_hiz(s.hiz, s.pipelines, s.rec, e);
  gr::encode_instances_cull(families, s.ip, s.pipelines, s.rec, e, s.frame, true);
  gr::encode_instances_depth(families, s.ip, s.pipelines, s.rec, e, s.targets, s.frame, s.light,
                             true);
  gr::encode_terrain(s.terrain, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_instances(families, s.ip, s.pipelines, s.rec, e, s.targets, s.frame, s.light);
  gr::encode_sky(s.sky, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_beams(s.beams, s.pipelines, s.rec, e, s.targets, s.frame);  // the marks
  gr::encode_post(s.post, s.pipelines, s.rec, e, s.frame, s.post_group, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.out);
  s.rec.wait(d);
  Timed out{gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba}, 0};
  if (s.rec.timed) {
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.name == "beams" && p.gpu_ms == p.gpu_ms) out.burns_ms = p.gpu_ms;
    }
  }
  return out;
}

// The CPU's picture of the same view (detail_view), the marks at their ages.
gl::Picture cpu_view(const gd::TriMesh& hall, const gd::DecalPool& pool,
                     const std::vector<dv::HallMark>& marks, const std::vector<int>& slots,
                     const dv::Cam& cam, int w, int h) {
  dv::Canvas c = dv::make_canvas(w, h, cam);
  dv::draw_mesh(c, hall, dv::hall_paint);
  for (size_t i = 0; i < marks.size(); ++i) {
    if (slots[i] < 0) continue;
    dv::draw_decal(c, gd::decal_verts(pool, static_cast<uint32_t>(slots[i])), marks[i].at.kind,
                   marks[i].at.variant, marks[i].age_s);
  }
  return dv::finish(c, kSky);
}

double mean_luma(const gl::Picture& p) {
  double sum = 0;
  for (size_t i = 0; i + 3 < p.rgba.size(); i += 4)
    sum += 0.2126 * p.rgba[i] + 0.7152 * p.rgba[i + 1] + 0.0722 * p.rgba[i + 2];
  return sum / static_cast<double>(std::max<size_t>(1, p.rgba.size() / 4));
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=640.");
    return;
  }
  // The hall bevelled and marked, once, in hall metres (the CPU's) and in the world (the GPU's).
  gd::BevelSpec spec;
  spec.radius_m = 0.05;
  const gd::TriMesh hall = dv::mesh_of(dv::bevelled(gd::test_hall().solids, spec));
  const gd::TriMesh world = in_world(hall);
  const gd::Receivers rec_hall = gd::bin_receivers(hall);
  const gd::Receivers rec_world = gd::bin_receivers(world);
  const std::vector<dv::HallMark> marks = dv::hall_fire_fight();
  gd::DecalPool pool_hall = gd::make_pool(kMarks), pool_world = gd::make_pool(kMarks);
  std::vector<int> slots;
  int placed = 0;
  for (const dv::HallMark& m : marks) {
    slots.push_back(gd::place_decal(pool_hall, rec_hall, m.at));
    gd::DecalAt at = m.at;
    at.at.x += kCx;
    at.at.z += kCz;
    at.now_s = kNow - m.age_s;
    placed += gd::place_decal(pool_world, rec_world, at) >= 0 ? 1 : 0;
  }
  std::vector<gr::BurnVertex> burns;
  gr::mark_burns(pool_world, kNow, {}, burns);
  lab.metric("hall-triangles", hall.triangles(), "count");
  lab.metric("decals-placed", placed, "count");
  lab.metric("burn-vertices", static_cast<double>(burns.size()), "count");

  auto device = ge::gpu::create_device({.label = "gpu-detail", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"hall", "close-ups"}, w, h);
    return;
  }
  auto s = std::make_unique<Scene>();
  if (!make_scene(*device, *s, hall, w, h)) {
    lab.fail("the hall's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }

  // THE HALL: the CPU's picture above, the GPU's below.
  double luma_gap = 0, burns_ms = 0;
  {
    const gl::Picture cpu = cpu_view(hall, pool_hall, marks, slots, dv::kHallCam,
                                     static_cast<int>(w), static_cast<int>(h));
    const Timed gpu = draw(*device, *s, view_of(dv::kHallCam), burns);
    burns_ms = gpu.burns_ms;
    luma_gap = std::fabs(mean_luma(cpu) - mean_luma(gpu.pic));
    gl::Picture sheet = gl::create_picture(static_cast<int>(w), static_cast<int>(h) * 2, kSky);
    paste(sheet, cpu, 0, 0);
    paste(sheet, gpu.pic, 0, static_cast<int>(h));
    dv::label(sheet, 6, 6, "CPU");
    dv::label(sheet, 6, static_cast<int>(h) + 6, "GPU");
    lab.shot({"hall",
              "THE HALL AFTER A FIRE FIGHT, CPU ABOVE, GPU BELOW",
              "The bevelled test hall with the detail-decals lab's marks: two scorches, nine "
              "bullet holes in the back wall, five round the left pillar, three splashes of "
              "blood. Above, the CPU's picture (per-pixel light, the stone's joints painted); "
              "below, the renderer on the software adapter (the materials flat, the sun and a "
              "warm lamp, the decals as the beams pass's burns).",
              "every mark in the same place on both; the bevels catching the light on both; the "
              "scorches dark, the holes small and dark, the blood red where fresh and brown "
              "where old",
              {}},
             sheet, Det::measured);
  }
  // THE CLOSE-UPS: each mark's corner, the CPU's on the top row, the GPU's on the bottom.
  {
    // One scene for every view (a second would build its pipelines after the load): the GPU's
    // close-ups drawn at the hall's size and shrunk, the CPU's drawn at the panel's.
    const int pw = static_cast<int>(w) / 2, ph = static_cast<int>(h) / 2;
    gl::Picture sheet = gl::create_picture(pw * 4, ph * 2, kSky);
    for (int k = 0; k < 4; ++k) {
      const dv::HallClose& cl = dv::kHallCloses[k];
      gl::Picture cpu = cpu_view(hall, pool_hall, marks, slots, cl.cam, pw, ph);
      gl::Picture gpu = gl::resized(draw(*device, *s, view_of(cl.cam), burns).pic, pw, ph);
      dv::label(cpu, 6, 6, std::string("CPU ") + cl.name);
      dv::label(gpu, 6, 6, std::string("GPU ") + cl.name);
      paste(sheet, cpu, pw * k, 0);
      paste(sheet, gpu, pw * k, ph);
    }
    lab.shot({"close-ups",
              "THE MARKS CLOSE UP, CPU ABOVE, GPU BELOW",
              "A scorch across a wall's foot, bullet holes across a pillar's facets, blood run "
              "over a step's rounded nose, holes in an ashlar wall: the CPU's picture on the top "
              "row, the renderer's on the bottom.",
              "on the GPU as on the CPU no mark floats past an edge or stops short at one; the "
              "holes keep their relief and the blood its run",
              {}},
             sheet, Det::measured);
  }
  lab.metric("cpu-gpu-luma-gap", luma_gap, "of 255", Det::measured);
  lab.metric("gpu.burns-ms", burns_ms, "ms", Det::measured);

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (burns.empty()) {
    lab.fail("the fight left no burn to draw",
             "Check detail_view's hall_fire_fight against the hall's faces. Skill: detail.");
  }
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above (each names its object's label). Skill: render.");
  }
  if (late != 0) {
    lab.fail("a pipeline was made after the load",
             "Add it to the pass's manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-detail",
    gl::LabKind::picture,
    "engine",
    "engine/render/marks.hpp, engine/detail/decals.hpp",
    "detail",
    "Does the renderer draw the bevelled test hall and its scorches, bullet holes and blood where "
    "the CPU's picture of it puts them?",
    {
        {"width", "960", "the hall's picture's width, px"},
        {"height", "540", "its height, px"},
    },
    "--width=128 --height=72",
    run,
};
GE_LAB(kSpec);

}  // namespace
