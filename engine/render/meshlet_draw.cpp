// Meshlets drawn (meshlet_draw.hpp): the cull both paths share, the side device's mesh pass and
// Dawn's indexed draws.
//
// ge:summary Meshlet draws: the shared cull, the side mesh pass, Dawn's indexed runs
// ge:keywords render meshlets mesh-shaders meshlet-draw frustum-planes normal-cone indexed-draw
// ge:skill render gpu
#include "render/meshlet_draw.hpp"

#include <cmath>
#include <cstring>

#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/meshlet_draw_spirv.hpp"

namespace ge::render {

namespace {

// The bytes of a vector, as a buffer's contents.
template <class T>
std::span<const uint8_t> bytes_of(const std::vector<T>& v) {
  return {reinterpret_cast<const uint8_t*>(v.data()), v.size() * sizeof(T)};
}

// The view block both passes read: the view-projection, then the colour (80 bytes).
struct ViewBlock {
  float view_proj[16];
  float colour[4];
};
static_assert(sizeof(ViewBlock) == 80, "the shaders read 80 bytes");

ViewBlock block_of(const MeshletView& v) {
  ViewBlock b{};
  std::memcpy(b.view_proj, v.view_proj, sizeof b.view_proj);
  std::memcpy(b.colour, v.colour, sizeof b.colour);
  return b;
}

constexpr const char* kDawnWgsl = R"(
struct View { view_proj: mat4x4f, colour: vec4f }
@group(0) @binding(0) var<uniform> view: View;
@vertex fn meshlet_vs(@location(0) p: vec3f) -> @builtin(position) vec4f {
  return view.view_proj * vec4f(p, 1.0);
}
@fragment fn meshlet_fs() -> @location(0) vec4f { return view.colour; }
)";

}  // namespace

void visible_meshlets(std::span<const Meshlet> meshlets, const float view_proj[16],
                      const float eye[3], std::vector<uint32_t>& out) {
  // The view's six planes from the matrix's rows (WebGPU's clip space: -w <= x, y <= w and
  // 0 <= z <= w), each scaled to unit normal so a sphere's distance reads in the mesh's units.
  const auto row = [&](int r, int c) { return view_proj[(c * 4) + r]; };
  float planes[6][4];
  for (int c = 0; c < 4; ++c) {
    planes[0][c] = row(3, c) + row(0, c);
    planes[1][c] = row(3, c) - row(0, c);
    planes[2][c] = row(3, c) + row(1, c);
    planes[3][c] = row(3, c) - row(1, c);
    planes[4][c] = row(2, c);
    planes[5][c] = row(3, c) - row(2, c);
  }
  for (auto& p : planes) {
    const float len = std::sqrt((p[0] * p[0]) + (p[1] * p[1]) + (p[2] * p[2]));
    if (len > 0.0f) {
      for (float& v : p) v /= len;
    }
  }
  out.clear();
  for (size_t i = 0; i < meshlets.size(); ++i) {
    const Meshlet& m = meshlets[i];
    bool inside = true;
    for (const auto& p : planes) {
      const float d = (p[0] * m.center[0]) + (p[1] * m.center[1]) + (p[2] * m.center[2]) + p[3];
      if (d < -m.radius) {
        inside = false;
        break;
      }
    }
    if (inside && !meshlet_backfacing(m, eye)) out.push_back(static_cast<uint32_t>(i));
  }
}

