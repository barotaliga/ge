// Figures through walls: the bodies kept and staged, the mask, the outline and the wireframe.
//
// ge:summary The through-walls pass's pipelines, the range, the staged points and the draws
// ge:keywords render xray outline wireframe mask prepare_xray encode_xray xray_kept
// ge:skill render
// ge:test tests/render_xray_test.cpp
#include "render/xray.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "render/xray.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

// xray.wgsl's XrayParams.
struct Params {
  float view_proj[16];
  float colour[4];
  float depth[4];
  float place[4];
};
static_assert(sizeof(Params) == 112, "match xray.wgsl's XrayParams");

constexpr wgpu::TextureFormat kMaskFormat = wgpu::TextureFormat::R8Unorm;

wgpu::RenderPipelineDescriptor colour_pipeline(const char* label,
                                               const wgpu::PipelineLayout& layout,
                                               const wgpu::ShaderModule& module, const char* vs,
                                               const char* fs, wgpu::PrimitiveTopology topology,
                                               wgpu::FragmentState& fragment) {
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = label;
  desc.layout = layout;
  desc.vertex.module = module;
  desc.vertex.entryPoint = vs;
  desc.primitive.topology = topology;
  fragment.module = module;
  fragment.entryPoint = fs;
  desc.fragment = &fragment;
  return desc;
}

}  // namespace

void create_xray(gpu::Device& device, gpu::PipelineSet& pipelines, Xray& xray,
                 wgpu::TextureFormat format, uint32_t capacity) {
  xray.capacity = std::max(capacity, 1u);
  xray.params = make_buffer(device, "xray.params", sizeof(Params), BU::Uniform);
  xray.points = make_buffer(device, "xray.points", uint64_t{xray.capacity} * 3 * 16, BU::Storage);
  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  xray.layout = make_layout(device, "xray", {Slot::uniform, Slot::storage_read, Slot::depth}, vf);
  xray.mask_layout = make_layout(device, "xray.mask", {Slot::texture_raw}, vf);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::xray, "xray");
  const wgpu::PipelineLayout one = make_pipeline_layout(device, "xray.mask", {xray.layout});
  const wgpu::PipelineLayout two =
      make_pipeline_layout(device, "xray", {xray.layout, xray.mask_layout});

  // The mask: the larger mark kept, so a seen part wins over a hidden one under it.
  wgpu::BlendState most{};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState mask_target{};
  mask_target.format = kMaskFormat;
  mask_target.blend = &most;
  wgpu::FragmentState mask_fragment{};
  mask_fragment.targetCount = 1;
  mask_fragment.targets = &mask_target;
  wgpu::RenderPipelineDescriptor mask =
      colour_pipeline("xray.mask", one, module, "vs_tri", "fs_mask",
                      wgpu::PrimitiveTopology::TriangleList, mask_fragment);
  xray.p_mask = pipelines.add_render(device, mask);

  // The colour over the output.
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::SrcAlpha,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  wgpu::ColorTargetState out{};
  out.format = format;
  out.blend = &over;
  wgpu::FragmentState wire_fragment{};
  wire_fragment.targetCount = 1;
  wire_fragment.targets = &out;
  wgpu::RenderPipelineDescriptor wire =
      colour_pipeline("xray.wire", two, module, "vs_wire", "fs_wire",
                      wgpu::PrimitiveTopology::LineList, wire_fragment);
  xray.p_wire = pipelines.add_render(device, wire);
  wgpu::FragmentState outline_fragment{};
  outline_fragment.targetCount = 1;
  outline_fragment.targets = &out;
  wgpu::RenderPipelineDescriptor outline =
      colour_pipeline("xray.outline", two, module, "vs_full", "fs_outline",
                      wgpu::PrimitiveTopology::TriangleList, outline_fragment);
  xray.p_outline = pipelines.add_render(device, outline);
}

std::vector<XrayBody> xray_kept(std::span<const float> triangles, std::span<const XrayBody> bodies,
                                const double eye[3], double range_m, uint32_t capacity) {
  std::vector<std::pair<double, XrayBody>> near;
  const size_t whole = triangles.size() / 9;
  for (const XrayBody& b : bodies) {
    if (b.count == 0 || size_t(b.first) + b.count > whole) continue;
    double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
    for (size_t i = size_t(b.first) * 9; i < (size_t(b.first) + b.count) * 9; i += 3)
      for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], double(triangles[i + size_t(k)]));
        hi[k] = std::max(hi[k], double(triangles[i + size_t(k)]));
      }
    double d2 = 0;
    for (int k = 0; k < 3; ++k) {
      const double mid = 0.5 * (lo[k] + hi[k]) - eye[k];
      d2 += mid * mid;
    }
    if (range_m > 0 && d2 > range_m * range_m) continue;
    near.push_back({d2, b});
  }
  std::stable_sort(near.begin(), near.end(),
                   [](const auto& a, const auto& b) { return a.first < b.first; });
  std::vector<XrayBody> kept;
  uint64_t used = 0;
  for (const auto& [d2, b] : near) {
    if (used + b.count > capacity) break;
    used += b.count;
    kept.push_back(b);
  }
  return kept;
}

