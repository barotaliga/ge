// THE EXPLOSION LABS' SCENE (shared by `gpu-explosion` and `gpu-muzzle`): a flat dirt yard with a
// wall across its far side, drawn under the sky with the particles and the explosions' pass
// (blasts and muzzle flames) on a device of its own, read back as a picture with the pass's own
// GPU time; a still settled over frames as the TAA resolve settles it; sheets of pictures.
// Every frame each blast's flash is handed to the local lights (render/explosions.hpp's
// `flash_lights`), so the fire lights the yard and the wall round it, and each blast off a surface
// has its scorch pressed onto the yard's floor or the wall's face with engine/detail's decals
// (render/marks.hpp), drawn as the beams pass's burns, soot from the moment the blast went off.
//
// ge:summary The explosion labs' scene: the yard, the sky, particles, explosions, timed draws
// ge:keywords lab explosion muzzle scene yard make_scene draw settled sheet_of gpu-explosion
// ge:keywords gpu-muzzle
// ge:skill render labs
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "core/heightfield.hpp"
#include "detail/decals.hpp"
#include "detail/receivers.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/beams.hpp"
#include "render/casings.hpp"
#include "render/explosion.hpp"
#include "render/explosions.hpp"
#include "render/frame.hpp"
#include "render/gas_globe.hpp"
#include "render/gather.hpp"
#include "render/glob.hpp"
#include "render/lights.hpp"
#include "render/marks.hpp"
#include "render/orb.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/splat.hpp"
#include "render/strands.hpp"
#include "render/strikes.hpp"
#include "render/swipe.hpp"
#include "render/terrain.hpp"
#include "render/tether.hpp"