bool create_side_meshlets(gpu::VulkanSide& side, const Meshlets& meshlets,
                          std::span<const float> positions, SideMeshletMesh& out, std::string* why,
                          bool depth) {
  if (meshlets.meshlets.empty()) {
    *why = "A meshlet draw needs a mesh with at least one triangle.";
    return false;
  }
  std::vector<uint32_t> records;
  records.reserve(meshlets.meshlets.size() * 4);
  for (const Meshlet& m : meshlets.meshlets) {
    records.insert(records.end(),
                   {m.vertex_offset, m.triangle_offset, m.vertex_count, m.triangle_count});
  }
  std::vector<uint8_t> tris = meshlets.triangles;
  tris.resize((tris.size() + 3) / 4 * 4, 0);  // read four bytes a word
  const std::vector<float> pos(positions.begin(), positions.end());
  const std::vector<uint32_t> all_visible(meshlets.meshlets.size(), 0);
  out = SideMeshletMesh{};
  out.side = &side;
  out.buffers[0] = side.make_buffer(bytes_of(records), why);
  out.buffers[1] = side.make_buffer(bytes_of(meshlets.vertices), why);
  out.buffers[2] = side.make_buffer(tris, why);
  out.buffers[3] = side.make_buffer(bytes_of(pos), why);
  out.buffers[4] = side.make_buffer(bytes_of(all_visible), why);
  for (const auto b : out.buffers) {
    if (b == 0) return false;
  }
  gpu::VulkanSide::MeshInputs inputs;
  inputs.storage_buffers = 5;
  inputs.push_bytes = sizeof(ViewBlock);
  inputs.depth = depth;
  out.pipeline =
      depth ? side.mesh_pipeline(kMeshletDrawMeshSpirv, kMeshletDrawDepthFragmentSpirv, why, inputs)
            : side.mesh_pipeline(kMeshletDrawMeshSpirv, kMeshletDrawFragmentSpirv, why, inputs);
  if (out.pipeline == 0) return false;
  out.depth = depth;
  out.meshlets = meshlets.meshlets;
  return true;
}

