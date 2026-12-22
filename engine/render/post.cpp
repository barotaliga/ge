// The post pass's pipeline, group and draw, and the grade's table.
//
// ge:summary The post pass's pipeline, draw and the grade's lookup table upload
// ge:keywords render post pipeline srgb override grade lut upload half-float lens-dirt
// ge:keywords set_post_look lens_dirt smudges
// ge:skill render
// ge:test tests/render_post_test.cpp
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/ui_pass.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "core/output.hpp"
#include "core/prng.hpp"

#include "render/post.wgsl.hpp"

namespace ge::render {

namespace {

constexpr uint32_t kDirtW = 480, kDirtH = 270;  // the dirt's picture: soft, so small

// The strengths as the shader reads them: vec4f(sharpen, chromatic, vignette, grain),
// vec4f(dirt, motion blur's shutter, 0, 0), vec4f(depth of field's focus (m), sharp share, widest
// circle (a share of the height), 0), vec4f(the screen's blend: sRGB-encoded rgb, its share),
// vec4f(the arrival's share, reveal, zoom, flash), vec4f(its tint, sRGB-encoded; 0).
struct LookBlock {
  float a[4];
  float b[4];
  float c[4];
  float d[4];
  float e[4];
  float f[4];
  float g[4];
  float h[4];  // the view's rectangle: its corner and 1 - its size, shares (0, 0, 0, 0: all)
  float i[4];  // the edge blend: an sRGB-encoded colour, its share at the edge
  float j[4];  // the edge blend's depth (a share of the shorter side; 0 flat), -, -, -
  float k[4];  // HDR output: SDR white in the target's units (0: SDR), the headroom, -, -
};

// Effect `bit` on or off, for the pipeline the pass draws with.
void set_passing(const Post& post, uint32_t bit, bool on) {
  post.passing = on ? post.passing | bit : post.passing & ~bit;
}

}  // namespace

void create_post(gpu::Device& device, gpu::PipelineSet& pipelines, Post& post,
                 const wgpu::BindGroupLayout& /*frame: post reads only kFrameBlock of group 0*/,
                 wgpu::TextureFormat output, const PostSettings& settings) {
  post.settings = settings;
  post.output = output;
  post.layout = make_layout(
      device, "post",
      {Slot::texture, Slot::texture, Slot::sampler, Slot::texture_3d, Slot::texture, Slot::texture,
       Slot::uniform, Slot::texture, Slot::depth, Slot::texture, Slot::texture},
      wgpu::ShaderStage::Fragment);
  wgpu::SamplerDescriptor sd{};
  sd.label = "post.linear";
  sd.addressModeU = sd.addressModeV = sd.addressModeW = wgpu::AddressMode::ClampToEdge;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  post.sampler = device.device.CreateSampler(&sd);
  const auto usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  post.grade =
      make_texture(device, "post.grade", kGradeSize, kGradeSize, kGradeSize, kHdrFormat, usage);
  post.grade_view = post.grade.CreateView();
  set_grade(device, post, identity_grade());
  post.black = make_texture(device, "post.black", 1, 1, 1, kHdrFormat, usage);
  post.black_view = post.black.CreateView();
  const uint16_t zero[4] = {0, 0, 0, 0x3c00};  // alpha 1: one level, of nothing
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = post.black;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = sizeof zero;
  layout.rowsPerImage = 1;
  const wgpu::Extent3D one{1, 1, 1};
  device.queue.WriteTexture(&dst, zero, sizeof zero, &layout, &one);
  post.flat = make_texture(device, "post.flat", 1, 1, 1, wgpu::TextureFormat::Depth32Float,
                           wgpu::TextureUsage::TextureBinding);
  post.flat_view = post.flat.CreateView();
  post.dirt_view = post.black_view;
  if (settings.look.dirt > 0) {
    post.dirt = make_texture(device, "post.dirt", kDirtW, kDirtH, 1,
                             wgpu::TextureFormat::RGBA8Unorm, usage);
    post.dirt_view = post.dirt.CreateView();
    const std::vector<uint8_t> dirt = lens_dirt(kDirtW, kDirtH);
    dst.texture = post.dirt;
    layout.bytesPerRow = kDirtW * 4;
    layout.rowsPerImage = kDirtH;
    const wgpu::Extent3D size{kDirtW, kDirtH, 1};
    device.queue.WriteTexture(&dst, dirt.data(), dirt.size(), &layout, &size);
  }
  post.look = make_buffer(device, "post.look", sizeof(LookBlock), wgpu::BufferUsage::Uniform);
  set_post_look(device, post, settings.look);

  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::post, "post");
  // A target in linear light (an *Srgb one encodes on store; a 16-bit float one, HDR's, is linear).
  const bool srgb_target = output == wgpu::TextureFormat::RGBA8UnormSrgb ||
                           output == wgpu::TextureFormat::BGRA8UnormSrgb ||
                           output == wgpu::TextureFormat::RGBA16Float;
  const PostLook& look = settings.look;
  // One pipeline for a bloom share `bloom` (0: compiled out), with or without the passing effects'
  // code; the rest of the switches the same.
  const auto build = [&](double bloom, bool passing, const char* label) {
    wgpu::ConstantEntry constants[13] = {};
    const std::pair<const char*, double> values[13] = {
        {"kEncodeSrgb", srgb_target ? 0.0 : 1.0},
        {"kBloom", bloom},
        {"kSharpen", look.sharpen > 0 ? 1.0 : 0.0},
        {"kChromatic", look.chromatic > 0 ? 1.0 : 0.0},
        {"kVignette", look.vignette > 0 ? 1.0 : 0.0},
        {"kGrain", look.grain > 0 ? 1.0 : 0.0},
        {"kDirt", look.dirt > 0 ? 1.0 : 0.0},
        {"kLens", settings.lens ? 1.0 : 0.0},
        {"kMotionBlur", look.motion_blur > 0 ? 1.0 : 0.0},
        {"kDof", settings.dof ? 1.0 : 0.0},
        {"kDisplay", settings.display},
        {"kToe", settings.toe ? 1.0 : 0.0},
        {"kPassing", passing ? 1.0 : 0.0},
    };
    for (size_t k = 0; k < std::size(values); ++k) {
      constants[k].key = values[k].first;
      constants[k].value = values[k].second;
    }
    wgpu::ColorTargetState colour{};
    colour.format = output;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.constantCount = std::size(constants);
    fragment.constants = constants;
    fragment.targetCount = 1;
    fragment.targets = &colour;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = label;
    desc.layout =
        make_pipeline_layout(device, "post.draw", {frame_layout(device, kFrameBlock), post.layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.fragment = &fragment;
    return pipelines.add_render(device, desc);
  };
  post.p_draw[0] = build(settings.bloom, false, "post.draw");
  post.p_draw[1] = build(settings.bloom, true, "post.draw.passing");
  post.has_dry = settings.bloom_switch && settings.bloom > 0;
  if (post.has_dry) {
    post.p_dry[0] = build(0, false, "post.draw.dry");
    post.p_dry[1] = build(0, true, "post.draw.dry.passing");
  }
  post.bloom_on = true;
}

void set_post_bloom(Post& post, bool on) { post.bloom_on = on || !post.has_dry; }

wgpu::BindGroup post_group(gpu::Device& device, const Post& post, const wgpu::TextureView& hdr,
                           const wgpu::TextureView& bloom, const wgpu::TextureView& lens,
                           const PostReads& reads) {
  return make_group(
      device, "post", post.layout,
      {hdr, bloom ? bloom : post.black_view, post.sampler, post.grade_view,
       lens ? lens : post.black_view, post.dirt_view, post.look,
       reads.motion ? reads.motion : post.black_view, reads.depth ? reads.depth : post.flat_view,
       reads.near ? reads.near : post.black_view, reads.dof ? reads.dof : post.black_view});
}

void set_post_look(gpu::Device& device, const Post& post, const PostLook& look) {
  const auto f = [](double v) { return static_cast<float>(std::clamp(v, 0.0, 1.0)); };
  const LookBlock block{{f(look.sharpen), f(look.chromatic), f(look.vignette), f(look.grain)},
                        {f(look.dirt), f(look.motion_blur), 0, 0},
                        {20, 0.15f, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0},
                        {0, 0, 0, 0}};
  // The lens's and the film's strengths and the focus; the blend is the game's (set_post_blend).
  device.queue.WriteBuffer(post.look, 0, &block, offsetof(LookBlock, d));
}

void set_post_blend(gpu::Device& device, const Post& post, const double rgba[4]) {
  const auto f = [](double v) { return static_cast<float>(std::clamp(v, 0.0, 1.0)); };
  const float d[4] = {f(rgba[0]), f(rgba[1]), f(rgba[2]), f(rgba[3])};
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, d), d, sizeof d);
}

