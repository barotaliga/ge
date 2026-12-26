// LAB `gpu-bright-edges`: how smooth the edges of something very bright come out of each way the
// resolve makes a picture (engine/render/taa.hpp): as drawn, TAA-U, temporal FSR. The subject is
// worked out exactly (gpu_bright_edges.wgsl): a lit glass lamp, past white, behind a dark ring and
// bars, on a dim wall. Each picture is held against the TRUTH: the same frame drawn 64 times, each
// a part of a pixel aside, and averaged as the eye would, in the display's light.
//
// Drawn still (settled) and sliding, at full size and at half. The numbers:
//   edge-off   how far the edge pixels are from the truth, levels (root mean square)
//   steps      of the pixels an edge truly crosses, the share shown as one side or the other
//   glass-off  the same well inside the glass, where only its slow shading is: bands
//
// ge:summary Lab: a very bright lamp's edges behind dark bars, each resolve against the truth
// ge:keywords lab gpu taa temporal-fsr anti-aliasing edges stair-steps hdr bright lamp ringing
// ge:keywords banding contour supersample truth motion ghosting
// ge:skill render labs
// ge:test tests/render_draw_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/gpu_bright_edges.wgsl.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/frame.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/taa.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::paste;
using ge::lab::water_scene::placeholders;
using ge::lab::water_scene::view_at;
using gl::Det;

struct LampBlock {
  float at[4], moved[4], look[4];
};

// One device's pipelines and targets at one render scale.
struct Scene {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms, lamp;
  gr::FrameUniforms staged{};
  gr::FrameHistory history;
  wgpu::BindGroupLayout layout, lamp_layout;
  gr::FrameGroup frame;
  wgpu::BindGroup lamp_group, post_groups[2];
  gr::Sky sky;
  gr::Taa taa;
  gr::Post post;
  gr::FrameRecorder rec;
  ge::gpu::Target out;
  uint32_t p_lamp = 0;
  double scale = 1;
};