void prepare_xray(gpu::Device& device, Xray& xray, std::span<const float> triangles,
                  std::span<const XrayBody> bodies, const FrameView& view, const XrayLook& look,
                  const XrayDepth& depth, uint32_t out_w, uint32_t out_h, XrayRect rect) {
  xray.triangles = 0;
  xray.mode = look.mode & (kXrayOutline | kXrayWire);
  if (xray.mode == 0 || !depth.view || out_w == 0 || out_h == 0 || depth.width == 0 ||
      depth.height == 0)
    return;
  xray.kept = xray_kept(triangles, bodies, view.eye, look.range_m, xray.capacity);
  if (xray.kept.empty()) return;
  xray.staged.clear();
  for (const XrayBody& b : xray.kept)
    for (size_t i = size_t(b.first) * 9; i < (size_t(b.first) + b.count) * 9; i += 3) {
      for (int k = 0; k < 3; ++k)
        xray.staged.push_back(float(double(triangles[i + size_t(k)]) - view.eye[k]));
      xray.staged.push_back(1);
    }
  xray.triangles = uint32_t(xray.staged.size() / 12);
  device.queue.WriteBuffer(xray.points, 0, xray.staged.data(), xray.staged.size() * sizeof(float));

  if (rect.w == 0 || rect.h == 0) rect = {0, 0, out_w, out_h};
  rect.w = std::min(rect.w, out_w - std::min(rect.x, out_w));
  rect.h = std::min(rect.h, out_h - std::min(rect.y, out_h));
  if (rect.w == 0 || rect.h == 0) {
    xray.triangles = 0;
    return;
  }
  xray.rect = rect;
  const CameraMatrices m = camera_matrices(view, double(rect.w) / double(rect.h));
  Params p{};
  std::memcpy(p.view_proj, m.view_proj.m, sizeof p.view_proj);
  std::memcpy(p.colour, look.colour, sizeof p.colour);
  p.depth[0] = float(depth.near_m);
  p.depth[1] = float(depth.far_m);
  p.depth[2] = float(view.near_m);
  p.place[0] = float(rect.x);
  p.place[1] = float(rect.y);
  p.place[2] = float(depth.width) / float(rect.w);
  p.place[3] = float(depth.height) / float(rect.h);
  device.queue.WriteBuffer(xray.params, 0, &p, sizeof p);

  if (xray.mask_w != out_w || xray.mask_h != out_h) {
    xray.mask =
        make_texture(device, "xray.mask", out_w, out_h, 1, kMaskFormat,
                     wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
    xray.mask_view = xray.mask.CreateView();
    xray.mask_w = out_w;
    xray.mask_h = out_h;
    xray.mask_group = make_group(device, "xray.mask", xray.mask_layout, {xray.mask_view});
  }
  if (xray.depth_bound.Get() != depth.view.Get() || !xray.group) {
    xray.depth_bound = depth.view;
    xray.group = make_group(device, "xray", xray.layout, {xray.params, xray.points, depth.view});
  }
}

void encode_xray(const Xray& xray, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                 wgpu::CommandEncoder& encoder, const wgpu::TextureView& target) {
  if (xray.triangles == 0 || xray.mode == 0) return;
  const XrayRect& r = xray.rect;
  {
    wgpu::RenderPassColorAttachment colour{};
    colour.view = xray.mask_view;
    colour.loadOp = wgpu::LoadOp::Clear;
    colour.storeOp = wgpu::StoreOp::Store;
    colour.clearValue = {0, 0, 0, 0};
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &colour;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "xray.mask");
    pass.SetViewport(float(r.x), float(r.y), float(r.w), float(r.h), 0, 1);
    pass.SetPipeline(pipelines.render(xray.p_mask));
    pass.SetBindGroup(0, xray.group);
    pass.Draw(xray.triangles * 3);
    ++rec.current().draws;
    pass.End();
  }
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "xray");
  pass.SetBindGroup(0, xray.group);
  pass.SetBindGroup(1, xray.mask_group);
  if ((xray.mode & kXrayWire) != 0) {
    pass.SetViewport(float(r.x), float(r.y), float(r.w), float(r.h), 0, 1);
    pass.SetPipeline(pipelines.render(xray.p_wire));
    pass.Draw(xray.triangles * 6);
    ++rec.current().draws;
  }
  if ((xray.mode & kXrayOutline) != 0) {
    pass.SetViewport(0, 0, float(xray.mask_w), float(xray.mask_h), 0, 1);
    pass.SetPipeline(pipelines.render(xray.p_outline));
    pass.Draw(3);
    ++rec.current().draws;
  }
  pass.End();
}

double xray_scene_distance(double d, const XrayDepth& depth) {
  const double n = depth.near_m, f = depth.far_m;
  if (f <= 0) return n / std::max(d, 1e-9);
  return n * f / std::max(f - d * (f - n), 1e-9);
}

bool xray_hidden(double own_m, double scene_m) {
  return own_m > scene_m * (1.0 + kXrayTolerance) + kXraySlack;
}

std::vector<uint8_t> xray_outline(std::span<const float> mask, uint32_t w, uint32_t h) {
  std::vector<uint8_t> out(size_t(w) * h, 0);
  if (mask.size() < size_t(w) * h) return out;
  const auto at = [&](int64_t x, int64_t y) {
    x = std::clamp<int64_t>(x, 0, int64_t(w) - 1);
    y = std::clamp<int64_t>(y, 0, int64_t(h) - 1);
    return mask[size_t(y) * w + size_t(x)];
  };
  for (uint32_t y = 0; y < h; ++y)
    for (uint32_t x = 0; x < w; ++x) {
      if (at(x, y) > 0.25f) continue;
      bool near = false;
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
          const float m = at(int64_t(x) + dx, int64_t(y) + dy);
          near = near || (m > 0.25f && m < 0.75f);
        }
      out[size_t(y) * w + x] = near ? 1 : 0;
    }
  return out;
}

}  // namespace ge::render