void set_post_edge_blend(gpu::Device& device, const Post& post, const double rgba[4], double frac) {
  const auto f = [](double v, double hi) { return static_cast<float>(std::clamp(v, 0.0, hi)); };
  const float ij[8] = {
      f(rgba[0], 1), f(rgba[1], 1), f(rgba[2], 1), f(rgba[3], 1), f(frac, 0.5), 0, 0, 0};
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, i), ij, sizeof ij);
  set_passing(post, kPassingEdge, ij[3] > 0);
}

double edge_blend_share(double u, double v, double w, double h, double alpha, double frac) {
  alpha = std::clamp(alpha, 0.0, 1.0);
  frac = std::clamp(frac, 0.0, 0.5);
  if (frac <= 0 || !(w > 0) || !(h > 0)) return alpha;
  const double across = std::min(u, 1 - u) * w, down = std::min(v, 1 - v) * h;
  const double in = std::max(std::min(across, down), 0.0) / (frac * std::min(w, h));
  return in >= 1 ? 0 : alpha * (1 - in);
}

PostWarp arrival_warp(double age_s, double strength, const double tint[3]) {
  PostWarp w;
  strength = std::clamp(strength, 0.0, 1.0);
  if (!(age_s >= 0 && age_s < kArrivalS) || strength <= 0) return w;
  const double fade = 1 - age_s / kArrivalS;
  const double open = std::min(age_s / kArrivalOpenS, 1.0);
  const double shut = 1 - open;
  w.share = 0.45 * strength * fade * fade;
  w.reveal = kArrivalClear + (1.3 - kArrivalClear) * (1 - shut * shut);
  for (int k = 0; k < 3; ++k) w.tint[k] = std::clamp(tint[k], 0.0, 1.0);
  return w;
}