bool make_scene(ge::gpu::Device& d, Scene& s, uint32_t w, uint32_t h, double scale) {
  s.scale = scale;
  s.targets = gr::create_targets(d, "gpu-bright-edges", gr::taa_render_size(w, scale),
                                 gr::taa_render_size(h, scale));
  s.uniforms = gr::make_buffer(d, "gpu-bright-edges.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  s.layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.layout);
  gr::TaaSettings taa;
  taa.scale = scale;
  gr::create_taa(d, s.pipelines, s.taa, s.layout, taa);
  gr::PostSettings post;
  post.look.sharpen = 1;  // compiled in; its strength is set live
  gr::create_post(d, s.pipelines, s.post, s.layout, wgpu::TextureFormat::RGBA8Unorm, post);
  s.lamp_layout =
      gr::make_layout(d, "gpu-bright-edges.lamp", {gr::Slot::uniform}, wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      ge::gpu::create_shader(d, ge::wgsl::gpu_bright_edges, "gpu-bright-edges.lamp");
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = gr::kHdrFormat;
  colours[1].format = gr::kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = gr::kDepthFormat;
  depth.depthWriteEnabled = wgpu::OptionalBool::True;
  depth.depthCompare = wgpu::CompareFunction::Always;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "gpu-bright-edges.lamp";
  desc.layout = gr::make_pipeline_layout(d, "gpu-bright-edges.lamp", {s.layout, s.lamp_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  s.p_lamp = s.pipelines.add_render(d, desc);
  if (!s.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  s.frame = gr::frame_group(d, s.layout, s.uniforms, s.sky);
  gr::create_taa_targets(d, s.taa, s.targets, w, h);
  for (int k = 0; k < 2; ++k) s.post_groups[k] = gr::post_group(d, s.post, s.taa.history_views[k]);
  s.lamp = gr::make_buffer(d, "gpu-bright-edges.lamp", sizeof(LampBlock),
                           wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);
  s.lamp_group = gr::make_group(d, "gpu-bright-edges.lamp", s.lamp_layout, {s.lamp});
  s.rec.init(d, "gpu-bright-edges.timer", 9);
  s.out = ge::gpu::create_target(d, "gpu-bright-edges.final", w, h);
  return true;
}

struct Shot {
  double x = 0, y = 0;    // the lamp's centre, output px
  double vx = 0, vy = 0;  // moved since the last frame
  bool jitter = false;
};

gl::Picture draw(ge::gpu::Device& d, Scene& s, const LampBlock& look, const Shot& at,
                 uint64_t frame, bool read) {
  const double w = s.taa.width, h = s.taa.height;
  LampBlock b = look;
  b.at[0] = static_cast<float>(at.x);
  b.at[1] = static_cast<float>(at.y);
  b.at[3] = static_cast<float>(w / s.targets.width);
  b.moved[0] = static_cast<float>(at.vx);
  b.moved[1] = static_cast<float>(at.vy);
  b.moved[2] = static_cast<float>(1 / w);
  b.moved[3] = static_cast<float>(1 / h);
  d.queue.WriteBuffer(s.lamp, 0, &b, sizeof b);
  s.rec.begin_frame(d);
  gr::FrameView v = view_at(0, 2, 0, 0, 0, 0.6, 2.5, 0);
  v.frame = frame;
  double jitter[2] = {0, 0};
  if (at.jitter) gr::taa_jitter(frame, gr::taa_phases(s.scale), jitter);
  gr::fill_uniforms(s.staged, v, s.targets.width, s.targets.height, &s.history, jitter);
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  gr::prepare_sky(s.sky, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  {
    wgpu::RenderPassColorAttachment colours[2]{};
    colours[0].view = s.targets.hdr_view;
    colours[1].view = s.targets.motion_view;
    for (wgpu::RenderPassColorAttachment& c : colours) {
      c.loadOp = wgpu::LoadOp::Clear;
      c.storeOp = wgpu::StoreOp::Store;
    }
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = s.targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 2;
    desc.colorAttachments = colours;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = s.rec.render(e, desc, "lamp");
    pass.SetPipeline(s.pipelines.render(s.p_lamp));
    pass.SetBindGroup(0, s.frame);
    pass.SetBindGroup(1, s.lamp_group);
    pass.Draw(3);
    pass.End();
  }
  gr::encode_taa(d, s.taa, s.pipelines, s.rec, e, s.frame);
  gr::encode_post(s.post, s.pipelines, s.rec, e, s.frame, s.post_groups[s.taa.written], s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  if (!read) return {};
  const ge::gpu::Image img = ge::gpu::read_now(d, s.out);
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

// The level a display shows this much light at, a part of a level too: read back off the 256
// levels' own light.
double level_of(double light) {
  int hi = 1;
  while (hi < 255 && ge::assets::srgb_to_linear(static_cast<uint8_t>(hi)) < light) ++hi;
  const double a = ge::assets::srgb_to_linear(static_cast<uint8_t>(hi - 1));
  const double b = ge::assets::srgb_to_linear(static_cast<uint8_t>(hi));
  return hi - 1 + std::clamp((light - a) / (b - a), 0.0, 1.0);
}

// The picture with nothing lost: kSide x kSide draws, each aside by a part of an output pixel,
// their light averaged. `lo` and `hi` are each pixel's darkest and brightest draw (its green).
constexpr int kSide = 8;
struct Truth {
  std::vector<double> level;  // rgb a pixel
  std::vector<double> lo, hi;
};

Truth truth_of(ge::gpu::Device& d, Scene& full, const LampBlock& look, const Shot& at) {
  full.taa.settings.blocks = true;
  full.taa.settings.temporal_fsr = false;
  gr::set_post_look(d, full.post, {});
  const size_t n = size_t{full.taa.width} * full.taa.height;
  Truth t{std::vector<double>(n * 3), std::vector<double>(n, 255), std::vector<double>(n, 0)};
  for (int k = 0; k < kSide * kSide; ++k) {
    Shot one = at;
    one.jitter = false;
    const int column = k % kSide, row = k / kSide;
    one.x += (column + 0.5) / kSide - 0.5;
    one.y += (row + 0.5) / kSide - 0.5;
    const gl::Picture p = draw(d, full, look, one, static_cast<uint64_t>(k), true);
    for (size_t i = 0; i < n; ++i) {
      for (size_t c = 0; c < 3; ++c)
        t.level[i * 3 + c] += ge::assets::srgb_to_linear(p.rgba[i * 4 + c]);
      t.lo[i] = std::fmin(t.lo[i], p.rgba[i * 4 + 1]);
      t.hi[i] = std::fmax(t.hi[i], p.rgba[i * 4 + 1]);
    }
  }
  for (double& v : t.level) v = level_of(v / (kSide * kSide));
  return t;
}

// Whether nothing but glass is within four pixels: no draw there is dark.
bool inside(const Truth& t, const gl::Picture& p, int x, int y) {
  for (int oy = -4; oy <= 4; oy += 2) {
    for (int ox = -4; ox <= 4; ox += 2) {
      const int sx = std::clamp(x + ox, 0, p.width - 1), sy = std::clamp(y + oy, 0, p.height - 1);
      if (t.lo[static_cast<size_t>(sy) * p.width + sx] < 150) return false;
    }
  }
  return true;
}

struct Score {
  double edge_off = 0, steps = 0, glass_off = 0;
};

// An edge pixel: its draws differ by a third of the range. A step: truly between its two sides (a
// fifth of the way or more from each) and shown within a tenth of one of them, or past it.
Score score(const gl::Picture& p, const Truth& t, const Shot& at, double radius) {
  Score s;
  double edges = 0, between = 0, stepped = 0, glass = 0;
  for (int y = 0; y < p.height; ++y) {
    for (int x = 0; x < p.width; ++x) {
      const size_t i = static_cast<size_t>(y) * p.width + static_cast<size_t>(x);
      double off = 0;
      for (size_t c = 0; c < 3; ++c) {
        const double e = p.rgba[i * 4 + c] - t.level[i * 3 + c];
        off += e * e / 3;
      }
      const double range = t.hi[i] - t.lo[i];
      if (range > 85) {
        ++edges;
        s.edge_off += off;
        const double truly = (t.level[i * 3 + 1] - t.lo[i]) / range;
        if (truly > 0.2 && truly < 0.8) {
          ++between;
          const double shown = (p.rgba[i * 4 + 1] - t.lo[i]) / range;
          stepped += shown < 0.1 || shown > 0.9 ? 1 : 0;
        }
      } else if (ge::core::hypot(x + 0.5 - at.x, y + 0.5 - at.y) < radius && inside(t, p, x, y)) {
        ++glass;
        s.glass_off += off;
      }
    }
  }
  s.edge_off = std::sqrt(s.edge_off / std::fmax(edges, 1));
  s.steps = 100 * stepped / std::fmax(between, 1);
  s.glass_off = std::sqrt(s.glass_off / std::fmax(glass, 1));
  return s;
}

gl::Picture enlarged(const gl::Picture& p, int x0, int y0, int w, int h, int k) {
  gl::Picture out = gl::create_picture(w * k, h * k, {0, 0, 0});
  for (int y = 0; y < h * k; ++y) {
    for (int x = 0; x < w * k; ++x) {
      const int sx = std::clamp(x0 + x / k, 0, p.width - 1);
      const int sy = std::clamp(y0 + y / k, 0, p.height - 1);
      const uint8_t* q = &p.rgba[(static_cast<size_t>(sy) * p.width + sx) * 4];
      std::copy(q, q + 4, &out.rgba[(static_cast<size_t>(y) * out.width + x) * 4]);
    }
  }
  return out;
}

struct Way {
  const char* id;
  const char* label;
  int mode;  // 0 as drawn, 1 TAA-U, 3 temporal FSR (r_scale_smooth's numbers)
};
constexpr Way kWays[] = {
    {"drawn", "AS DRAWN", 0}, {"taau", "TAA-U", 1}, {"fsr", "TEMPORAL FSR", 3}};

struct Case {
  const char* id;
  const char* title;
  bool half;
  double vx, vy;  // output px a frame
};
constexpr Case kCases[] = {
    {"still", "A BRIGHT LAMP, STILL, FULL SIZE", false, 0, 0},
    {"sliding", "A BRIGHT LAMP SLIDING, FULL SIZE", false, 2.37, 0.71},
    {"half-still", "A BRIGHT LAMP, STILL, DRAWN AT HALF SIZE", true, 0, 0},
    {"half-sliding", "A BRIGHT LAMP SLIDING, DRAWN AT HALF SIZE", true, 2.37, 0.71},
};

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 5 / 8;
  const int frames = static_cast<int>(lab.arg_num("frames"));
  std::vector<std::string> ids;
  for (const Case& c : kCases) ids.emplace_back(c.id);
  auto device = ge::gpu::create_device({});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU adapter (GE_GPU_REQUIRE is set)",
               "next: install a Vulkan driver (lavapipe) or unset GE_GPU_REQUIRE; skill: gpu");
      return;
    }
    placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  Scene full, half;
  if (!make_scene(d, full, w, h, 1)) {
    lab.fail("the bright edges lab's pipelines failed", "Read the error lines; skill: render.");
    return;
  }
  d.loading = true;
  if (!make_scene(d, half, w, h, 0.5)) {
    lab.fail("the bright edges lab's half size failed", "Read the error lines; skill: render.");
    return;
  }
  const double radius = h * 0.42;
  LampBlock look{};
  look.at[2] = static_cast<float>(radius);
  look.look[0] = static_cast<float>(lab.arg_num("glass"));
  look.look[1] = static_cast<float>(lab.arg_num("metal"));
  look.look[2] = 0.12f;
  look.look[3] = 1;
  for (const Case& c : kCases) {
    Scene& s = c.half ? half : full;
    const Shot last{w * 0.5 + 0.21, h * 0.5 - 0.13, c.vx, c.vy, false};
    const Truth t = truth_of(d, full, look, last);
    gl::Picture whole = gl::create_picture(static_cast<int>(w), static_cast<int>(h), {0, 0, 0});
    for (size_t i = 0; i < t.level.size() / 3; ++i) {
      for (size_t k = 0; k < 3; ++k)
        whole.rgba[i * 4 + k] = static_cast<uint8_t>(std::lround(t.level[i * 3 + k]));
    }
    std::vector<std::pair<std::string, gl::Picture>> panels;
    for (const Way& way : kWays) {
      s.taa.settings.blocks = way.mode == 0;
      s.taa.settings.temporal_fsr = way.mode == 3;
      gr::reset_taa(s.taa);
      gr::PostLook lens;
      if (way.mode != 0) lens.sharpen = lab.arg_num("sharpen");
      gr::set_post_look(d, s.post, lens);
      gl::Picture p;
      for (int f = 0; f <= frames; ++f) {
        Shot at = last;
        at.x -= c.vx * (frames - f);
        at.y -= c.vy * (frames - f);
        at.jitter = way.mode != 0;
        p = draw(d, s, look, at, static_cast<uint64_t>(f), f == frames);
      }
      const Score r = score(p, t, last, radius);
      const std::string key = std::string(c.id) + "." + way.id;
      lab.metric(key + ".edge-off", r.edge_off, "levels", Det::measured);
      lab.metric(key + ".steps", r.steps, "%", Det::measured);
      lab.metric(key + ".glass-off", r.glass_off, "levels", Det::measured);
      // TAA-U showed 7 % of them as steps while it mixed the lamp's light as it is, still, and 39 %
      // sliding; temporal FSR 34 and 66 %.
      if (way.mode != 0 && r.steps > 5) {
        lab.fail(key + ": " + fixed(r.steps, 0) + " % of the pixels an edge crosses are steps",
                 "next: look at this lab's " + std::string(c.id) +
                     ".png; taa.wgsl must mix colours as shown (`shown`); skill: render");
      }
      panels.emplace_back(std::string(way.label) + ": " + fixed(r.edge_off, 1) + " OFF, " +
                              fixed(r.steps, 0) + "% STEPS",
                          std::move(p));
    }
    panels.emplace_back("THE TRUTH", std::move(whole));
    // The lamp's lower right quarter, large.
    const int cw = static_cast<int>(w) * 3 / 10, ch = static_cast<int>(h) * 9 / 20, k = 4;
    gl::Picture sheet = gl::create_picture(2 * (cw * k + 6), 2 * (ch * k + 20), {24, 24, 28});
    for (size_t i = 0; i < panels.size(); ++i) {
      const int ox = static_cast<int>(i % 2) * (cw * k + 6);
      const int oy = static_cast<int>(i / 2) * (ch * k + 20);
      gl::draw_text(sheet, ox + 4, oy + 5, panels[i].first, {230, 230, 230});
      paste(sheet,
            enlarged(panels[i].second, static_cast<int>(w) / 2, static_cast<int>(h) / 2, cw, ch, k),
            ox, oy + 18);
    }
    lab.shot({c.id,
              c.title,
              "A lit glass lamp, brighter than white, behind a dark ring and bars, four times "
              "enlarged. Off: how far the edge pixels are from the truth. Steps: the share of the "
              "pixels an edge crosses that show one side only.",
              "temporal FSR's edges as smooth as TAA-U's and near the truth's: no stair steps, no "
              "dark or bright line along them, no bands in the glass",
              {{"size", std::to_string(w) + "x" + std::to_string(h)},
               {"glass", fixed(look.look[0], 2)},
               {"metal", fixed(look.look[1], 2)},
               {"frames", std::to_string(frames)}}},
             sheet, Det::measured);
  }
  lab.metric("gpu-errors", static_cast<int>(d.errors.load()), "count");
  lab.metric("pipelines-after-load", static_cast<int>(d.pipelines_after_load), "count");
}

const gl::LabSpec kSpec{
    "gpu-bright-edges",
    gl::LabKind::picture,
    "engine",
    "engine/render/taa.hpp",
    "render",
    "Are the edges of something brighter than white smooth, still and moving, with each way the "
    "resolve makes the picture?",
    {{"width", "320", "the picture's width, px (8:5)"},
     {"frames", "60", "frames drawn before the one looked at"},
     {"glass", "3", "the glass's brightness (1: a white face)"},
     {"metal", "0.12", "the metal's brightness"},
     {"sharpen", "0.5", "the post pass's sharpening after the two temporal ways, as games set it"}},
    "--width=160 --frames=20",
    run};
GE_LAB(kSpec);

}  // namespace
