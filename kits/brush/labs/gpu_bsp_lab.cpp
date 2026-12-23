// LAB `gpu-bsp`: THE BSP RENDERER (kits/brush/app/bsp_draw.hpp) LOOKED AT: a classic map drawn
// three ways from the same eye: CLASSIC (its textures, lightmaps, warped liquids and its own sky),
// V2 WITH LIGHTMAPS (our sky and clouds through the sky faces, our water, lava and slime in the
// liquids), and V2 WITH REAL-TIME LIGHTS (the light entities as point lights with their flicker
// and cube shadows, the lava's glow, the sun and the sky's light through the sky faces). Each map
// also from above, its liquids, lights and the start marked, to choose views by.
//
// With `--pak=<file>` and `--maps=<a>,<b>` the maps are read out of a pack (the palette its
// gfx/palette.lmp); without, the brush plugin's sample fixture is drawn, so CI needs no game data.
// `--view=<map>:x,y,z,heading,pitch` (engine metres, degrees) adds a view; several by `;`.
//
// ge:summary Lab: a classic map drawn classic, v2 with lightmaps and v2 with real-time lights
// ge:keywords lab bsp brush renderer classic v2 sky liquids lava slime water point-light shadow
// ge:keywords before-after overview gpu-bsp
// ge:skill brush render labs
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/bsp_liquids.hpp"
#include "brush/app/bsp_sky.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/sky_moods.hpp"
#include "brush/labs/gpu_bsp_auto.hpp"
#include "brush/labs/gpu_bsp_views.hpp"
#include "brush/rebake.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/flame.hpp"
#include "render/frame.hpp"
#include "render/liquid.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/sky_style.hpp"
#include "render/water.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace ba = ge::brush::app;
namespace ls = ge::lab::liquid_scene;
using ge::brush::labs::auto_views;
using ge::brush::labs::moon_view;
using ge::brush::labs::overview;
using ge::brush::labs::parse_view;
using ge::brush::labs::split;
using ge::brush::labs::View;
using gl::Det;
constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180;

struct MapState {
  ba::Scene scene;
  ba::BspDraw bsp;
  gr::Water water;
  gr::Liquids liquids;
  ba::LiquidWorld world;
  ba::LiquidRows rows;
  gr::Flames flames;  // the fires' gas (bsp_flames.hpp), in v2
  std::vector<gr::Flame> fires;
  ba::SkyPick sky;  // the map's sky: picked by its sky texture, or --sky's type over that
  gr::FarLand far;  // the land round it (render/far_land.hpp), by --farland
};

struct Frame {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  ::ge::render::FrameGroup frame;  // group 0, and its parts for the passes that read few
  wgpu::BindGroup post_group;
  gr::Sky sky;
  gr::CloudPass clouds;
  gr::Bloom bloom;
  gr::Post post;
  gr::FrameRecorder rec;
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
};

// The sky of the views: the map's picked sky (its type, its hour, its moon, its wind and its
// layers at time `t`; bsp_sky.hpp's dress_sky), with --sun and --clouds over it when they are
// given (at night --clouds is the deck's cover, the scud's three quarters of it).
void dress(gr::FrameView& v, const ba::SkyPick& sky, const std::vector<double>& sun, double cover,
           double top_y, double t) {
  ba::SkyPick p = sky;
  if (sun.size() > 0) p.sun_elevation = sun[0];
  if (sun.size() > 1) p.sun_azimuth = sun[1];
  if (cover >= 0) {
    p.cover = cover;
    ba::set_cover(p, cover);
  }
  ba::dress_sky(v, p, top_y, t);
  v.altitude_m = 100;  // a level near the sea: the dust's colour reads its altitude
  v.fov_y = 1.25;
  v.near_m = 0.05;
}

