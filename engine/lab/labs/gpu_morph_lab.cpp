// LAB `gpu-morph`: MORPH MESHES (render/morph.hpp) on the software adapter: a runner built of
// boxes in code, animated by eight whole frames of a run (its limbs swung about the hips and
// shoulders, its body bobbing), its skin painted with two tinted regions (the shirt and the
// arms in region A, the trousers in B, each a ramp of steps so the shading is the skin's) and
// glowing eyes. Named views: four runners in four teams' colours on a yard by day; one runner's
// skin read sharp (the classic look) beside smooth; the run's frames and the frames drawn
// between them at quarter steps; the team at dusk with their eyes glowing; and a runner lit
// indoors by a game's own light (no sun or sky, an ambient and a shade from one side); and a
// runner WARPING in (MorphWarp) at four shares, as dust (dissolving head first, the cut turned to
// ash) and as a beam (pinched into a shimmering column, the cut burning); and a runner SEE-THROUGH
// (MorphDraw::alpha) at four shares, one frame and sixteen averaged; and its ground SHADOW
// (MorphDraw::flat); and CUT at a level (MorphDraw::cut), seen level and as the player's own body
// looked down at from the eyes on the neck (camera/own_body.hpp); and its parts shadowing each
// other from a game's own light (MorphDraw::self_shadow), off beside on. Checks: each team's shirt
// reads as its colour, the eyes glow at dusk, the in-between frame lies between its two frames, a
// warp gone draws nothing and one whole draws the plain runner, alpha 0 draws nothing and 1 the
// plain runner, no GPU error, no pipeline after the
// load. Measured: the pass's GPU time for 64 runners. Without an adapter it notes that, with grey
// cards.
//
// ge:summary Lab: morph meshes in team colours, sharp and smooth skins, frame blending, glow
// ge:keywords lab gpu morph morph-mesh vertex-animation frames blend tint team-colours
// ge:keywords player-colours skin sharp smooth glow indoor-light runner picture
// ge:keywords warp dissolve materialize spawn teleport burning-edge see-through alpha dither
// ge:keywords shadow flat-shadow level-cut own-body first-person-body self-shadow
// ge:skill render labs
// ge:test tests/render_morph_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "camera/own_body.hpp"
#include "core/heightfield.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/frame.hpp"
#include "render/morph.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/terrain.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace libm = ge::core::libm;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

// ── The runner, built in code ──

constexpr uint32_t kSkin = 64;
constexpr uint32_t kFrames = 8;

struct Rect {
  uint32_t x0, y0, x1, y1;
};
// The skin's regions.
constexpr Rect kShirt{0, 0, 24, 24}, kTrousers{24, 0, 40, 24}, kSleeve{40, 0, 52, 24},
    kFace{0, 24, 16, 40}, kHair{16, 24, 32, 40}, kBoot{32, 24, 40, 32};

struct Part {
  float centre[3];
  float half[3];
  float pivot[3];
  int swing;  // 0: none, +1 or -1: swung with the legs' phase, 2 or -2: with the arms'
  Rect front, other;
};

const Part kParts[] = {
    {{0, 1.15f, 0}, {0.22f, 0.3f, 0.12f}, {0, 0, 0}, 0, kShirt, kShirt},
    {{0, 1.62f, 0}, {0.12f, 0.14f, 0.12f}, {0, 0, 0}, 0, kFace, kHair},
    {{-0.11f, 0.47f, 0}, {0.09f, 0.38f, 0.09f}, {-0.11f, 0.85f, 0}, 1, kTrousers, kTrousers},
    {{0.11f, 0.47f, 0}, {0.09f, 0.38f, 0.09f}, {0.11f, 0.85f, 0}, -1, kTrousers, kTrousers},
    {{-0.11f, 0.05f, 0.04f}, {0.09f, 0.05f, 0.13f}, {-0.11f, 0.85f, 0}, 1, kBoot, kBoot},
    {{0.11f, 0.05f, 0.04f}, {0.09f, 0.05f, 0.13f}, {0.11f, 0.85f, 0}, -1, kBoot, kBoot},
    {{-0.3f, 1.13f, 0}, {0.07f, 0.29f, 0.07f}, {-0.3f, 1.4f, 0}, -2, kSleeve, kSleeve},
    {{0.3f, 1.13f, 0}, {0.07f, 0.29f, 0.07f}, {0.3f, 1.4f, 0}, 2, kSleeve, kSleeve},
};