bool draw_side_meshlets(SideMeshletMesh& s, gpu::VulkanSide::ImageId image, const MeshletView& view,
                        const float clear_rgba[4], std::string* why,
                        gpu::VulkanSide::ImageId depth) {
  visible_meshlets(s.meshlets, view.view_proj, view.eye, s.visible);
  if (s.visible.empty()) {
    const float far[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    return s.side->clear(image, clear_rgba, why) && (depth == 0 || s.side->clear(depth, far, why));
  }
  if (!s.side->write_buffer(s.buffers[4], bytes_of(s.visible), why)) return false;
  const ViewBlock block = block_of(view);
  return s.side->draw_mesh(
      image, s.pipeline, static_cast<uint32_t>(s.visible.size()), clear_rgba, why, s.buffers,
      std::span(reinterpret_cast<const uint8_t*>(&block), sizeof block), depth);
}

bool create_dawn_meshlets(gpu::Device& device, const Meshlets& meshlets,
                          std::span<const float> positions, wgpu::TextureFormat format,
                          DawnMeshletMesh& out, std::string* why, bool depth) {
  if (meshlets.meshlets.empty() || positions.empty()) {
    *why = "A meshlet draw needs a mesh with at least one triangle.";
    return false;
  }
  out = DawnMeshletMesh{};
  std::vector<uint32_t> indices;
  indices.reserve(meshlets.triangles.size());
  for (const Meshlet& m : meshlets.meshlets) {
    out.first_index.push_back(static_cast<uint32_t>(indices.size()));
    for (uint32_t t = 0; t < m.triangle_count * 3; ++t) {
      const uint8_t local = meshlets.triangles[m.triangle_offset + t];
      indices.push_back(meshlets.vertices[m.vertex_offset + local]);
    }
  }
  const size_t pos_bytes = positions.size_bytes();
  out.positions =
      make_buffer(device, "meshlets.positions", (pos_bytes + 3) / 4 * 4, wgpu::BufferUsage::Vertex);
  device.queue.WriteBuffer(out.positions, 0, positions.data(), pos_bytes);
  out.indices =
      make_buffer(device, "meshlets.indices", indices.size() * 4, wgpu::BufferUsage::Index);
  device.queue.WriteBuffer(out.indices, 0, indices.data(), indices.size() * 4);
  out.uniform = make_buffer(device, "meshlets.view", sizeof(ViewBlock), wgpu::BufferUsage::Uniform);
  const wgpu::BindGroupLayout layout =
      make_layout(device, "meshlets.view", {Slot::uniform},
                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  out.group = make_group(device, "meshlets.view", layout, {out.uniform});

  const wgpu::ShaderModule module = gpu::create_shader(device, kDawnWgsl, "meshlets");
  wgpu::VertexAttribute attribute{};
  attribute.format = wgpu::VertexFormat::Float32x3;
  wgpu::VertexBufferLayout vertex_layout{};
  vertex_layout.arrayStride = 12;
  vertex_layout.attributeCount = 1;
  vertex_layout.attributes = &attribute;
  wgpu::ColorTargetState target{};
  target.format = format;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "meshlet_fs";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor pd{};
  pd.label = "meshlets";
  pd.layout = make_pipeline_layout(device, "meshlets", {layout});
  pd.vertex.module = module;
  pd.vertex.entryPoint = "meshlet_vs";
  pd.vertex.bufferCount = 1;
  pd.vertex.buffers = &vertex_layout;
  pd.primitive.cullMode = wgpu::CullMode::Back;
  pd.primitive.frontFace = wgpu::FrontFace::CCW;
  pd.fragment = &fragment;
  wgpu::DepthStencilState depth_state{};
  depth_state.format = wgpu::TextureFormat::Depth32Float;
  depth_state.depthWriteEnabled = wgpu::OptionalBool::True;
  depth_state.depthCompare = wgpu::CompareFunction::Less;
  if (depth) pd.depthStencil = &depth_state;
  out.pipeline = device.device.CreateRenderPipeline(&pd);
  out.depth = depth;
  out.meshlets = meshlets.meshlets;
  return true;
}

void draw_dawn_meshlets(gpu::Device& device, DawnMeshletMesh& d, wgpu::CommandEncoder& encoder,
                        const wgpu::TextureView& target, const MeshletView& view,
                        const float clear_rgba[4], const wgpu::TextureView& depth) {
  visible_meshlets(d.meshlets, view.view_proj, view.eye, d.visible);
  const ViewBlock block = block_of(view);
  device.queue.WriteBuffer(d.uniform, 0, &block, sizeof block);

  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = clear_rgba != nullptr ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  if (clear_rgba != nullptr) {
    colour.clearValue = {clear_rgba[0], clear_rgba[1], clear_rgba[2], clear_rgba[3]};
  }
  wgpu::RenderPassDescriptor rp{};
  rp.colorAttachmentCount = 1;
  rp.colorAttachments = &colour;
  wgpu::RenderPassDepthStencilAttachment depth_attachment{};
  depth_attachment.view = depth;
  depth_attachment.depthLoadOp = clear_rgba != nullptr ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
  depth_attachment.depthStoreOp = wgpu::StoreOp::Store;
  depth_attachment.depthClearValue = 1.0f;
  if (d.depth) rp.depthStencilAttachment = &depth_attachment;
  wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
  pass.SetPipeline(d.pipeline);
  pass.SetBindGroup(0, d.group);
  pass.SetVertexBuffer(0, d.positions);
  pass.SetIndexBuffer(d.indices, wgpu::IndexFormat::Uint32);
  // One indexed draw a run of meshlets that follow each other in the list.
  size_t i = 0;
  while (i < d.visible.size()) {
    const uint32_t first = d.visible[i];
    uint32_t count = 0;
    size_t j = i;
    while (j < d.visible.size() && d.visible[j] == first + static_cast<uint32_t>(j - i)) {
      count += d.meshlets[d.visible[j]].triangle_count * 3;
      ++j;
    }
    pass.DrawIndexed(count, 1, d.first_index[first], 0, 0);
    i = j;
  }
  pass.End();
}

}  // namespace ge::render