namespace ge::lab::explosion_scene {

namespace gl = ge::lab;
namespace gr = ge::render;
using ge::lab::water_scene::paste;

// THE YARD: 256 m of flat dirt on 1 m cells, a wall 4 m high across it at z = 140.
constexpr double kMid = 128, kWallZ = 140, kWallH = 4;

inline float yard(double, double z) { return z >= kWallZ ? static_cast<float>(kWallH) : 0.0f; }
// The marks a frame can hold: one a blast the labs set off at once, and room over.
constexpr uint32_t kYardMarks = 40;

// The yard's surfaces as the decals' receivers: the floor up to the wall and the wall's face, the
// heightfield's own step from its last row of floor to its first of wall (a 1 m cell's slope).
inline ge::detail::TriMesh yard_faces() {
  ge::detail::TriMesh m;
  const auto quad = [&](ge::detail::Vec3 a, ge::detail::Vec3 b, ge::detail::Vec3 c,
                        ge::detail::Vec3 d, uint16_t tag) {
    const auto base = static_cast<uint32_t>(m.pos.size());
    m.pos.insert(m.pos.end(), {a, b, c, d});
    m.idx.insert(m.idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    m.tag.insert(m.tag.end(), {tag, tag});
  };
  const double z0 = kWallZ - 1;
  quad({0, 0, 0}, {0, 0, z0}, {256, 0, z0}, {256, 0, 0}, 0);                      // the floor, up
  quad({0, 0, z0}, {0, kWallH, kWallZ}, {256, kWallH, kWallZ}, {256, 0, z0}, 1);  // the wall
  return m;
}

struct Scene {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  ::ge::render::FrameGroup frame;  // group 0, and its parts for the passes that read few
  wgpu::BindGroup post_group;
  gr::Sky sky;
  gr::Terrain terrain;
  gr::Particles particles;
  gr::Explosions explosions;
  gr::Lights lights;
  gr::Beams beams;  // the marks' burns
  gr::Orbs orbs;    // energy balls, and those in the air now
  std::vector<gr::Orb> balls;
  gr::Globs globs;  // living projectiles, and those in the air now
  std::vector<gr::Glob> thrown;
  gr::Splats splats;    // where they landed
  gr::Swipes swipes;    // swung edges
  gr::Gathers gathers;  // wind-ups, and those going on now
  std::vector<gr::Gather> charging;
  gr::Tethers tethers;  // tongues and cables, and those out now
  std::vector<gr::Tether> held;
  gr::Strands strands;   // trails, for the labs that lay any
  gr::Strikes strikes;   // rounds' hits, for the labs that add any
  gr::Casings casings;   // spent cases, likewise
  gr::GasGlobes globes;  // blasts under water, likewise
  gr::Post post;
  gr::FrameRecorder rec;
  ge::core::Heightfield field;
  std::vector<uint8_t> albedo;
  ge::detail::TriMesh faces;
  ge::detail::Receivers receivers;  // points into `faces`
  ge::detail::DecalPool marks = ge::detail::make_pool(kYardMarks);
  std::vector<gr::LocalLight> lamps;  // this frame's flashes
  std::vector<gr::BurnVertex> burns;  // this frame's marks
  // Marks a view lays before any blast goes off (blood on the floor), pressed under the scorches.
  std::vector<ge::detail::DecalAt> stains;
  uint32_t flashes = 0, marked = 0;  // the last frame's lights and marks
  bool flash = true;                 // the blasts' flashes handed to the lights (a lab's own)
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
};

inline bool make_scene(ge::gpu::Device& d, Scene& s, uint32_t w, uint32_t h, uint32_t steps,
                       uint32_t coarse_from = gr::ExplosionSettings{}.coarse_from[0]) {
  s.w = w;
  s.h = h;
  s.field = ge::core::create_heightfield(0, 0, 1, 257, 257);
  s.albedo.resize(size_t{257} * 257 * 4);
  for (int r = 0; r < 257; ++r) {
    for (int c = 0; c < 257; ++c) {
      const size_t i = static_cast<size_t>(r) * 257 + static_cast<size_t>(c);
      s.field.data[i] = yard(c, r);
      // Packed dirt, a little mottled; the wall a pale stone.
      const bool wall = r >= kWallZ - 1;
      const int m = ((c * 7 + r * 13) % 9) - 4;
      const uint8_t px[4] = {static_cast<uint8_t>((wall ? 168 : 118) + m),
                             static_cast<uint8_t>((wall ? 160 : 98) + m),
                             static_cast<uint8_t>((wall ? 146 : 76) + m), 255};
      std::memcpy(&s.albedo[i * 4], px, 4);
    }
  }
  s.targets = gr::create_targets(d, "gpu-explosion", w, h);
  s.uniforms = gr::make_buffer(d, "gpu-explosion.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  s.layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  gr::TerrainSource src;
  src.height = &s.field;
  src.albedo = &s.albedo;
  src.base_spacing = 1.0;
  src.levels = 7;
  gr::create_terrain(d, s.pipelines, s.terrain, src, s.layout);
  gr::create_particles(d, s.pipelines, s.particles, s.layout, s.terrain, {.capacity = 4096});
  gr::create_explosions(d, s.pipelines, s.explosions, s.layout,
                        {.steps = steps, .coarse_from = {coarse_from, 2400, 3600}});
  gr::create_lights(d, s.lights);
  gr::create_beams(d, s.pipelines, s.beams, s.layout, gr::mark_beam_settings(kYardMarks));
  gr::create_strikes(d, s.pipelines, s.strikes, s.layout);
  gr::create_casings(d, s.pipelines, s.casings, s.layout);
  gr::create_globes(d, s.pipelines, s.globes, s.layout);
  gr::create_strands(d, s.pipelines, s.strands, s.layout);
  gr::create_orbs(d, s.pipelines, s.orbs, s.layout);
  gr::create_globs(d, s.pipelines, s.globs, s.layout);
  gr::create_splats(d, s.pipelines, s.splats, s.layout);
  gr::create_swipes(d, s.pipelines, s.swipes, s.layout);
  gr::create_gathers(d, s.pipelines, s.gathers, s.layout);
  gr::create_tethers(d, s.pipelines, s.tethers, s.layout);
  gr::create_post(d, s.pipelines, s.post, s.layout, wgpu::TextureFormat::RGBA8Unorm);
  if (!s.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  s.frame = gr::frame_group(d, s.layout, s.uniforms, s.sky, s.lights.buffer);
  gr::bind_particle_targets(d, s.particles, s.targets);
  gr::bind_explosion_targets(d, s.explosions, s.targets);
  gr::bind_beam_targets(d, s.beams, s.targets);
  gr::bind_strike_targets(d, s.strikes, s.targets);
  gr::bind_casing_targets(d, s.casings, s.targets);
  gr::bind_globe_targets(d, s.globes, s.targets);
  gr::bind_strand_targets(d, s.strands, s.targets);
  gr::bind_orb_targets(d, s.orbs, s.targets);
  gr::bind_glob_targets(d, s.globs, s.targets);
  gr::bind_splat_targets(d, s.splats, s.targets);
  gr::bind_swipe_targets(d, s.swipes, s.targets);
  gr::bind_gather_targets(d, s.gathers, s.targets);
  gr::bind_tether_targets(d, s.tethers, s.targets);
  s.faces = yard_faces();
  s.receivers = ge::detail::bin_receivers(s.faces, 8);  // s is not moved: the pointer holds
  s.post_group = gr::post_group(d, s.post, s.targets.hdr_view);
  s.rec.init(d, "gpu-explosion.timer", 24);
  s.out = ge::gpu::create_target(d, "gpu-explosion.final", w, h);
  return true;
}

inline gr::FrameView eye_at(double x, double y, double z, double pitch, double sun_el, double t,
                            uint64_t frame) {
  gr::FrameView v;
  v.eye[0] = x;
  v.eye[1] = y;
  v.eye[2] = z;
  v.pitch = pitch;
  v.fov_y = 1.0;
  v.sun_elevation = sun_el;
  v.sun_azimuth = 2.3;
  v.altitude_m = 300;
  v.time_s = t;
  v.frame = frame;
  return v;
}

struct Timed {
  gl::Picture pic;
  double ms = 0;        // the explosions pass on the GPU (its timestamps), else the frame's wall
  double frame_ms = 0;  // every pass on the GPU
  double span_ms = 0;   // the frame on the GPU, its first pass's start to its last's end
};

// The marks of `blasts` at `now_s`: the pool pressed afresh with each one's scorch that has gone
// off by then (in the order given), so the marks are a function of the blasts and the moment.
inline void mark_blasts(Scene& s, const std::vector<gr::Blast>& blasts, double now_s) {
  s.marks = ge::detail::make_pool(kYardMarks);
  for (const ge::detail::DecalAt& d : s.stains)
    if (d.now_s <= now_s) ge::detail::place_decal(s.marks, s.receivers, d);
  for (const gr::Blast& b : blasts)
    if (b.born_s <= now_s) gr::press_scorch(s.marks, s.receivers, b);
  gr::mark_burns(s.marks, now_s, {}, s.burns);
  s.marked = ge::detail::live_count(s.marks);
}

// One frame: the particles flown `dt` s first (births waiting go in), then the picture.
// The eye adapts to the flash at once (`FrameView::lamp_lux`, the flash's light on a face at the
// eye turned to it), as a camera's exposure would: the yard round a blast at night reads lit by
// it instead of blown out against the dark.
inline Timed draw(ge::gpu::Device& d, Scene& s, gr::FrameView v,
                  const std::vector<gr::Blast>& blasts, double dt,
                  std::span<const gr::MuzzleFire> fires = {}) {
  s.lamps.clear();
  if (s.flash) s.flashes = static_cast<uint32_t>(gr::flash_lights(blasts, v.time_s, s.lamps));
  v.lamp_lux = gr::lamp_lux_at(s.lamps, v.eye, v.time_s);
  s.rec.begin_frame(d);
  gr::fill_uniforms(s.staged, v, s.w, s.h);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  gr::prepare_terrain(d, s.terrain, v);
  gr::prepare_particles(d, s.particles, dt, v, s.w, s.h);
  gr::prepare_explosions(d, s.explosions, blasts, v, s.w, s.h, fires);
  gr::prepare_lights(d, s.lights, s.lamps, v, s.w, s.h);
  mark_blasts(s, blasts, v.time_s);
  gr::prepare_beams(d, s.beams, {}, s.burns, v, gr::kHotEmberCd);
  gr::prepare_strikes(d, s.strikes, v);
  gr::prepare_casings(d, s.casings, v);
  gr::prepare_globes(d, s.globes, v);
  gr::prepare_strands(d, s.strands, v);
  gr::prepare_orbs(d, s.orbs, s.balls, v);
  gr::prepare_globs(d, s.globs, s.thrown, v);
  gr::prepare_splats(d, s.splats, v);
  gr::prepare_swipes(d, s.swipes, v);
  gr::prepare_gathers(d, s.gathers, s.charging, v);
  gr::prepare_tethers(d, s.tethers, s.held, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  gr::encode_particles_sim(s.particles, s.pipelines, s.rec, e);
  gr::encode_terrain_cull(s.terrain, s.pipelines, s.rec, e, s.frame);
  gr::encode_terrain_horizon(s.terrain, s.pipelines, s.rec, e);
  gr::encode_terrain_depth(s.terrain, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_terrain(s.terrain, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_sky(s.sky, s.pipelines, s.rec, e, s.targets, s.frame);
  // The marks (blood, scorches) under everything see-through; a beam's ribbons over the smoke.
  gr::encode_beams(s.beams, s.pipelines, s.rec, e, s.targets, s.frame, gr::BeamParts::burns);
  if (s.strikes.live > 0) {
    gr::OverPass marks{s.rec, e, s.targets, "strikes.marks"};
    gr::draw_strike_marks(s.strikes, s.pipelines, marks, s.frame);
    marks.end();
    gr::OverPass flying{s.rec, e, s.targets, "strikes.flying"};
    gr::draw_strike_flying(s.strikes, s.pipelines, flying, s.frame);
    flying.end();
  }
  if (gr::splats_live(s.splats)) {
    gr::OverPass films{s.rec, e, s.targets, "splats.film"};
    gr::draw_splat_films(s.splats, s.pipelines, films, s.frame);
    films.end();
    gr::OverPass flying{s.rec, e, s.targets, "splats.thrown"};
    gr::draw_splat_thrown(s.splats, s.pipelines, flying, s.frame);
    flying.end();
  }
  if (s.globs.count > 0) {
    gr::OverPass flying{s.rec, e, s.targets, "globs"};
    gr::draw_globs(s.globs, s.pipelines, flying, s.frame);
    flying.end();
  }
  if (s.tethers.count > 0) {
    gr::OverPass lines{s.rec, e, s.targets, "tethers"};
    gr::draw_tethers(s.tethers, s.pipelines, lines, s.frame);
    lines.end();
  }
  if (gr::swipes_live(s.swipes)) {
    gr::OverPass air{s.rec, e, s.targets, "swipes"};
    gr::draw_swipes(s.swipes, s.pipelines, air, s.frame);
    air.end();
  }
  if (s.gathers.count > 0) {
    gr::OverPass light{s.rec, e, s.targets, "gathers"};
    gr::draw_gathers(s.gathers, s.pipelines, light, s.frame);
    light.end();
  }
  if (gr::globes_live(s.globes)) {
    gr::OverPass gas{s.rec, e, s.targets, "globes"};
    gr::draw_globes(s.globes, s.pipelines, gas, s.frame);
    gas.end();
  }
  if (gr::casings_live(s.casings)) {
    gr::OverPass brass{s.rec, e, s.targets, "casings"};
    gr::draw_casings(s.casings, s.pipelines, brass, s.frame);
    brass.end();
  }
  if (gr::strands_live(s.strands)) {
    gr::OverPass trails{s.rec, e, s.targets, "strands"};
    gr::draw_strands(s.strands, s.pipelines, trails, s.frame);
    trails.end();
  }
  if (s.orbs.count > 0) {
    gr::OverPass flying{s.rec, e, s.targets, "orbs"};
    gr::draw_orbs(s.orbs, s.pipelines, flying, s.frame);
    flying.end();
  }
  gr::encode_particles(s.particles, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_explosions(s.explosions, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_beams(s.beams, s.pipelines, s.rec, e, s.targets, s.frame, gr::BeamParts::ribbons);
  gr::encode_post(s.post, s.pipelines, s.rec, e, s.frame, s.post_group, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  const auto t0 = std::chrono::steady_clock::now();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.out);
  const auto t1 = std::chrono::steady_clock::now();
  s.rec.wait(d);
  Timed out{gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
            std::chrono::duration<double, std::milli>(t1 - t0).count(), 0};
  out.frame_ms = out.ms;
  if (s.rec.timed) {
    out.frame_ms = 0;
    out.ms = 0;
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.gpu_ms == p.gpu_ms) out.frame_ms += p.gpu_ms;  // NaN: not measured
      // At half size the march and its laying over the picture.
      if ((p.name == "explosions" || p.name == "explosions.up") && p.gpu_ms == p.gpu_ms)
        out.ms += p.gpu_ms;
      if (p.gpu_ms == p.gpu_ms && p.gpu_start_ms == p.gpu_start_ms)
        out.span_ms = std::max(out.span_ms, p.gpu_start_ms + p.gpu_ms);
    }
  }
  return out;
}

// The march's jitter averaged over `n` frames at one moment, as the TAA resolve settles a still.
inline gl::Picture settled(ge::gpu::Device& d, Scene& s, gr::FrameView v,
                           const std::vector<gr::Blast>& blasts, int n,
                           std::span<const gr::MuzzleFire> fires = {}) {
  std::vector<uint32_t> sum;
  gl::Picture first;
  for (int k = 0; k < n; ++k) {
    v.frame = static_cast<uint64_t>(k);
    const gl::Picture p = draw(d, s, v, blasts, 0, fires).pic;
    if (k == 0) {
      first = p;
      sum.assign(p.rgba.size(), 0);
    }
    for (size_t i = 0; i < p.rgba.size(); ++i) sum[i] += p.rgba[i];
  }
  for (size_t i = 0; i < sum.size(); ++i) first.rgba[i] = static_cast<uint8_t>(sum[i] / n);
  return first;
}

inline gl::Picture sheet_of(const std::vector<gl::Picture>& pics,
                            const std::vector<std::string>& labels, int cols) {
  const int tw = pics[0].width, th = pics[0].height;
  const int rows = (static_cast<int>(pics.size()) + cols - 1) / cols;
  gl::Picture sheet =
      gl::create_picture(cols * (tw + 8) + 8, rows * (th + 16) + 6, {250, 250, 248});
  for (size_t i = 0; i < pics.size(); ++i) {
    const int ox = 8 + static_cast<int>(i % static_cast<size_t>(cols)) * (tw + 8);
    const int oy = 4 + static_cast<int>(i / static_cast<size_t>(cols)) * (th + 16);
    gl::draw_text(sheet, ox, oy, labels[i], {24, 26, 32});
    paste(sheet, pics[i], ox, oy + 11);
  }
  return sheet;
}

// Pixels that differ between two pictures by more than a few levels.
inline int changed(const gl::Picture& a, const gl::Picture& b) {
  int n = 0;
  for (size_t i = 0; i + 3 < a.rgba.size(); i += 4) {
    int dl = 0;
    for (int c = 0; c < 3; ++c) dl = std::max(dl, std::abs(a.rgba[i + c] - b.rgba[i + c]));
    n += dl > 3 ? 1 : 0;
  }
  return n;
}

}  // namespace ge::lab::explosion_scene
