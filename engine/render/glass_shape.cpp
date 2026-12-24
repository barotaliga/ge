// Where the panes' mirrored ways end (glass.hpp's GlassShape): the planes a level's panes lie in,
// which of its triangles each can mirror, and the depth of the level turned over them.
//
// ge:summary The panes' mirrored depth: the level's bare triangles turned over each pane's plane
// ge:keywords glass window mirror planar-reflection depth stencil encode_glass_shape glass-shape
// ge:keywords set_glass_level mirrored-edges
// ge:skill render
// ge:test tests/render_glass_test.cpp
#include <algorithm>
#include <cmath>
#include <cstring>

#include "render/glass.hpp"
#include "render/glass_shape.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

constexpr wgpu::TextureFormat kShapeFormat = wgpu::TextureFormat::Depth24PlusStencil8;
// A pixel's stencil: its pane's plane (0: none), and that its mirrored way ends in the sky.
constexpr uint32_t kMostPlanes = 127;
constexpr uint32_t kInSky = 0x80;

struct ViewRow {
  float view_proj[16];
  float eye[4];
};

// What of the still level a plane mirrors, and of its sky.
void list_triangles(gpu::Device& device, const GlassShape& s, GlassShape::Plane& p) {
  std::vector<uint32_t> list =
      triangles_before(std::span(s.corners).first(size_t{s.still} * 3), p.normal, p.from, p.whole);
  p.across = static_cast<uint32_t>(list.size()) - p.whole;
  uint32_t whole = 0;
  const std::vector<uint32_t> sky =
      triangles_before(std::span(s.corners).subspan(size_t{s.level} * 3), p.normal, p.from, whole);
  for (const uint32_t c : sky) list.push_back(s.level + c);
  p.sky = static_cast<uint32_t>(sky.size());
  if (!list.empty()) {
    p.list = make_buffer(device, "glass.shape.list", list.size() * sizeof(uint32_t),
                         BU::Index | BU::CopyDst);
    device.queue.WriteBuffer(p.list, 0, list.data(), list.size() * sizeof(uint32_t));
  }
  p.made = true;
}

}  // namespace

std::vector<uint32_t> triangles_before(std::span<const float> corners, const double normal[3],
                                       double from, uint32_t& whole) {
  std::vector<uint32_t> list, across;
  for (uint32_t t = 0; size_t{t} * 3 + 9 <= corners.size(); t += 3) {
    int before = 0;
    for (uint32_t c = t; c < t + 3; ++c) {
      double d = -from;
      for (size_t k = 0; k < 3; ++k)
        d += normal[k] * static_cast<double>(corners[size_t{c} * 3 + k]);
      before += d > 1e-3 ? 1 : 0;
    }
    if (before == 0) continue;
    std::vector<uint32_t>& to = before == 3 ? list : across;
    for (uint32_t c = t; c < t + 3; ++c) to.push_back(c);
  }
  whole = static_cast<uint32_t>(list.size());
  list.insert(list.end(), across.begin(), across.end());
  return list;
}