void set_post_warp(gpu::Device& device, const Post& post, const PostWarp& warp) {
  const auto f = [](double v, double hi) { return static_cast<float>(std::clamp(v, 0.0, hi)); };
  const float ef[8] = {f(warp.share, 1),   f(warp.reveal, 2),  f(warp.zoom, 1),    f(warp.flash, 1),
                       f(warp.tint[0], 1), f(warp.tint[1], 1), f(warp.tint[2], 1), 0};
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, e), ef, sizeof ef);
  set_passing(post, kPassingWarp, ef[0] > 0 || ef[2] > 0 || ef[3] > 0);
}

void set_post_hdr(gpu::Device& device, const Post& post, double sdr_white, double headroom) {
  const float k[4] = {static_cast<float>(std::clamp(sdr_white, 0.0, 100.0)),
                      static_cast<float>(std::clamp(headroom, 1.0, 64.0)), 0, 0};
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, k), k, sizeof k);
  device.shown.sdr_white = k[0];
  device.shown.headroom = sdr_white > 0 ? k[1] : 0;
}

void set_post_ripple(gpu::Device& device, const Post& post, const PostRipple& ripple) {
  const float g[4] = {static_cast<float>(std::clamp(ripple.share, 0.0, 0.05)),
                      static_cast<float>(std::max(ripple.waves, 0.0)),
                      static_cast<float>(std::fmod(ripple.phase, 6.283185307179586)), 0};
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, g), g, sizeof g);
  set_passing(post, kPassingRipple, g[0] > 0);
}

void set_post_view(gpu::Device& device, const Post& post, const ViewRect& rect, int width,
                   int height) {
  float h[4] = {0, 0, 0, 0};
  if (width > 0 && height > 0 && rect.w > 0 && rect.h > 0 && (rect.w < width || rect.h < height)) {
    const auto fw = static_cast<float>(width), fh = static_cast<float>(height);
    h[0] = static_cast<float>(rect.x) / fw;
    h[1] = static_cast<float>(rect.y) / fh;
    h[2] = 1.0f - static_cast<float>(rect.w) / fw;
    h[3] = 1.0f - static_cast<float>(rect.h) / fh;
  }
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, h), h, sizeof h);
  set_passing(post, kPassingView, h[2] > 0 || h[3] > 0);
}

void set_post_focus(gpu::Device& device, const Post& post, const DofSettings& dof) {
  const float c[4] = {static_cast<float>(std::max(dof.focus_m, 0.1)),
                      static_cast<float>(std::clamp(dof.sharp, 0.0, 0.95)),
                      static_cast<float>(std::clamp(dof.strength, 0.0, 1.0) * kDofWidest), 0};
  device.queue.WriteBuffer(post.look, offsetof(LookBlock, c), c, sizeof c);
}