// A face of a box: its normal and two axes with u x v = n.
struct Face {
  float n[3], u[3], v[3];
};
const Face kFaces[] = {
    {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
    {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
    {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
};

// x rotated by `a` (rad) about the x axis round `pivot`.
void swing(float p[3], const float pivot[3], double a) {
  const double c = libm::cos(a), s = libm::sin(a);
  const double y = p[1] - pivot[1], z = p[2] - pivot[2];
  p[1] = static_cast<float>(pivot[1] + c * y - s * z);
  p[2] = static_cast<float>(pivot[2] + s * y + c * z);
}

gr::MorphModel runner() {
  gr::MorphModel m;
  m.positions.resize(kFrames);
  m.normals.resize(kFrames);
  for (const Part& part : kParts) {
    for (const Face& f : kFaces) {
      const uint32_t base = static_cast<uint32_t>(m.uv.size() / 2);
      const Rect r = f.n[2] > 0 ? part.front : part.other;
      const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
      for (const auto& c : corners) {
        m.uv.push_back(static_cast<float>(c[0] < 0 ? r.x0 : r.x1) / static_cast<float>(kSkin));
        m.uv.push_back(static_cast<float>(c[1] < 0 ? r.y1 : r.y0) / static_cast<float>(kSkin));
        for (uint32_t k = 0; k < kFrames; ++k) {
          const double phase = 6.283185307179586 * k / kFrames;
          float p[3], n[3];
          for (int i = 0; i < 3; ++i) {
            p[i] = part.centre[i] + part.half[i] * (f.n[i] + c[0] * f.u[i] + c[1] * f.v[i]);
            n[i] = f.n[i];
          }
          if (part.swing != 0) {
            const double amp = part.swing == 1 || part.swing == -1 ? 0.6 : 0.5;
            const double sign = part.swing > 0 ? 1 : -1;
            const double a = sign * amp * libm::sin(phase);
            swing(p, part.pivot, a);
            const float zero[3] = {0, 0, 0};
            swing(n, zero, a);
          }
          p[1] += static_cast<float>(0.05 * std::abs(libm::sin(phase)));
          m.positions[k].insert(m.positions[k].end(), p, p + 3);
          m.normals[k].insert(m.normals[k].end(), n, n + 3);
        }
      }
      m.indices.insert(m.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
  }
  // The skin: the shirt shaded down its height with a light band across the chest, the trousers
  // and the sleeves shaded likewise, the face plain with two glowing eyes, hair and boots.
  m.skin.width = m.skin.height = kSkin;
  m.skin.rgba.assign(size_t{kSkin} * kSkin * 4, 0);
  m.skin.marks.assign(size_t{kSkin} * kSkin, gr::kMarkPlain);
  auto fill = [&](Rect r, uint8_t red, uint8_t green, uint8_t blue) {
    for (uint32_t y = r.y0; y < r.y1; ++y) {
      for (uint32_t x = r.x0; x < r.x1; ++x) {
        uint8_t* t = &m.skin.rgba[(size_t{y} * kSkin + x) * 4];
        t[0] = red;
        t[1] = green;
        t[2] = blue;
        t[3] = 255;
      }
    }
  };
  auto tint = [&](Rect r, uint8_t region, int top, int bottom, bool band) {
    for (uint32_t y = r.y0; y < r.y1; ++y) {
      for (uint32_t x = r.x0; x < r.x1; ++x) {
        int step =
            top + (bottom - top) * static_cast<int>(y - r.y0) / static_cast<int>(r.y1 - r.y0);
        if (band && y >= r.y0 + 8 && y < r.y0 + 11) step = 1;
        if (x == r.x0 || x + 1 == r.x1) step = step + 3 > 15 ? 15 : step + 3;  // the seams
        m.skin.marks[size_t{y} * kSkin + x] = static_cast<uint8_t>(region | step);
      }
    }
  };
  tint(kShirt, gr::kMarkTintA, 4, 11, true);
  tint(kTrousers, gr::kMarkTintB, 5, 13, false);
  tint(kSleeve, gr::kMarkTintA, 5, 10, false);
  fill(kFace, 214, 168, 136);
  fill(kHair, 74, 52, 36);
  fill(kBoot, 40, 38, 36);
  for (const uint32_t x : {4u, 5u, 10u, 11u}) {
    for (const uint32_t y : {30u, 31u}) {
      fill({x, y, x + 1, y + 1}, 255, 236, 140);
      m.skin.marks[size_t{y} * kSkin + x] = gr::kMarkGlow;
    }
  }
  return m;
}

// The teams: shirt and trousers.
struct Team {
  const char* name;
  float shirt[3], trousers[3];
};
const Team kTeams[] = {
    {"red", {0.62f, 0.05f, 0.04f}, {0.2f, 0.06f, 0.05f}},
    {"blue", {0.05f, 0.12f, 0.62f}, {0.08f, 0.08f, 0.2f}},
    {"green", {0.08f, 0.45f, 0.06f}, {0.32f, 0.26f, 0.12f}},
    {"gold", {0.7f, 0.45f, 0.03f}, {0.05f, 0.05f, 0.05f}},
};

// ── The scene ──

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
  gr::Morph morph;
  gr::Post post;
  gr::FrameRecorder rec;
  ge::core::Heightfield field;
  std::vector<uint8_t> albedo;
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
};

bool make_scene(ge::gpu::Device& d, Scene& s, uint32_t w, uint32_t h,
                const std::vector<gr::MorphModel>& models, const gr::TintRamps& ramps) {
  s.w = w;
  s.h = h;
  s.field = ge::core::create_heightfield(-64, -64, 1, 129, 129);
  s.albedo.resize(size_t{129} * 129 * 4);
  for (int r = 0; r < 129; ++r) {
    for (int c = 0; c < 129; ++c) {
      const size_t i = static_cast<size_t>(r) * 129 + static_cast<size_t>(c);
      const int m = ((c / 2 + r / 2) & 1) * 10 + ((c * 7 + r * 13) % 7) - 3;
      const uint8_t px[4] = {static_cast<uint8_t>(126 + m), static_cast<uint8_t>(118 + m),
                             static_cast<uint8_t>(104 + m), 255};
      std::memcpy(&s.albedo[i * 4], px, 4);
    }
  }
  s.targets = gr::create_targets(d, "gpu-morph", w, h);
  s.uniforms = gr::make_buffer(d, "gpu-morph.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  s.layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  gr::TerrainSource src;
  src.height = &s.field;
  src.albedo = &s.albedo;
  src.base_spacing = 1.0;
  src.levels = 6;
  gr::create_terrain(d, s.pipelines, s.terrain, src, s.layout);
  if (!gr::create_morph(d, s.pipelines, s.morph, s.layout, models, ramps)) return false;
  gr::create_post(d, s.pipelines, s.post, s.layout, wgpu::TextureFormat::RGBA8Unorm);
  if (!s.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  s.frame = gr::frame_group(d, s.layout, s.uniforms, s.sky);
  s.post_group = gr::post_group(d, s.post, s.targets.hdr_view);
  s.rec.init(d, "gpu-morph.timer", 12);
  s.out = ge::gpu::create_target(d, "gpu-morph.final", w, h);
  return true;
}

struct Timed {
  gl::Picture pic;
  double ms = 0;        // the morph pass on the GPU, NaN when not measured
  double self_ms = 0;   // the self-shadow tiles' pass on the GPU (0: none drawn)
  double frame_ms = 0;  // the whole frame on the GPU (a pass's own time can hold the last one's)
};

// `whole_figures`: the frame block marked as a pane's mirror of the figures (render/glass.hpp).
Timed draw(ge::gpu::Device& d, Scene& s, const gr::FrameView& v,
           const std::vector<gr::MorphDraw>& draws, bool whole_figures = false) {
  s.rec.begin_frame(d);
  gr::fill_uniforms(s.staged, v, s.w, s.h);
  if (whole_figures) s.staged.planes[5][3] = s.staged.eye_delta[3] = 1;  // 1 m before the pane
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  gr::prepare_terrain(d, s.terrain, v);
  gr::prepare_morph(d, s.morph, draws, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  gr::encode_terrain_cull(s.terrain, s.pipelines, s.rec, e, s.frame);
  gr::encode_terrain_horizon(s.terrain, s.pipelines, s.rec, e);
  gr::encode_terrain_depth(s.terrain, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_terrain(s.terrain, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_morph(s.morph, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_sky(s.sky, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_post(s.post, s.pipelines, s.rec, e, s.frame, s.post_group, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.out);
  s.rec.wait(d);
  Timed out{gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
            std::numeric_limits<double>::quiet_NaN()};
  if (s.rec.timed) {
    out.frame_ms = s.rec.stats.gpu_span_ms();
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.name == "morph") out.ms = p.gpu_ms;
      if (p.name == "morph.shadows") out.self_ms = p.gpu_ms;
    }
  }
  return out;
}

gr::FrameView eye(double x, double y, double z, double heading, double pitch, double sun_el) {
  gr::FrameView v;
  v.eye[0] = x;
  v.eye[1] = y;
  v.eye[2] = z;
  v.heading = heading;
  v.pitch = pitch;
  v.fov_y = 0.7;
  v.sun_elevation = sun_el;
  v.sun_azimuth = 2.4;
  v.altitude_m = 300;
  return v;
}

// A runner at (x, z) facing `heading`, at run phase `phase` (frames, any real), team `t`.
gr::MorphDraw runner_at(double x, double z, double heading, double phase, uint32_t t,
                        bool smooth = true) {
  gr::MorphDraw d;
  const double h = heading / 2;
  d.now.position[0] = x;
  d.now.position[2] = z;
  d.now.rotation[1] = static_cast<float>(libm::sin(h));
  d.now.rotation[3] = static_cast<float>(libm::cos(h));
  const double f = phase - kFrames * static_cast<double>(static_cast<int64_t>(phase / kFrames));
  d.now.frame_a = static_cast<uint32_t>(f);
  d.now.frame_b = (d.now.frame_a + 1) % kFrames;
  d.now.blend = static_cast<float>(f - d.now.frame_a);
  d.last = d.now;
  d.tint[0] = 2 * t;
  d.tint[1] = 2 * t + 1;
  d.smooth = smooth;
  return d;
}

// The mean colour of a picture's pixels inside a box (x0, y0, x1, y1).
void mean_rgb(const gl::Picture& p, int x0, int y0, int x1, int y1, double out[3]) {
  double sum[3] = {0, 0, 0};
  int n = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(p.width) + x) * 4;
      for (int k = 0; k < 3; ++k) sum[k] += p.rgba[i + static_cast<size_t>(k)];
      ++n;
    }
  }
  for (int k = 0; k < 3; ++k) out[k] = n > 0 ? sum[k] / n : 0;
}

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = static_cast<uint32_t>(lab.arg_num("height"));
  const std::vector<gr::MorphModel> models = {runner()};
  gr::TintRamps ramps;
  for (const Team& t : kTeams) {
    gr::ramp_from(ramps, t.shirt);
    gr::ramp_from(ramps, t.trousers);
  }
  lab.metric("runner.triangles", static_cast<double>(models[0].indices.size()) / 3, "count");
  lab.metric("runner.frames", kFrames, "count");
  auto device = ge::gpu::create_device({.label = "gpu-morph", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab,
                 {"teams", "sharp-smooth", "frames", "dusk", "indoor", "self-shadow", "warp",
                  "see-through", "cut", "own-body"},
                 w, h);
    return;
  }
  Scene s;
  if (!make_scene(*device, s, w, h, models, ramps)) {
    lab.fail("the morph pass's pipelines did not build or its skins did not fit",
             "Read the gpu: lines above. Skill: render.");
    return;
  }

  // Four teams in a row, facing the camera, mid-stride.
  std::vector<gr::MorphDraw> team;
  for (uint32_t t = 0; t < 4; ++t) {
    team.push_back(runner_at(-1.8 + 1.2 * t, 4, 3.141592653589793 - 0.35, 1.5 + 2 * t, t));
  }
  const gl::Picture day = draw(*device, s, eye(0, 1.3, -1.5, 0, -0.04, 0.7), team).pic;
  lab.shot({"teams",
            "FOUR TEAMS, ONE SKIN",
            "One runner's model and skin drawn four times by day, each in its team's two ramps "
            "(the shirt and sleeves region A, the trousers region B), at four points of the run.",
            "red, blue, green and gold shirts each shaded down the body with a light chest band; "
            "trousers darker; the faces and hair the same on all four",
            {{"view", "day, 4 m"}}},
           day, Det::measured);
  // Each shirt's colour, sampled at its chest: the team's own channel leads.
  for (uint32_t t = 0; t < 4; ++t) {
    double rgb[3];
    const int cx = static_cast<int>(w * (0.5 + (-1.8 + 1.2 * t) / 5.6 * 0.95));
    mean_rgb(day, cx - 2, static_cast<int>(h * 0.36), cx + 2, static_cast<int>(h * 0.42), rgb);
    lab.metric(std::string("teams.") + kTeams[t].name + ".red", rgb[0], "level", Det::measured);
    lab.metric(std::string("teams.") + kTeams[t].name + ".blue", rgb[2], "level", Det::measured);
  }

  // Sharp and smooth, close.
  {
    std::vector<gr::MorphDraw> two = {runner_at(-0.33, 1.6, 3.141592653589793, 2.0, 1, false),
                                      runner_at(0.33, 1.6, 3.141592653589793, 2.0, 1, true)};
    lab.shot({"sharp-smooth",
              "SHARP (LEFT) AND SMOOTH (RIGHT)",
              "The same runner close, its skin read sharp (each texel a square: the classic look) "
              "and smooth (bilinear between texels each resolved to its tint first).",
              "blocky texels on the left; soft gradients on the right with no colour fringe "
              "where the shirt meets the face",
              {{"view", "1.6 m"}}},
             draw(*device, s, eye(0, 1.3, 0, 0, -0.1, 0.7), two).pic, Det::measured);
  }

  // The run's frames and the frames between them: a quarter-step filmstrip from the side.
  {
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    for (int q = 0; q <= 8; ++q) {
      const double phase = 0.5 * q;
      const std::vector<gr::MorphDraw> one = {runner_at(0, 3, 1.5707963267948966, phase, 3)};
      gr::FrameView v = eye(-0.2, 1.0, 0, 0, -0.05, 0.7);
      pics.push_back(draw(*device, s, v, one).pic);
      names.push_back("FRAME " + fixed(phase, 2));
    }
    lab.shot({"frames",
              "THE RUN, FRAMES AND IN-BETWEENS",
              "One runner from the side at every half frame of its run: whole frames 0 to 4 and "
              "the frames blended half way between them on the GPU.",
              "the legs and arms swinging smoothly through each in-between, never jumping",
              {{"frames", "8 a cycle"}}},
             es::sheet_of(pics, names, 3), Det::measured);
  }

  // Dusk: the eyes glow.
  const gl::Picture dusk = draw(*device, s, eye(0, 1.5, 1.2, 0, -0.03, -0.07), team).pic;
  lab.shot({"dusk",
            "THE TEAMS AT DUSK",
            "The four runners after sunset, lit by the twilight sky: their glowing eye texels "
            "light themselves.",
            "dim figures, the shirts' colours still telling the teams apart, small bright eyes",
            {{"view", "dusk, 2.8 m"}}},
           dusk, Det::measured);

  // Indoors: no sun or sky, a game's own light.
  {
    std::vector<gr::MorphDraw> lit = {runner_at(0, 3, 3.141592653589793, 1, 0)};
    lit[0].outdoor = 0;
    for (int k = 0; k < 3; ++k) lit[0].ambient[k] = 0.15f;
    lit[0].shade[0] = 2.2f;
    lit[0].shade[1] = 1.6f;
    lit[0].shade[2] = 1.0f;
    lit[0].shade_dir[0] = 0.8f;
    lit[0].shade_dir[1] = 0.6f;
    lit[0].shade_dir[2] = 0;
    lab.shot({"indoor",
              "A RUNNER IN A GAME'S OWN LIGHT",
              "Outdoor share 0: no sun or sky on the runner, only an ambient and a warm shade "
              "from up and to the right, as a game samples its map's light where a figure "
              "stands.",
              "the runner's right side (screen left) warm and bright, its left side in a dim "
              "ambient; the ground still in daylight",
              {{"view", "3 m"}}},
             draw(*device, s, eye(0, 1.2, 0, 0, -0.03, 0.7), lit).pic, Det::measured);
  }

  // Its own shadow: the same light with the parts shadowing each other, off and on.
  {
    const auto lit_runner = [&](float self) {
      std::vector<gr::MorphDraw> one = {runner_at(0, 2.6, 3.141592653589793 - 0.7, 1.3, 2)};
      gr::MorphDraw& d = one[0];
      d.outdoor = 0;
      for (int k = 0; k < 3; ++k) d.ambient[k] = 0.12f;
      d.shade[0] = 2.4f, d.shade[1] = 1.9f, d.shade[2] = 1.3f;
      d.shade_dir[0] = 0.62f, d.shade_dir[1] = 0.55f, d.shade_dir[2] = 0.56f;
      d.self_shadow = self;
      return one;
    };
    const gr::FrameView v = eye(0, 1.1, 0, 0, -0.02, 0.7);
    const gl::Picture off = draw(*device, s, v, lit_runner(0)).pic;
    const gl::Picture on = draw(*device, s, v, lit_runner(1)).pic;
    // What the self-shadow changed: pixels darker by more than 8 levels, and any lighter.
    int darker = 0, lighter = 0;
    for (size_t i = 0; i + 3 < off.rgba.size(); i += 4) {
      int a = 0, b = 0;
      for (size_t k = 0; k < 3; ++k) a += off.rgba[i + k], b += on.rgba[i + k];
      darker += b + 24 < a ? 1 : 0;
      lighter += b > a + 6 ? 1 : 0;
    }
    lab.metric("self-shadow.darker-px", darker, "count", Det::measured);
    lab.metric("self-shadow.lighter-px", lighter, "count", Det::measured);
    lab.shot({"self-shadow",
              "ITS OWN SHADOW: OFF, ON",
              "One runner in a game's own light from up, right and in front (no sun or sky), "
              "drawn plain and with its parts shadowing each other from that light "
              "(MorphDraw::self_shadow 1): a tile of its depth seen from the light, read by each "
              "point.",
              "on the right: the far arm and leg in the body's shadow, the body's side darkened "
              "behind the near arm, the lit faces as bright as on the left, no speckle on them",
              {{"view", "2.6 m"}, {"tile", "128 texels"}}},
             es::sheet_of({off, on}, {"OFF", "ON"}, 2), Det::measured);
    if (darker == 0) {
      lab.fail("the self-shadow darkened no pixel of the runner",
               "Check that prepare_morph deals the draw a tile (deal_self_shadows), that "
               "encode_morph runs encode_morph_shadows and that morph.wgsl's self_lit reads the "
               "tile. Skill: render.");
    }
    if (lighter > 0) {
      lab.fail(std::to_string(lighter) + " pixels grew lighter with the self-shadow on",
               "self_lit must only take light away (morph.wgsl's fs_main). Skill: render.");
    }
  }

  // The warp: one runner coming into being, by share, in two looks: dust (the knobs at rest: the
  // band at the cut turned to ash) and a beam (pinched into a column, shimmering, a burning edge).
  {
    const auto warped = [&](float shown, bool beam) {
      std::vector<gr::MorphDraw> one = {runner_at(0, 4.2, 3.141592653589793 - 0.3, 1.5, 1)};
      gr::MorphWarp& wp = one[0].warp;
      wp.shown = shown;
      wp.low = 0;
      wp.high = 1.8f;
      if (beam) {
        wp.pinch = wp.shimmer = 1;
        wp.edge[0] = 0.5f, wp.edge[1] = 0.8f, wp.edge[2] = 1.6f;
      }
      return one;
    };
    const gr::FrameView v = eye(0, 1.1, 0, 0, 0.06, 0.5);
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    for (const bool beam : {false, true}) {
      for (const float shown : {0.2f, 0.45f, 0.7f, 0.9f}) {
        pics.push_back(draw(*device, s, v, warped(shown, beam)).pic);
        names.push_back(std::string(beam ? "BEAM " : "DUST ") + fixed(shown, 2));
      }
    }
    lab.shot({"warp",
              "A RUNNER WARPING IN",
              "MorphWarp's share rising, top row with the knobs at rest (DUST: the figure "
              "dissolving by a noise fixed to its body and its height, the head first in and the "
              "feet first out, the band at the cut turned grey as ash), bottom row with PINCH, "
              "SHIMMER and a burning EDGE (a BEAM: drawn into a shimmering column, the cut "
              "glowing). Leaving runs the same shares backwards.",
              "top: a ragged figure growing down from the head with a dark grey crumbling edge, "
              "whole by 0.9; bottom: a thin tall shimmering column with glowing blue flecks "
              "widening into the runner",
              {{"view", "4.2 m, day"}}},
             es::sheet_of(pics, names, 4), Det::measured);
    // Gone draws nothing; whole is the plain draw.
    const auto changed = [](const gl::Picture& a, const gl::Picture& b) {
      double n = 0;
      for (size_t i = 0; i < a.rgba.size(); ++i) n += a.rgba[i] != b.rgba[i] ? 1 : 0;
      return n;
    };
    const double gone =
        changed(draw(*device, s, v, warped(0, true)).pic, draw(*device, s, v, {}).pic);
    std::vector<gr::MorphDraw> plain = warped(1, true);
    plain[0].warp = gr::MorphWarp{};
    const double whole =
        changed(draw(*device, s, v, warped(1, true)).pic, draw(*device, s, v, plain).pic);
    // Read off the pictures, so measured like the teams' colours (a machine with no adapter has
    // none); the check below fails the run instead.
    lab.metric("warp.gone-changed", gone, "count", Det::measured);
    lab.metric("warp.whole-changed", whole, "count", Det::measured);
    if (gone != 0 || whole != 0) {
      lab.fail("a warp gone changed " + fixed(gone, 0) + " channels or one whole changed " +
                   fixed(whole, 0) + " against the plain runner",
               "warp_cut in morph.wgsl draws nothing at shown 0 and leaves shown 1 alone; compare "
               "it with morph.cpp's twin. Skill: render.");
    }
  }

  // See-through: a runner by share shown, one frame's ordered pattern on top and sixteen frames
  // averaged below (what the temporal resolve converges to; the pattern moves every frame).
  {
    const auto ghost = [&](float alpha) {
      std::vector<gr::MorphDraw> one = {runner_at(0, 4.2, 3.141592653589793 - 0.3, 1.5, 2)};
      one[0].alpha = alpha;
      return one;
    };
    gr::FrameView v = eye(0, 1.1, 0, 0, 0.06, 0.5);
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    const float kShares[] = {1.0f, 0.75f, 0.5f, 0.25f};
    for (const float a : kShares) {
      v.frame = 0;
      pics.push_back(draw(*device, s, v, ghost(a)).pic);
      names.push_back("ONE FRAME " + fixed(a, 2));
    }
    for (const float a : kShares) {
      std::vector<uint32_t> sum;
      gl::Picture mean;
      for (int k = 0; k < 16; ++k) {
        v.frame = static_cast<uint64_t>(k);
        const gl::Picture p = draw(*device, s, v, ghost(a)).pic;
        if (sum.empty()) {
          sum.assign(p.rgba.size(), 0);
          mean = p;
        }
        for (size_t i = 0; i < p.rgba.size(); ++i) sum[i] += p.rgba[i];
      }
      for (size_t i = 0; i < sum.size(); ++i)
        mean.rgba[i] = static_cast<uint8_t>((sum[i] + 8) / 16);
      pics.push_back(mean);
      names.push_back("16 FRAMES " + fixed(a, 2));
    }
    v.frame = 0;
    lab.shot({"see-through",
              "A RUNNER SEE-THROUGH",
              "MorphDraw::alpha falling from solid to a quarter: top, one frame, a share of the "
              "pixels left out by a 4 x 4 ordered pattern; bottom, sixteen frames with the pattern "
              "moved each frame, averaged as the temporal resolve does. Nothing is sorted or "
              "blended: the pixels drawn keep their depth.",
              "top: the runner solid, then finer and finer dotted screens of it; bottom: the "
              "runner solid, then a smooth ghost fading to faint with the snow showing through",
              {{"view", "4.2 m, day"}}},
             es::sheet_of(pics, names, 4), Det::measured);
    const auto changed = [](const gl::Picture& a, const gl::Picture& b) {
      double n = 0;
      for (size_t i = 0; i < a.rgba.size(); ++i) n += a.rgba[i] != b.rgba[i] ? 1 : 0;
      return n;
    };
    std::vector<gr::MorphDraw> plain = ghost(1);
    const double gone = changed(draw(*device, s, v, ghost(0)).pic, draw(*device, s, v, {}).pic);
    const double solid = changed(draw(*device, s, v, ghost(1)).pic, draw(*device, s, v, plain).pic);
    lab.metric("see-through.gone-changed", gone, "count", Det::measured);
    lab.metric("see-through.solid-changed", solid, "count", Det::measured);
    if (gone != 0 || solid != 0) {
      lab.fail("alpha 0 changed " + fixed(gone, 0) + " channels or alpha 1 changed " +
                   fixed(solid, 0) + " against the plain runner",
               "see_through_gone in morph.wgsl draws nothing at alpha 0 and everything at 1; "
               "check morph.cpp packs 1 - alpha into shade_dir[3]. Skill: render.");
    }
  }

  // See-through BLENDED (MorphSeeThrough::blend, ::thirds): what a look with no temporal resolve
  // draws, one frame each; the same at every frame number, and thirds at a half is blend at two
  // thirds.
  {
    const auto ghost = [&](float alpha) {
      std::vector<gr::MorphDraw> one = {runner_at(0, 4.2, 3.141592653589793 - 0.3, 1.5, 2)};
      one[0].alpha = alpha;
      return one;
    };
    gr::FrameView v = eye(0, 1.1, 0, 0, 0.06, 0.5);
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    const float kShares[] = {1.0f, 0.75f, 0.5f, 0.25f};
    for (const gr::MorphSeeThrough mode : {gr::MorphSeeThrough::blend, gr::MorphSeeThrough::thirds})
      for (const float a : kShares) {
        s.morph.see_through = mode;
        pics.push_back(draw(*device, s, v, ghost(a)).pic);
        names.push_back(std::string(mode == gr::MorphSeeThrough::blend ? "BLEND " : "THIRDS ") +
                        fixed(a, 2));
      }
    lab.shot({"see-through-blended",
              "A RUNNER BLENDED",
              "MorphDraw::alpha falling from solid to a quarter, blended over the snow in one "
              "frame: top by its alpha, bottom in thirds (over 2/3 solid, over 1/3 two thirds, "
              "else one third), as a look with no temporal resolve draws it.",
              "top: the runner solid, then a smooth ghost fading to faint; bottom: solid, solid, "
              "two-thirds and one-third ghosts, no dots anywhere",
              {{"view", "4.2 m, day"}}},
             es::sheet_of(pics, names, 4), Det::measured);
    const auto changed = [](const gl::Picture& a, const gl::Picture& b) {
      double n = 0;
      for (size_t i = 0; i < a.rgba.size(); ++i) n += a.rgba[i] != b.rgba[i] ? 1 : 0;
      return n;
    };
    s.morph.see_through = gr::MorphSeeThrough::blend;
    v.frame = 0;
    const gl::Picture at0 = draw(*device, s, v, ghost(0.5f)).pic;
    v.frame = 5;
    const double moved = changed(at0, draw(*device, s, v, ghost(0.5f)).pic);
    v.frame = 0;
    const gl::Picture two_thirds = draw(*device, s, v, ghost(2.0f / 3.0f)).pic;
    s.morph.see_through = gr::MorphSeeThrough::thirds;
    const double steps = changed(two_thirds, draw(*device, s, v, ghost(0.5f)).pic);
    s.morph.see_through = gr::MorphSeeThrough::dither;
    lab.metric("see-through.blend-moved", moved, "count", Det::measured);
    lab.metric("see-through.thirds-steps", steps, "count", Det::measured);
    if (moved != 0 || steps != 0) {
      lab.fail("a blended ghost changed " + fixed(moved, 0) + " channels between frames, or " +
                   "thirds at a half differs from blend at two thirds by " + fixed(steps, 0),
               "a blended draw must not dither (morph.wgsl's blend_alpha, shade_dir.w under 0) "
               "and morph_blend_alpha steps thirds; check prepare_morph. Skill: render.");
    }
  }

  // A shadow (MorphDraw::flat): the runner's black copy squashed onto the ground and leaning to
  // the side, half see-through, sixteen frames averaged; it only darkens the ground it lies on.
  {
    const std::vector<gr::MorphDraw> plain = {runner_at(0, 3.2, 1.5707963267948966, 1.5, 3)};
    std::vector<gr::MorphDraw> shaded = plain;
    gr::MorphDraw flat = plain[0];
    flat.flat = true;
    flat.flat_y = 0.01f;
    flat.flat_lean[0] = 0.7f;
    flat.alpha = 0.5f;
    shaded.push_back(flat);
    gr::FrameView v = eye(0, 2.4, 0, 0, -0.45, 0.7);
    const auto averaged = [&](const std::vector<gr::MorphDraw>& draws) {
      std::vector<uint32_t> sum;
      gl::Picture mean;
      for (int k = 0; k < 16; ++k) {
        v.frame = static_cast<uint64_t>(k);
        const gl::Picture p = draw(*device, s, v, draws).pic;
        if (sum.empty()) {
          sum.assign(p.rgba.size(), 0);
          mean = p;
        }
        for (size_t i = 0; i < p.rgba.size(); ++i) sum[i] += p.rgba[i];
      }
      for (size_t i = 0; i < sum.size(); ++i)
        mean.rgba[i] = static_cast<uint8_t>((sum[i] + 8) / 16);
      return mean;
    };
    const gl::Picture without = averaged(plain);
    const gl::Picture with = averaged(shaded);
    v.frame = 0;
    lab.shot({"shadow",
              "A RUNNER'S GROUND SHADOW",
              "MorphDraw::flat: the runner's copy squashed onto the ground, leaning 0.7 m across "
              "for each m of height, one flat black at half strength, sixteen frames averaged.",
              "a dark smear on the ground from the runner's feet off to the side, the ground "
              "showing through it, the runner itself unchanged",
              {{"view", "3.2 m, from above"}}},
             es::sheet_of({without, with}, {"NO SHADOW", "SHADOW"}, 2), Det::measured);
    double changed = 0, lighter = 0;
    for (size_t i = 0; i + 3 < with.rgba.size(); i += 4) {
      const int was = without.rgba[i] + without.rgba[i + 1] + without.rgba[i + 2];
      const int now = with.rgba[i] + with.rgba[i + 1] + with.rgba[i + 2];
      changed += now != was ? 1 : 0;
      lighter += now > was + 3 ? 1 : 0;
    }
    lab.metric("shadow.darkened", changed, "count", Det::measured);
    if (changed == 0 || lighter > 0) {
      lab.fail(
          "the shadow changed " + fixed(changed, 0) + " pixels and lightened " + fixed(lighter, 0),
          "flatten in morph.wgsl lays the copy on flat.x and the shell's colour draws it "
          "black; check morph.cpp packs flat. Skill: render.");
    }
  }

  // A level cut (MorphDraw::cut) and the own body (camera/own_body.hpp): a runner seen from the
  // side at the cut's height, whole and cut (nothing above the horizon may change); then the same
  // runner as the player's own body, looked down at from inside its head, cut, and from the eyes
  // carried forward and down on the neck, cut.
  {
    const auto changed_above = [](const gl::Picture& a, const gl::Picture& b, int rows) {
      double n = 0;
      for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < a.width; ++x) {
          const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(a.width) + x) * 4;
          int diff = 0;
          for (int k = 0; k < 3; ++k) diff += std::abs(a.rgba[i + k] - b.rgba[i + k]);
          n += diff > 6 ? 1 : 0;
        }
      }
      return n;
    };
    constexpr double kCut = 1.45;  // the runner's shoulders: its head and neck above
    const gr::FrameView side = eye(0, kCut, 0, 0, 0, 0.7);
    const gr::MorphDraw whole = runner_at(0, 3, 1.5707963267948966, 1.5, 0);
    gr::MorphDraw cut = whole;
    cut.cut = true;
    cut.cut_y = static_cast<float>(kCut);
    const gl::Picture empty = draw(*device, s, side, {}).pic;
    const gl::Picture uncut_side = draw(*device, s, side, {whole}).pic;
    const gl::Picture cut_side = draw(*device, s, side, {cut}).pic;
    lab.shot({"cut",
              "A LEVEL CUT",
              "MorphDraw::cut at 1.45 m, the runner's shoulders, seen level from that height: the "
              "head and anything else above the horizon left undrawn.",
              "left the whole runner; right the same runner with no head, its shoulders' top "
              "on the horizon line",
              {{"cut", "1.45 m"}, {"view", "3 m, level"}}},
             es::sheet_of({uncut_side, cut_side}, {"WHOLE", "CUT AT 1.45 M"}, 2), Det::measured);
    const int above = static_cast<int>(h) / 2 - 2;
    const double whole_above = changed_above(empty, uncut_side, above);
    const double cut_above = changed_above(empty, cut_side, above);
    const double mirrored_off =
        changed_above(uncut_side, draw(*device, s, side, {cut}, true).pic, static_cast<int>(h));
    lab.metric("cut.mirrored-off", mirrored_off, "count", Det::measured);
    if (mirrored_off > 0)
      lab.fail("a window's mirror shows the cut runner " + fixed(mirrored_off, 0) +
                   " pixels off the whole one",
               "fs_main in morph.wgsl leaves the cut out where in_mirror() says; check "
               "eye_delta's w in render/glass.cpp's turn_to_mirror. Skill: render.");
    lab.metric("cut.whole-above", whole_above, "count", Det::measured);
    lab.metric("cut.cut-above", cut_above, "count", Det::measured);
    if (whole_above == 0 || cut_above > 0) {
      lab.fail("above the cut the whole runner changed " + fixed(whole_above, 0) +
                   " pixels and the cut one " + fixed(cut_above, 0),
               "fs_main in morph.wgsl discards a fragment whose `stood` is over cut.x; check "
               "morph.cpp packs cut relative to the eye. Skill: render.");
    }

    // The own body: the runner stands at the origin facing +z; the game's eye on its middle line,
    // 1.64 m up, looking 70 degrees down through a player's 90-degree lens; the body cut 0.17 m
    // under the eye (this runner has no neck: its head's box starts at 1.48 m).
    ge::camera::OwnBody body;
    body.hide_below_m = 0.17;
    const double stand = 1.64, pitch = -70 * 3.141592653589793 / 180;
    const double lens = ge::camera::fov_y_of(3.141592653589793 / 2);
    gr::MorphDraw own = runner_at(0, 0, 0, 2, 1);  // mid-stride
    own.cut = true;
    own.cut_y = static_cast<float>(stand - body.hide_below_m);
    gr::FrameView middle = eye(0, stand, 0, 0, pitch, 0.7);
    middle.fov_y = lens;
    const gl::Picture on_middle = draw(*device, s, middle, {own}).pic;
    const ge::core::Vec3 off = ge::camera::own_body_eye(body, 0, pitch);
    gr::FrameView neck = eye(off.x, stand + off.y, off.z, 0, pitch, 0.7);
    neck.fov_y = lens;
    const gl::Picture on_neck = draw(*device, s, neck, {own}).pic;
    const gl::Picture no_body = draw(*device, s, neck, {}).pic;
    lab.shot({"own-body",
              "THE OWN BODY, LOOKING DOWN",
              "The runner as the player's own body, cut 0.17 m under the eye, looked at 70 "
              "degrees down through a 90-degree lens: from the game's eye on the body's middle "
              "line, and from the eyes carried forward and down on the neck "
              "(camera/own_body.hpp).",
              "left the arms and both legs seen from straight over the body, as from a camera "
              "floating in its chest; right the chest's front along the bottom edge, the leg "
              "striding out ahead of it and its boot, seen from in front of the body as a person "
              "sees their own",
              {{"pitch", "-70 deg"},
               {"eye moved", fixed(off.z, 3) + " m ahead, " + fixed(-off.y, 3) + " m down"}}},
             es::sheet_of({on_middle, on_neck}, {"EYE ON THE MIDDLE LINE", "EYE ON THE NECK"}, 2),
             Det::measured);
    const double shown = changed_above(no_body, on_neck, static_cast<int>(h));
    lab.metric("own-body.share", shown / (double(w) * h), "share", Det::measured);
    if (shown < 0.05 * w * h) {
      lab.fail("from the neck the own body fills " + fixed(100 * shown / (double(w) * h), 1) +
                   "% of the view",
               "the cut must sit under the eye and the eye ahead of the chest; check "
               "own_body_eye and MorphDraw::cut. Skill: camera.");
    }
  }

  // The cost: 64 runners in a crowd.
  {
    std::vector<gr::MorphDraw> crowd;
    crowd.reserve(64);
    for (int i = 0; i < 64; ++i) {
      const int row = i / 8;
      crowd.push_back(runner_at(-6 + (i % 8) * 1.7, 6 + row * 1.8, 3.141592653589793, i * 0.37,
                                static_cast<uint32_t>(i % 4)));
    }
    double ms = 0;
    for (int k = 0; k < 3; ++k) ms = draw(*device, s, eye(0, 3, 0, 0, -0.2, 0.7), crowd).ms;
    lab.metric("crowd.morph-gpu-ms", ms, "ms", Det::measured);
    // The same crowd indoors with its own shadows: the tiles' pass and the draws reading them.
    for (gr::MorphDraw& d : crowd) {
      d.outdoor = 0;
      d.shade[0] = d.shade[1] = d.shade[2] = 2.0f;
      d.shade_dir[0] = 0.6f, d.shade_dir[1] = 0.64f, d.shade_dir[2] = 0.48f;
    }
    // The least of five frames each way, the same light: what the tiles and their reads add.
    const auto least = [&](float self) {
      for (gr::MorphDraw& d : crowd) d.self_shadow = self;
      Timed best;
      best.ms = best.self_ms = best.frame_ms = std::numeric_limits<double>::infinity();
      for (int k = 0; k < 5; ++k) {
        const Timed t = draw(*device, s, eye(0, 3, 0, 0, -0.2, 0.7), crowd);
        best.ms = std::min(best.ms, t.ms);
        best.self_ms = std::min(best.self_ms, t.self_ms);
        best.frame_ms = std::min(best.frame_ms, t.frame_ms);
      }
      return best;
    };
    const Timed plain_light = least(0), self_light = least(1);
    lab.metric("crowd.indoor.morph-gpu-ms", plain_light.ms, "ms", Det::measured);
    lab.metric("crowd.self-shadow.morph-gpu-ms", self_light.ms, "ms", Det::measured);
    lab.metric("crowd.self-shadow.tiles-gpu-ms", self_light.self_ms, "ms", Det::measured);
    lab.metric("crowd.indoor.frame-gpu-ms", plain_light.frame_ms, "ms", Det::measured);
    lab.metric("crowd.self-shadow.frame-gpu-ms", self_light.frame_ms, "ms", Det::measured);
  }

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above. Skill: render.");
  }
  if (late != 0) {
    lab.fail(std::to_string(late) + " pipelines made after the load",
             "Every pipeline belongs in create_morph. Skill: render.");
  }
}

const gl::LabSpec kSpec{
    "gpu-morph",
    gl::LabKind::picture,
    "engine",
    "engine/render/morph.hpp",
    "render",
    "Do vertex-animated models draw in their teams' colours, sharp or smooth, blend smoothly "
    "between their frames, glow where their skin says, take a game's own light, warp in, and "
    "show see-through, and cut at a level for the player's own body?",
    {
        {"width", "640", "each view's width, px"},
        {"height", "360", "each view's height, px"},
    },
    "--width=160 --height=90",
    run,
};
GE_LAB(kSpec);

}  // namespace