void create_glass_shape(gpu::Device& device, gpu::PipelineSet& pipelines, GlassShape& s) {
  s.view_layout = make_layout(device, "glass.shape.view", {Slot::uniform, Slot::storage_verts},
                              wgpu::ShaderStage::Vertex);
  s.turn_layout =
      make_layout(device, "glass.shape.turn", {Slot::uniform}, wgpu::ShaderStage::Vertex);
  s.view = make_buffer(device, "glass.shape.view", sizeof(ViewRow), BU::Uniform | BU::CopyDst);
  s.ways =
      make_buffer(device, "glass.shape.ways", (kMaxGlassMovers + 1) * sizeof(GlassMover::place),
                  BU::Storage | BU::CopyDst);
  const GlassMover still;
  device.queue.WriteBuffer(s.ways, 0, still.place, sizeof still.place);
  s.view_group = make_group(device, "glass.shape.view", s.view_layout, {s.view, s.ways});

  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::glass_shape, "glass_shape");
  wgpu::VertexAttribute at{};
  at.format = wgpu::VertexFormat::Float32x3;
  wgpu::VertexBufferLayout vb{};
  vb.arrayStride = 3 * sizeof(float);
  vb.stepMode = wgpu::VertexStepMode::Vertex;
  vb.attributeCount = 1;
  vb.attributes = &at;
  wgpu::DepthStencilState depth{};
  depth.format = kShapeFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Always;
  depth.stencilFront.passOp = wgpu::StencilOperation::Replace;
  depth.stencilBack = depth.stencilFront;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "glass.shape.pane";
  desc.layout = make_pipeline_layout(device, "glass.shape.pane", {s.view_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_pane";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &vb;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  s.p_pane = pipelines.add_render(device, desc);

  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed-z: nearer is greater
  depth.stencilFront.passOp = wgpu::StencilOperation::Keep;
  depth.stencilFront.compare = wgpu::CompareFunction::Equal;
  depth.stencilBack = depth.stencilFront;
  depth.stencilReadMask = kMostPlanes;
  depth.stencilWriteMask = 0;
  desc.label = "glass.shape.whole";
  desc.layout = make_pipeline_layout(device, "glass.shape", {s.view_layout, s.turn_layout});
  desc.vertex.entryPoint = "vs_turned";
  s.p_whole = pipelines.add_render(device, desc);
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_before";
  desc.fragment = &fragment;
  desc.label = "glass.shape.across";
  s.p_across = pipelines.add_render(device, desc);
  depth.stencilFront.passOp = depth.stencilBack.passOp = wgpu::StencilOperation::Replace;
  depth.stencilWriteMask = 0xff;
  desc.label = "glass.shape.sky";
  s.p_sky = pipelines.add_render(device, desc);
}

// The target: the picture's size while there is a level to draw, else a texel that is never asked.
void bind_glass_shape(gpu::Device& device, GlassShape& s) {
  const bool level = !s.corners.empty();
  const uint32_t w = level ? std::max(s.width, 1u) : 1, h = level ? std::max(s.height, 1u) : 1;
  if (s.depth && s.depth.GetWidth() == w && s.depth.GetHeight() == h) return;
  s.depth = make_texture(device, "glass.shape", w, h, 1, kShapeFormat,
                         wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  s.target = s.depth.CreateView();
  wgpu::TextureViewDescriptor vd{};
  vd.aspect = wgpu::TextureAspect::DepthOnly;
  s.depth_view = s.depth.CreateView(&vd);
  vd.aspect = wgpu::TextureAspect::StencilOnly;
  s.stencil_view = s.depth.CreateView(&vd);
}

void plan_glass_shape(gpu::Device& device, GlassShape& s, const glass::Plan& plan) {
  s.planes.clear();
  s.plane_of.assign(plan.sheets.size(), -1);
  s.picked.clear();
  for (size_t i = 0; i < plan.sheets.size(); ++i) {
    const glass::Sheet& sheet = plan.sheets[i];
    if (sheet.kind == glass::Kind::rim || sheet.round[0] > 0) continue;
    const double n[3] = {sheet.normal.x, sheet.normal.y, sheet.normal.z};
    const double from = n[0] * sheet.middle.x + n[1] * sheet.middle.y + n[2] * sheet.middle.z;
    const auto had = std::find_if(s.planes.begin(), s.planes.end(), [&](const auto& p) {
      return p.normal[0] * n[0] + p.normal[1] * n[1] + p.normal[2] * n[2] > 1 - 1e-7 &&
             std::abs(p.from - from) < 0.002;
    });
    if (had != s.planes.end()) {
      s.plane_of[i] = static_cast<int>(had - s.planes.begin());
      continue;
    }
    if (s.planes.size() == kMostPlanes) continue;
    s.plane_of[i] = static_cast<int>(s.planes.size());
    GlassShape::Plane& p = s.planes.emplace_back();
    float row[4];
    for (int k = 0; k < 3; ++k) {
      p.normal[k] = n[k];
      row[k] = static_cast<float>(n[k]);
    }
    p.from = from;
    row[3] = static_cast<float>(from);
    p.turn = make_buffer(device, "glass.shape.turn", sizeof row, BU::Uniform | BU::CopyDst);
    device.queue.WriteBuffer(p.turn, 0, row, sizeof row);
    p.group = make_group(device, "glass.shape.turn", s.turn_layout, {p.turn});
  }
  std::vector<float> corners;
  corners.reserve(plan.corners.size() * 3 + 3);
  for (const glass::Corner& c : plan.corners)
    for (const double v : {c.at.x, c.at.y, c.at.z}) corners.push_back(static_cast<float>(v));
  if (corners.empty()) corners.assign(3, 0.0f);
  s.pane_vertices = make_buffer(device, "glass.shape.panes", corners.size() * sizeof(float),
                                BU::Vertex | BU::CopyDst);
  device.queue.WriteBuffer(s.pane_vertices, 0, corners.data(), corners.size() * sizeof(float));
}

// The planes whose panes fill the most of the view, and the frame's eye for them.
void pick_glass_shape(gpu::Device& device, Glass& g, const double eye[3],
                      const FrameUniforms& frame) {
  GlassShape& s = g.shape;
  s.picked.clear();
  if (s.corners.empty()) return;
  std::vector<double> worth(s.planes.size(), 0.0);
  for (const uint32_t i : g.order) {
    const int p = s.plane_of[i];
    if (p < 0) continue;
    if (worth[static_cast<size_t>(p)] <= 0) s.picked.push_back(p);
    worth[static_cast<size_t>(p)] += glass_sheet_fills(g, i, eye);
  }
  std::stable_sort(s.picked.begin(), s.picked.end(), [&](int a, int b) {
    return worth[static_cast<size_t>(a)] > worth[static_cast<size_t>(b)];
  });
  if (s.picked.size() > GlassShape::kMost) s.picked.resize(GlassShape::kMost);
  ViewRow row{};
  std::memcpy(row.view_proj, frame.view_proj, sizeof row.view_proj);
  for (int k = 0; k < 3; ++k) row.eye[k] = static_cast<float>(eye[k]);
  device.queue.WriteBuffer(s.view, 0, &row, sizeof row);
}

void encode_glass_shape(gpu::Device& device, Glass& g, const gpu::PipelineSet& pipelines,
                        FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        std::span<const GlassMover> movers) {
  GlassShape& s = g.shape;
  if (s.picked.empty()) return;
  if (movers.size() > kMaxGlassMovers) movers = movers.first(kMaxGlassMovers);
  for (size_t i = 0; i < movers.size(); ++i)
    device.queue.WriteBuffer(s.ways, (i + 1) * sizeof(GlassMover::place), movers[i].place,
                             sizeof(GlassMover::place));
  for (const int p : s.picked)
    if (GlassShape::Plane& plane = s.planes[static_cast<size_t>(p)]; !plane.made)
      list_triangles(device, s, plane);

  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = s.target;
  depth.depthLoadOp = depth.stencilLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = depth.stencilStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 0;
  depth.stencilClearValue = 0;
  wgpu::RenderPassDescriptor desc{};
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "glass.shape");
  PassStat& stat = rec.current();
  pass.SetBindGroup(0, s.view_group);
  // The nearer pane has the pixel, whoever's plane it is.
  pass.SetPipeline(pipelines.render(s.p_pane));
  pass.SetVertexBuffer(0, s.pane_vertices);
  for (const uint32_t i : g.order) {
    const int p = s.plane_of[i];
    const bool in = std::find(s.picked.begin(), s.picked.end(), p) != s.picked.end();
    pass.SetStencilReference(in ? static_cast<uint32_t>(p) + 1 : 0);
    pass.Draw(g.plan.sheets[i].corners, 1, g.plan.sheets[i].first_corner);
    stat.draws += 1;
  }
  pass.SetVertexBuffer(0, s.vertices);
  for (const int p : s.picked) {
    const GlassShape::Plane& plane = s.planes[static_cast<size_t>(p)];
    pass.SetBindGroup(1, plane.group);
    pass.SetStencilReference(static_cast<uint32_t>(p) + 1);
    if (plane.list) pass.SetIndexBuffer(plane.list, wgpu::IndexFormat::Uint32);
    if (plane.whole > 0) {
      pass.SetPipeline(pipelines.render(s.p_whole));
      pass.DrawIndexed(plane.whole);
      stat.draws += 1;
    }
    pass.SetPipeline(pipelines.render(s.p_across));
    if (plane.across > 0) {
      pass.DrawIndexed(plane.across, 1, plane.whole);
      stat.draws += 1;
    }
    for (size_t i = 0; i < movers.size(); ++i) {
      const GlassMover& m = movers[i];
      if (m.count == 0 || m.first > s.level || m.count > s.level - m.first) continue;
      pass.Draw(m.count, 1, m.first, static_cast<uint32_t>(i) + 1);
      stat.draws += 1;
    }
    if (plane.sky > 0) {  // last: only where nothing of the level stands before it
      pass.SetPipeline(pipelines.render(s.p_sky));
      pass.SetStencilReference(kInSky | (static_cast<uint32_t>(p) + 1));
      pass.DrawIndexed(plane.sky, 1, plane.whole + plane.across);
      stat.draws += 1;
    }
  }
  pass.End();
}

}  // namespace ge::render