gl::Picture draw(ge::gpu::Device& d, Frame& f, MapState& m, const gr::FrameView& v,
                 const ba::Options& o, double far_warm) {
  f.rec.begin_frame(d);
  gr::fill_uniforms(f.staged, v, f.w, f.h);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::prepare_sky(f.sky, v);
  ba::Options lit = o;  // the sky's light and tint the map's
  lit.sky_light = m.sky.sky_light;
  lit.sky_seen = m.sky.sky_seen;
  for (int k = 0; k < 3; ++k) lit.sky_tint[k] = m.sky.tint[k];
  lit.clear_air = ba::air_is_clear(f.staged);
  ba::prepare_bsp(d, m.bsp, v, lit);
  const bool v2 = o.mode == ba::Mode::v2;
  gr::prepare_far_land(d, m.far, v, far_warm, v2 && !o.pack_sky);
  for (auto& b : m.water.bodies) b.hidden = !v2;
  for (auto& b : m.liquids.bodies) b.hidden = !v2;
  ba::light_rooms(m.water, m.liquids, m.world, m.rows, o.minlight, o.brightness);
  gr::prepare_water(d, m.water, v);
  gr::prepare_liquid(d, m.liquids, v);
  m.fires.clear();
  if (v2) ba::bsp_fires(m.scene, v.time_s, o.brightness, m.fires);
  gr::prepare_flames(d, m.flames, m.fires, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(f.sky, f.pipelines, f.rec, e);
  ba::encode_bsp(m.bsp, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_far_land(m.far, f.pipelines, f.rec, e, f.targets, f.frame, false);
  gr::encode_sky(f.sky, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, v, f.staged);
  ba::encode_bsp_veil(m.bsp, f.pipelines, f.rec, e, f.targets);
  gr::encode_flames(m.flames, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_water(m.water, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_liquid(m.liquids, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_bloom(f.bloom, f.pipelines, f.rec, e, 0);
  gr::encode_post(f.post, f.pipelines, f.rec, e, f.frame, f.post_group, f.out.view);
  f.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, f.out);
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  const std::vector<double> sun =
      lab.arg("sun").empty() ? std::vector<double>{} : lab.arg_nums("sun");
  const double cover = lab.arg("clouds").empty() ? -1 : lab.arg_num("clouds");
  const double t = lab.arg_num("time");
  const std::vector<double> at_times =
      lab.arg("at").empty() ? std::vector<double>{} : lab.arg_nums("at");

  // ── The maps ──
  ba::Pack pack;
  std::vector<uint8_t> palette;
  std::vector<std::string> paths, names;
  if (!lab.arg("pak").empty()) {
    std::string err;
    if (!ba::read_pack(lab.arg("pak"), &pack, &err)) {
      lab.fail(err,
               "Pass --pak=<a pack file> holding maps/*.bsp and gfx/palette.lmp. Skill: brush.");
      return;
    }
    const auto pal = ba::pack_file(pack, "gfx/palette.lmp");
    palette.assign(pal.begin(), pal.end());
    for (const std::string& m : split(lab.arg("maps"), ',')) {
      paths.push_back("maps/" + m + ".bsp");
      names.push_back(m);
    }
  } else {
    std::vector<uint8_t> bytes;
    std::string err;
    ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes, &err);
    pack.bytes = bytes;
    pack.files.push_back({"maps/fixture.bsp", 0, uint32_t(bytes.size())});
    paths.push_back("maps/fixture.bsp");
    names.push_back("fixture");
  }
  if (palette.size() < 768) {
    palette.resize(768);
    for (int i = 0; i < 256; ++i)
      for (int k = 0; k < 3; ++k) palette[size_t(i) * 3 + size_t(k)] = uint8_t(i);
  }
  std::vector<std::unique_ptr<MapState>> maps;
  for (size_t i = 0; i < paths.size(); ++i) {
    auto m = std::make_unique<MapState>();
    std::string err;
    if (!ba::load_scene(pack, paths[i], palette, &m->scene, &err)) {
      lab.fail(paths[i] + ": " + err, "Check the map's name in the pack (--maps). Skill: brush.");
      return;
    }
    const ba::Scene& s = m->scene;
    gl::LabTable table{names[i] + ": what the map holds", {"what", "count"}, {}};
    const char* kinds[] = {"solid",      "sky",        "water",        "slime",
                           "lava",       "hidden",     "warped",       "teleport",
                           "glass",      "thin-glass", "warped-glass", "thin-warped-glass",
                           "water-fall", "slime-fall", "lava-fall"};
    static_assert(std::size(kinds) == ba::kKinds, "a name for every draw kind");
    for (int k = 0; k < ba::kKinds; ++k) {
      // A map with no windows (every map but the 38 family's) says nothing of them.
      if (k >= int(ba::kGlass) && s.counts[k] == 0) continue;
      table.rows.push_back({std::string(kinds[k]) + " triangles", std::to_string(s.counts[k])});
      lab.metric(names[i] + ".tris." + kinds[k], s.counts[k], "count");
    }
    table.rows.push_back({"liquid bodies", std::to_string(s.liquids.size())});
    table.rows.push_back({"lights", std::to_string(s.lights.size())});
    lab.metric(names[i] + ".bodies", double(s.liquids.size()), "count");
    lab.metric(names[i] + ".lights", double(s.lights.size()), "count");
    lab.table(table);
    gl::LabTable bodies{
        names[i] + ": the liquids' bodies", {"kind", "level m", "box m", "area m^2"}, {}};
    for (const ba::LiquidPatch& p : s.liquids) {
      bodies.rows.push_back({p.kind == ba::kLava    ? "lava"
                             : p.kind == ba::kSlime ? "slime"
                                                    : "water",
                             ls::fixed(p.level, 2),
                             ls::fixed(p.box[0], 1) + "," + ls::fixed(p.box[1], 1) + " .. " +
                                 ls::fixed(p.box[2], 1) + "," + ls::fixed(p.box[3], 1),
                             ls::fixed(p.area, 1)});
    }
    lab.table(bodies);
    lab.shot(
        {names[i] + "-above",
         names[i] + " from above",
         "The floors shaded by height, water blue, slime green, lava orange, the sky's "
         "ceilings outlined in blue, lights dots (flames orange), the start a red ring. Metres on "
         "the edges.",
         "Where the liquids and the open sky are, to pick views by.",
         {{"map", names[i]}}},
        overview(s, 900), Det::deterministic);
    maps.push_back(std::move(m));
  }

  // Each map's sky picked by its sky texture; --sky: one type for every map, or <map>:<type>
  // pairs, over the pick (its hour and light kept).
  for (size_t i = 0; i < maps.size(); ++i)
    maps[i]->sky = ba::pick_sky(maps[i]->scene.sky_colours, names[i]);
  for (const std::string& item : split(lab.arg("sky"), ',')) {
    const size_t colon = item.find(':');
    const std::string type = colon == std::string::npos ? item : item.substr(colon + 1);
    for (size_t i = 0; i < maps.size(); ++i) {
      if (colon != std::string::npos && names[i] != item.substr(0, colon)) continue;
      if (!ba::with_type(maps[i]->sky, type))
        lab.fail("--sky names no sky type: " + type,
                 "next: pick one of earth, dust, alien, hell, void, nebula, violet, ice, ash, "
                 "toxic (engine/render/sky_style.hpp).");
    }
  }
  // The classic night over each map's pick: auto where its sky texture is dark (the game's own
  // hour, bsp_sky.hpp's dark_sky), 1 every map, 0 none (the picked hour by day).
  if (lab.arg("night") != "0") {
    for (size_t i = 0; i < maps.size(); ++i)
      if (lab.arg("night") != "auto" || ba::dark_sky(maps[i]->sky))
        ba::night_over(maps[i]->sky, names[i]);
  }
  if (!lab.arg("adapt").empty()) {
    for (auto& m : maps) m->sky.adapt_cd = lab.arg_num("adapt");
  }
  if (!lab.arg("seen").empty()) {
    for (auto& m : maps) m->sky.sky_seen = lab.arg_num("seen");
  }
  if (!lab.arg("skylight").empty()) {
    for (auto& m : maps) m->sky.sky_light = lab.arg_num("skylight");
  }
  if (!lab.arg("cell").empty()) {
    for (auto& m : maps)
      for (ba::SkyLayer& l : m->sky.layers) l.cell = lab.arg_num("cell");
  }
  if (!lab.arg("tint").empty()) {
    const std::vector<double> tint = lab.arg_nums("tint");
    for (auto& m : maps)
      for (size_t k = 0; k < 3; ++k) m->sky.tint[k] = tint.size() > k ? tint[k] : 1;
  }
  for (size_t i = 0; i < maps.size(); ++i) lab.note(names[i] + "'s sky: " + maps[i]->sky.why);
  std::vector<View> views;
  for (size_t i = 0; i < maps.size(); ++i) {
    for (View& v : auto_views(maps[i]->scene, i, names[i])) views.push_back(v);
    // Under the night, the map's best view of its moon.
    View moon;
    if (moon_view(maps[i]->scene, maps[i]->sky, i, names[i], &moon)) views.push_back(moon);
  }
  for (const std::string& spec : split(lab.arg("view"), ';')) {
    View v;
    if (parse_view(spec, names, &v))
      views.push_back(v);
    else
      lab.fail("--view=" + spec +
                   " is not <map>:x,y,z,heading,pitch or <map>:x,y,z,sun|moon[,lens] with the map "
                   "in --maps",
               "next: write it as e.g. --view=start:20,-1,30,180,-15 and name its map in --maps.");
  }
  std::vector<std::string> ids;
  ids.reserve(views.size());
  for (const View& v : views) ids.push_back(v.id);

  auto device = ge::gpu::create_device({.label = "gpu-bsp", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    lab.note("No GPU adapter on this machine: no pictures.");
    for (const std::string& id : ids) {
      ls::placeholders(lab, {id.c_str()});
    }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  Frame f;
  f.w = w;
  f.h = h;
  f.targets = gr::create_targets(d, "gpu-bsp", w, h);
  f.uniforms =
      gr::make_buffer(d, "gpu-bsp.uniforms", sizeof(gr::FrameUniforms), wgpu::BufferUsage::Uniform);
  f.layout = gr::frame_layout(d);
  gr::create_sky(d, f.pipelines, f.sky, f.uniforms, f.layout);
  gr::create_clouds(d, f.pipelines, f.clouds, f.layout);
  gr::BloomSettings bs;
  bs.strength = 0.05;
  gr::create_bloom_pipelines(d, f.pipelines, f.bloom, bs);
  gr::PostSettings ps;
  ps.bloom = 0.05;
  gr::create_post(d, f.pipelines, f.post, f.layout, wgpu::TextureFormat::RGBA8Unorm, ps);
  ba::LiquidRows rows;
  ba::LiquidRows::Grime& g = rows.slime_grime;
  const auto knob = [&](const char* name, double* v) {
    if (!lab.arg(name).empty()) *v = lab.arg_num(name);
  };
  knob("murk", &g.murk);
  knob("scum", &g.scum);
  knob("grime", &g.grime);
  knob("debris", &g.debris);
  knob("film", &g.film);
  knob("bubbles", &g.bubbles);
  knob("glow", &g.glow);
  knob("lava-ropes", &rows.lava_ropes);
  knob("lava-rough", &rows.lava_rough);
  // The rebake (rebake.hpp): each map's light worked out again from its lights, a sun through its
  // sky faces and the open sky, before the renderer uploads it.
  const double far_warm = lab.arg_num("farland-warm");
  const bool rebaked = lab.arg_num("rebake") > 0;
  for (size_t i = 0; rebaked && i < maps.size(); ++i) {
    ba::Scene& s = maps[i]->scene;
    ge::brush::RebakeInput in;
    in.albedo = ba::texture_means(s);
    in.lights = ba::bake_lights(s, lab.arg_num("strength") > 0 ? lab.arg_num("strength") : 1);
    const std::vector<double> sd = lab.arg_nums("rebake-sun");  // azimuth, elevation, strength
    const double az = (sd.size() > 0 ? sd[0] : 135) * kDeg,
                 el = (sd.size() > 1 ? sd[1] : 50) * kDeg;
    ge::bake::Light sunl;
    sunl.kind = ge::bake::LightKind::sun;
    sunl.radius = 0.02;
    const double ce = ge::core::libm::cos(el);
    sunl.dir[0] = -ce * ge::core::libm::sin(az);
    sunl.dir[1] = -ge::core::libm::sin(el);
    sunl.dir[2] = -ce * ge::core::libm::cos(az);
    const double ss = sd.size() > 2 ? sd[2] : 1.0;
    sunl.colour[0] = ss;
    sunl.colour[1] = ss * 0.95;
    sunl.colour[2] = ss * 0.85;
    in.lights.push_back(sunl);
    const double sky = lab.arg_num("rebake-sky");
    in.sky[0] = float(sky * 0.8);
    in.sky[1] = float(sky * 0.9);
    in.sky[2] = float(sky);
    ge::brush::RebakeOptions ro;
    ro.luxel_m = lab.arg_num("rebake");
    ro.bake.samples = int(lab.arg_num("rebake-samples"));
    ro.bake.bounces = int(lab.arg_num("rebake-bounces"));
    ro.bake.light_samples = 4;
    ge::brush::Rebaked out;
    std::string err;
    const auto t0 = std::chrono::steady_clock::now();
    if (!ge::brush::rebake_map(s.map, in, ro, &out, &err)) {
      lab.fail(names[i] + ": " + err, "Pass a coarser --rebake luxel. Skill: brush.");
      return;
    }
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    lab.metric(names[i] + ".rebake.luxels", double(out.stats.luxels), "count");
    lab.metric(names[i] + ".rebake.filled", double(out.stats.filled), "count");
    lab.metric(names[i] + ".rebake.rays", double(out.stats.rays), "count");
    lab.metric(names[i] + ".rebake.atlas", double(out.width) * out.height, "luxels");
    lab.metric(names[i] + ".rebake.ms", ms, "ms", Det::measured);
    lab.metric(names[i] + ".rebake.bytes", double(ge::brush::write_rebaked(out).size()), "bytes");
    ba::attach_rebake(s, std::move(out));
  }
  // The load's pipelines timed from here to `finish`: each is compiled as it is added, on the
  // device's own threads, so this is the wall time a map's load waits on its shaders.
  // --looks: the sets of the world's pipelines the load makes. The lab's three ways are drawn
  // through the modern look's and the GL look's, so those two by default; `all` is a load that
  // makes the software look's too, and one set alone a game's load in that look.
  uint32_t looks = 0;
  for (const std::string& word : split(lab.arg("looks"), '+')) {
    if (word == "all")
      looks |= ba::kLooksAll;
    else if (word == "modern")
      looks |= ba::kLooksModern | ba::kLooksRays;
    else if (word == "gl")
      looks |= ba::kLooksGl;
    else if (word == "soft")
      looks |= ba::kLooksSoft;
    else
      lab.fail("--looks names no set of the world's pipelines: " + word,
               "next: all, or modern, gl and soft joined by + (brush/app/bsp_draw.hpp).");
  }
  const auto pipelines_t0 = std::chrono::steady_clock::now();
  for (auto& m : maps) {
    m->rows = rows;
    ba::create_bsp(d, f.pipelines, m->bsp, m->scene, f.layout, looks);
    gr::create_water(d, f.pipelines, m->water, f.layout);
    gr::create_liquid(d, f.pipelines, m->liquids, f.layout);
    gr::create_flames(d, f.pipelines, m->flames, f.layout);
    m->world = ba::liquid_world(m->scene, rows);
    ba::add_bsp_liquids(d, m->water, m->liquids, m->world, rows);
  }
  // Each map's far land: --farland's kind (auto: dealt to suit its sky), built and uploaded.
  for (size_t i = 0; i < maps.size(); ++i) {
    MapState& m = *maps[i];
    gr::create_far_land(d, f.pipelines, m.far, f.layout);
    bool known = true;
    const gr::FarLandKind* k = ba::far_land_for(m.sky, names[i], lab.arg("farland"), &known);
    if (!known)
      lab.fail("--farland names no far land: " + lab.arg("farland"),
               "next: auto, off or a kind of engine/render/far_land_kinds.cpp (alps, xeno ...).");
    if (k == nullptr) continue;
    const gr::FarSite site = ba::far_site_of(m.scene, names[i]);
    gr::set_far_land(d, m.far, *k, site, gr::build_far_land(*k, site));
    lab.note(names[i] + "'s far land: " + k->name + " (" + k->what + ")");
  }
  if (!f.pipelines.finish(d)) {
    lab.fail("the BSP renderer's pipelines did not build",
             "Read the gpu: lines above (kits/brush/app/*.wgsl). Skill: render.");
    return;
  }
  lab.metric(
      "load.pipelines.ms",
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - pipelines_t0)
          .count(),
      "ms", Det::measured);
  lab.metric("load.pipelines", double(d.pipelines_created), "pipelines", Det::measured);
  ge::gpu::end_load(d);
  if ((looks & (ba::kLooksModern | ba::kLooksGl)) != (ba::kLooksModern | ba::kLooksGl)) {
    lab.note(
        "--looks leaves out a set the views are drawn through: the load is timed, no view "
        "is drawn");
    return;
  }
  f.frame = gr::frame_group(d, f.layout, f.uniforms, f.sky);
  gr::bind_cloud_targets(d, f.clouds, f.targets);
  const wgpu::TextureView inputs[2] = {f.targets.hdr_view, f.targets.hdr_view};
  gr::create_bloom_targets(d, f.bloom, w, h, inputs);
  f.post_group = gr::post_group(d, f.post, f.targets.hdr_view, f.bloom.view);
  f.rec.init(d, "gpu-bsp.timer", 24);
  f.out = ge::gpu::create_target(d, "gpu-bsp.final", w, h);
  for (auto& m : maps) {
    ba::create_bsp_targets(d, m->bsp, f.targets);
    gr::create_water_targets(d, m->water, f.targets);
    gr::create_liquid_targets(d, m->liquids, f.targets);
    gr::bind_flame_targets(d, m->flames, f.targets);
  }

  // ── The views, three ways each, side by side ──
  struct Way {
    const char* label;
    ba::Options o;
  };
  std::vector<Way> ways(3);
  ways[0].label = "CLASSIC";
  ways[0].o.mode = ba::Mode::classic;
  ways[1].label = "V2: LIGHTMAPS, OUR SKY AND LIQUIDS";
  ways[1].o.mode = ba::Mode::v2;
  ways[1].o.lighting = ba::Lighting::lightmaps;
  ways[2].label = "V2: REAL-TIME LIGHTS";
  ways[2].o.mode = ba::Mode::v2;
  ways[2].o.strength = lab.arg_num("strength") > 0 ? lab.arg_num("strength") : 1;
  if (!lab.arg("shadowed").empty()) ways[2].o.shadowed = int(lab.arg_num("shadowed"));
  if (!lab.arg("most").empty()) ways[2].o.most = int(lab.arg_num("most"));
  if (lab.arg_num("brightness") > 0) {
    for (Way& way : ways) way.o.brightness = lab.arg_num("brightness");
  }
  if (!lab.arg("minlight").empty()) {
    for (Way& way : ways) way.o.minlight = lab.arg_num("minlight");
  }
  if (!lab.arg("bounce").empty()) {
    for (Way& way : ways) way.o.bounce = lab.arg_num("bounce");
  }
  for (Way& way : ways) {
    way.o.crisp = lab.arg_bool("crisp");
    way.o.portal_lights = lab.arg("portal-lights") != "0";
  }
  // The skies each view whose id holds --skies-on is drawn under too.
  std::vector<std::string> skies;
  {
    const std::string list = lab.arg("skies") == "all" ? [] {
      std::string every;
      for (const ba::SkyMood& m : ba::sky_moods())
        every += (every.empty() ? "" : ",") + std::string(m.name);
      return every;
    }()
                                                       : lab.arg("skies");
    size_t at = 0;
    while (!list.empty() && at <= list.size()) {
      size_t end = list.find(',', at);
      if (end == std::string::npos) end = list.size();
      skies.push_back(list.substr(at, end - at));
      at = end + 1;
    }
  }
  // The ladder: v2 lit in real time with neither the floor nor the bounce, then at each floor.
  std::vector<Way> ladder;
  std::vector<std::string> labels;  // the ladder's labels, alive while the ladder is drawn
  if (!lab.arg("ladder").empty()) {
    Way off = ways[2];
    off.o.minlight = 0;
    off.o.bounce = 0;
    labels.push_back("NO FLOOR, NO BOUNCE");
    ladder.push_back(off);
    const std::string& list = lab.arg("ladder");
    size_t at = 0;
    while (at <= list.size()) {
      size_t end = list.find(',', at);
      if (end == std::string::npos) end = list.size();
      // A rung: "<minlight>" or "<minlight>@<brightness>".
      Way w2 = ways[2];
      const std::string item = list.substr(at, end - at);
      const size_t sep = item.find('@');
      w2.o.minlight = std::strtod(item.substr(0, sep).c_str(), nullptr);
      if (sep != std::string::npos) w2.o.brightness = std::strtod(item.c_str() + sep + 1, nullptr);
      labels.push_back("MINLIGHT " + ls::fixed(w2.o.minlight, 2) + ", BRIGHTNESS " +
                       ls::fixed(w2.o.brightness, 1));
      ladder.push_back(w2);
      at = end + 1;
    }
    for (size_t i = 0; i < ladder.size(); ++i) ladder[i].label = labels[i].c_str();
  }
  for (const View& v : views) {
    if (!lab.arg("only").empty() && v.id.find(lab.arg("only")) == std::string::npos) continue;
    gr::FrameView fv;
    fv.eye[0] = v.eye[0];
    fv.eye[1] = v.eye[1];
    fv.eye[2] = v.eye[2];
    fv.heading = v.heading;
    fv.pitch = v.pitch;
    MapState& m = *maps[v.map];
    dress(fv, m.sky, sun, cover, m.scene.maxs[1], t);
    if (v.aimed) {
      gr::aim_at(fv, v.body);
      if (v.lens > 0) fv.fov_y = v.lens;
    }
    std::vector<gl::Picture> pics;
    pics.reserve(ways.size());
    for (const Way& way : ways) pics.push_back(draw(d, f, m, fv, way.o, far_warm));
    gl::Picture sheet = gl::create_picture(int(w) * 3 + 40, int(h) + 30, {250, 250, 248});
    for (size_t i = 0; i < pics.size(); ++i) {
      const int ox = 10 + int(i) * (int(w) + 10);
      gl::draw_text(sheet, ox, 6, ways[i].label, {24, 26, 32});
      ls::paste(sheet, pics[i], ox, 20);
    }
    lab.shot({v.id,
              v.title,
              v.caption + " Left: the classic look. Middle: v2 under our sky with our liquids, "
                          "lit by the lightmaps. Right: v2 lit in real time.",
              "The sky faces show our sky and clouds; the liquids are ours; the real-time lights "
              "throw shadows and the lava lights the walls.",
              {{"eye", ls::fixed(v.eye[0], 1) + "," + ls::fixed(v.eye[1], 1) + "," +
                           ls::fixed(v.eye[2], 1)},
               {"heading", ls::fixed(fv.heading / kDeg, 0)},
               {"pitch", ls::fixed(fv.pitch / kDeg, 0)}}},
             sheet, Det::measured);
    // The sequence: the same eye at each of --at's times, v2 lit in real time alone.
    for (const double at : at_times) {
      gr::FrameView tv = fv;
      dress(tv, m.sky, sun, cover, m.scene.maxs[1], at);
      if (v.aimed) {
        gr::aim_at(tv, v.body);
        if (v.lens > 0) tv.fov_y = v.lens;
      }
      if (lab.arg_bool("to-moon") && m.sky.night) {
        // Turned to the moon through a longer lens, the scud crossing it.
        tv.heading = m.sky.moon_azimuth * kDeg;
        tv.pitch = m.sky.moon_elevation * kDeg;
        tv.fov_y = 0.6;
      }
      lab.shot({v.id + "+" + ls::fixed(at, 2),
                v.title + " at " + ls::fixed(at, 2) + " s",
                v.caption + " V2 lit in real time, a frame of a sequence.",
                "The layers drift on the wind between frames, the scud fastest.",
                {{"t", ls::fixed(at, 2)}}},
               draw(d, f, m, tv, ways[2].o, far_warm), Det::measured);
    }
    if (rebaked) {
      // The rebake beside the file's lightmaps: flat, then with the textures' relief lit by the
      // light's direction.
      Way r3[3] = {ways[1], ways[1], ways[1]};
      r3[0].label = "V2: THE FILE'S LIGHTMAPS";
      r3[1].label = "V2: REBAKED, FLAT";
      r3[1].o.lighting = ba::Lighting::rebaked;
      r3[1].o.bump = 0;
      r3[2].label = "V2: REBAKED, RELIEF BY DIRECTION";
      r3[2].o.lighting = ba::Lighting::rebaked;
      r3[2].o.bump = lab.arg_num("bump");
      gl::Picture rs = gl::create_picture(int(w) * 3 + 40, int(h) + 30, {250, 250, 248});
      for (int i = 0; i < 3; ++i) {
        const int ox = 10 + i * (int(w) + 10);
        gl::draw_text(rs, ox, 6, r3[i].label, {24, 26, 32});
        ls::paste(rs, draw(d, f, m, fv, r3[i].o, far_warm), ox, 20);
      }
      lab.shot({v.id + "-rebaked",
                v.title + ", REBAKED",
                v.caption + " Left: v2 lit by the file's own lightmaps. Middle: the map's light "
                            "rebaked at finer luxels with coloured bounce. Right: the same rebake "
                            "with each texture's relief lit from the light's direction.",
                "Finer shadow edges and light bounced into corners in the middle; bricks and "
                "panels catching the lamps from their side on the right.",
                {{"rebake", lab.arg("rebake")}, {"bump", lab.arg("bump")}}},
               rs, Det::measured);
    }
    if (!skies.empty() && v.id.find(lab.arg("skies-on")) != std::string::npos) {
      // Each name a mood (sky_moods.hpp) or an air's type, four panes to a row.
      constexpr int kAcross = 4;
      const int n = int(skies.size()), across = std::min(n, kAcross);
      const int pane_w = int(w) + 10, pane_h = int(h) + 24;
      gl::Picture sheet_of = gl::create_picture(
          pane_w * across + 10, pane_h * ((n + across - 1) / across) + 6, {250, 250, 248});
      const ba::SkyPick picked = m.sky;
      for (int i = 0; i < n; ++i) {
        const std::string& name = skies[size_t(i)];
        m.sky = picked;
        if (const ba::SkyMood* mood = ba::mood_named(name)) {
          m.sky = ba::mood_over(picked, *mood);
        } else if (!ba::with_type(m.sky, name)) {
          lab.fail("--skies names no sky: " + name,
                   "next: all, a sky type, or one of " + ba::mood_list() + ".");
          continue;
        }
        if (lab.arg_bool("skies-facing")) m.sky.sun_azimuth = fv.heading / kDeg - 25;
        gr::FrameView sv = fv;
        dress(sv, m.sky, sun, cover, m.scene.maxs[1], t);
        const int ox = 10 + i % across * pane_w, oy = 20 + i / across * pane_h;
        std::string label = name;
        for (char& ch : label) ch = char(std::toupper(static_cast<unsigned char>(ch)));
        gl::draw_text(sheet_of, ox, oy - 14, label, {24, 26, 32});
        ls::paste(sheet_of, draw(d, f, m, sv, ways[1].o, far_warm), ox, oy);
        const double white = ba::white_of(f.staged, gr::read_sky_light(d, f.sky));
        lab.metric("sky." + name + ".white", white, "cd/m2", Det::measured);
        if (m.sky.white_cd > 0 && std::abs(white / m.sky.white_cd - 1) > 0.15)
          lab.fail("--skies: " + name + " is keyed to a white of " + ls::fixed(white, 1) +
                       " cd/m2, not its " + ls::fixed(m.sky.white_cd, 1),
                   "next: set its SkyMood::white (kits/brush/app/sky_moods.cpp) to what this lab "
                   "measures");
      }
      m.sky = picked;
      lab.shot({v.id + "-skies",
                v.title + ": the skies",
                v.caption + " V2 lit by the lightmaps under each sky named.",
                "Each sky shows through the sky faces, its hour and its cloud its own; the rooms "
                "keep their light.",
                {}},
               sheet_of, Det::measured);
    }
    if (!ladder.empty()) {
      std::vector<gl::Picture> rungs;
      rungs.reserve(ladder.size());
      for (const Way& way : ladder) rungs.push_back(draw(d, f, m, fv, way.o, far_warm));
      const int n = int(rungs.size());
      gl::Picture row = gl::create_picture(int(w) * n + 10 * (n + 1), int(h) + 30, {250, 250, 248});
      for (int i = 0; i < n; ++i) {
        const int ox = 10 + i * (int(w) + 10);
        gl::draw_text(row, ox, 6, ladder[size_t(i)].label, {24, 26, 32});
        ls::paste(row, rungs[size_t(i)], ox, 20);
      }
      lab.shot({v.id + "-ladder",
                v.title + ": the floor of light",
                v.caption + " V2 lit in real time: first with neither the floor nor the bounce, "
                            "then at each floor of light, the baked light bouncing at its share.",
                "The dark corners come up while the lit walls and the lamps' pools keep their "
                "light.",
                {}},
               row, Det::measured);
    }
    // The lights a real-time frame drew and shadowed.
    lab.metric(v.id + ".lights", double(m.bsp.frame_lights.size()), "count", Det::measured);
    lab.metric(v.id + ".shadowed", double(m.bsp.shadowed), "count", Det::measured);
    // The faces the last frame's cull drew (bsp_cull.hpp).
    const ba::CullStats cs = ba::read_bsp_cull(d, m.bsp.cull);
    lab.metric(v.id + ".faces", double(cs.chunks), "count", Det::measured);
    lab.metric(v.id + ".faces.drawn", double(cs.drawn), "count", Det::measured);
  }
  ls::checked(lab, int(d.errors.load()), int(d.pipelines_after_load));
}

const gl::LabSpec kSpec{
    "gpu-bsp",
    gl::LabKind::picture,
    "plugin:brush",
    "kits/brush/app/bsp_draw.hpp",
    "brush",
    "Does a classic map drawn by the v2 BSP renderer show our sky through its sky faces, our "
    "water, lava and slime in its liquids, and real-time lights with shadows, beside its classic "
    "look?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"pak", "", "a pack file holding maps/*.bsp and gfx/palette.lmp (none: the sample fixture)"},
     {"maps", "start", "the maps in the pack, comma separated, without maps/ and .bsp"},
     {"view", "",
      "more views: <map>:x,y,z,heading,pitch (m, degrees), or <map>:x,y,z,sun[,lens] and "
      "<map>:x,y,z,moon[,lens] aimed at the body; separated by ;"},
     {"sun", "", "the sun's elevation and azimuth, degrees (none: each map's picked sky's)"},
     {"clouds", "", "the heaps' cover, 0..1, 0 a clear sky (none: each map's picked sky's)"},
     {"night", "auto",
      "the classic night: auto over the maps whose sky texture is dark (the game's own hour), 1 "
      "over every map, 0 over none (the picked sky's hour by day)"},
     {"farland", "auto",
      "the land round each map seen over its walls: auto (dealt to suit its sky), off or a kind"},
     {"farland-warm", "0", "the far land's air warmer than its kind's, C"},
     {"seen", "",
      "the night sky as seen through the sky faces against the rooms (none: the night's)"},
     {"to-moon", "0", "the --at sequence turned to the moon through a longer lens (1: on)"},
     {"adapt", "",
      "the rooms' light the eye stays adapted to at night, cd/m^2 (none: the night's)"},
     {"at", "",
      "times to shoot each view at too, s, comma separated: v2 lit in real time, a sequence"},
     {"time", "20", "the views' time, s (the flicker, the liquids, the clouds)"},
     {"strength", "1", "the point lights' strength against the classic's"},
     {"shadowed", "48", "the lights that cast shadows (those in view first, nearest first)"},
     {"most", "160", "the lights a frame draws at most"},
     {"only", "", "draw only the views whose id holds this"},
     {"brightness", "2.0", "a lightmap's 1 against a white face under the open day"},
     {"minlight", "0.3", "v2's soft floor of light, the lightmaps' units (r_minlight)"},
     {"bounce", "0.35", "the baked light's share added to the real-time lights (r_bounce)"},
     {"murk", "1", "the slime's murk: 0 clearish, 1 murky, 2 opaque"},
     {"scum", "0.35", "the share of the slime a scum covers"},
     {"grime", "0.8", "the slime's grime, 0..1: silt and rot mottled over it"},
     {"debris", "1.5", "bits afloat on the slime a square metre"},
     {"film", "300", "the slime's oily sheen, nm (0 none)"},
     {"bubbles", "1.5", "the slime's bubbles a square metre a second"},
     {"glow", "0.4", "the slime's own green light, a share of the murky slime's"},
     {"lava-ropes", "0", "the ropy folds on the lava's crust, 0 none"},
     {"lava-rough", "0.7", "the lava crust's roughness (0.35 a glassy rind)"},
     {"sky", "",
      "the maps' sky types over their picked skies: one for all, or <map>:<type> pairs, comma "
      "separated (none: each picked by its sky texture)"},
     {"skylight", "",
      "the sky against the rooms for every map (r_skylight; none: each picked sky's)"},
     {"cell", "", "every layer's cells' span, a share of its kind's own (none: each map's dealt)"},
     {"tint", "", "the sky's tint for every map, r,g,b (none: each picked sky's)"},
     {"skies", "",
      "skies to draw the sky views under too: all the named ones (brush/app/sky_moods.hpp), or "
      "names and sky types, comma separated (e.g. sunset,ember,toxic)"},
     {"skies-facing", "0", "1: the sun of each of --skies a little left of where the view looks"},
     {"skies-on", "sky", "the views --skies draws: those whose id holds this"},
     {"crisp", "0", "v2's textures crisp, each texel a square (r_texfilter 0)"},
     {"portal-lights", "1", "the teleporters light their rooms (0: not)"},
     {"rebake", "0", "rebake each map's light at this luxel, m (0: no rebake; 0.25 a fine one)"},
     {"rebake-samples", "64", "the rebake's gather rays a luxel a pass"},
     {"rebake-bounces", "2", "the rebake's bounce passes"},
     {"rebake-sun", "135,50,1", "the rebake's sun: azimuth, elevation (degrees), strength"},
     {"rebake-sky", "0.35", "the rebake's open sky through the sky faces, the lightmaps' units"},
     {"bump", "0.012", "the relief from the textures' luminance, m (r_bump)"},
     {"looks", "modern+gl",
      "the sets of the world's pipelines the load makes: all, or modern, gl, soft joined by + "
      "(without modern and gl the load is timed and no view drawn)"},
     {"ladder", "",
      "rungs to draw each view at too, comma separated: <minlight> or <minlight>@<brightness>"}},
    "--width=160",
    run};
GE_LAB(kSpec);

}  // namespace