std::vector<uint8_t> lens_dirt(uint32_t w, uint32_t h, uint32_t seed) {
  // Each mark is splatted as a weight with no transcendental (a smooth bump, a ring, a stroke),
  // so the picture is the same bits wherever it is made.
  std::vector<float> amount(size_t{w} * h, 0.0f);
  core::Rng rng = core::make_rng(seed);
  const auto fw = static_cast<float>(w), fh = static_cast<float>(h);
  auto splat = [&](float cx, float cy, float radius, float weight, bool ring) {
    const int x0 = std::max(0, static_cast<int>(cx - radius)),
              x1 = std::min(static_cast<int>(w) - 1, static_cast<int>(cx + radius));
    const int y0 = std::max(0, static_cast<int>(cy - radius)),
              y1 = std::min(static_cast<int>(h) - 1, static_cast<int>(cy + radius));
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        const float dx = (static_cast<float>(x) + 0.5f - cx) / radius,
                    dy = (static_cast<float>(y) + 0.5f - cy) / radius;
        const float d2 = dx * dx + dy * dy;
        if (d2 >= 1) continue;
        float v = (1 - d2) * (1 - d2);  // a soft bump
        if (ring) {
          const float e = (d2 - 0.75f) * 4;  // a band near the edge, as a dried drop leaves
          v = std::max(0.0f, 1 - e * e) * 0.8f + v * 0.2f;
        }
        amount[static_cast<size_t>(y) * w + static_cast<size_t>(x)] += v * weight;
      }
    }
  };
  for (int i = 0; i < 70; ++i) {  // the smudges and the dried drops
    const auto cx = static_cast<float>(core::range(rng, 0, fw));
    const auto cy = static_cast<float>(core::range(rng, 0, fh));
    const auto big = static_cast<float>(core::next(rng));
    const float radius = fh * (0.015f + 0.11f * big * big);
    const bool ring = core::next(rng) < 0.3;
    splat(cx, cy, radius, static_cast<float>(core::range(rng, 0.15, 0.6)) * (1.1f - big), ring);
  }
  for (int i = 0; i < 5; ++i) {  // a few wiped strokes, faint
    float x = static_cast<float>(core::range(rng, 0, fw));
    float y = static_cast<float>(core::range(rng, 0, fh));
    const auto dx = static_cast<float>(core::range(rng, -1, 1)),
               dy = static_cast<float>(core::range(rng, -0.4, 0.4));
    for (int k = 0; k < 60; ++k) {
      splat(x, y, fh * 0.02f, 0.05f, false);
      x += dx * fh * 0.01f;
      y += dy * fh * 0.01f;
    }
  }
  std::vector<uint8_t> out(amount.size() * 4);
  for (size_t i = 0; i < amount.size(); ++i) {
    const float a = std::min(amount[i], 1.0f);
    // A faintly warm grime: dust scatters a little more red than blue.
    out[i * 4 + 0] = static_cast<uint8_t>(std::lround(a * 255.0f));
    out[i * 4 + 1] = static_cast<uint8_t>(std::lround(a * 240.0f));
    out[i * 4 + 2] = static_cast<uint8_t>(std::lround(a * 220.0f));
    out[i * 4 + 3] = 255;
  }
  return out;
}

void encode_post(const Post& post, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                 wgpu::CommandEncoder& encoder, const FrameGroup& frame,
                 const wgpu::BindGroup& group, const wgpu::TextureView& output, const UiPass* ui) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = output;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.clearValue = {0, 0, 0, 1};
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "post");
  const size_t passing = post.passing != 0 ? 1 : 0;
  pass.SetPipeline(pipelines.render((post.bloom_on ? post.p_draw : post.p_dry)[passing]));
  pass.SetBindGroup(0, frame.block);
  pass.SetBindGroup(1, group);
  pass.Draw(3);
  ++rec.current().draws;
  if (ui != nullptr) draw_ui(*ui, pipelines, rec, pass);
  pass.End();
}

std::vector<float> identity_grade() {
  constexpr uint32_t n = kGradeSize;
  std::vector<float> t(size_t{n} * n * n * 3);
  size_t i = 0;
  for (uint32_t b = 0; b < n; ++b) {
    for (uint32_t g = 0; g < n; ++g) {
      for (uint32_t r = 0; r < n; ++r) {
        t[i++] = static_cast<float>(r) / (n - 1);
        t[i++] = static_cast<float>(g) / (n - 1);
        t[i++] = static_cast<float>(b) / (n - 1);
      }
    }
  }
  return t;
}

void set_grade(gpu::Device& device, Post& post, std::span<const float> table) {
  constexpr uint32_t n = kGradeSize;
  const size_t texels = size_t{n} * n * n;
  if (table.size() != texels * 3) {
    core::output::error("render: set_grade was handed " + std::to_string(table.size()) +
                        " floats, not kGradeSize^3 * 3 = " + std::to_string(texels * 3) +
                        "; the grade is unchanged. next: build the table in identity_grade's "
                        "layout (render/post.hpp); skill: render.");
    return;
  }
  std::vector<uint16_t> halves(texels * 4);
  for (size_t k = 0; k < texels; ++k) {
    for (size_t c = 0; c < 3; ++c) halves[k * 4 + c] = float_to_half(table[k * 3 + c]);
    halves[k * 4 + 3] = 0x3c00;
  }
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = post.grade;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = n * 8;
  layout.rowsPerImage = n;
  const wgpu::Extent3D size{n, n, n};
  device.queue.WriteTexture(&dst, halves.data(), halves.size() * 2, &layout, &size);
}

}  // namespace ge::render
