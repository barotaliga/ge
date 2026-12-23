// The shadows bodies cast on a 46 map's classic picture (cast_shadows.hpp): a mesh's far side and
// where it ends, a view's batches gathered, and the count and the dimming drawn.
//
// ge:summary Cast shadows: where a mesh's far side ends, batches a view, the count drawn, the dim
// ge:keywords cast-shadows stencil-shadow shadow-volume silhouette add_cast_edges stage_cast_view
// ge:keywords encode_cast_shadows
// ge:skill brush render
// ge:test tests/brush_cast_shadows_test.cpp
#include "brush/app/cast_shadows.hpp"

#include <algorithm>
#include <cstddef>

#include "brush/app/cast_shadows.wgsl.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/material.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {
namespace {

namespace r = ge::render;

constexpr wgpu::TextureFormat kCount = wgpu::TextureFormat::R8Unorm;

uint64_t edge_key(uint32_t from, uint32_t to) { return uint64_t(from) << 32 | to; }

// A point (`w` 1) or a way (`w` 0) of the mesh's own in the map's axes.
void to_map(const ScenePlace& place, const float at[3], float w, float out[3]) {
  for (int k = 0; k < 3; ++k) {
    out[k] = place.origin[k] * w + at[0] * place.axis[0][k] + at[1] * place.axis[1][k] +
             at[2] * place.axis[2][k];
  }
}

// Whether the box round a body's vertices lies wholly beyond one of the picture's planes.
bool off_picture(std::span<const PlacedMesh> body, const SceneSight& sight) {
  float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
  for (const PlacedMesh& mesh : body) {
    for (const SceneVertex& v : mesh.vertices) {
      for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], v.pos[k]);
        hi[k] = std::max(hi[k], v.pos[k]);
      }
    }
  }
  if (lo[0] > hi[0]) return true;
  float corners[8][3];
  for (int c = 0; c < 8; ++c) {
    const float at[3] = {(c & 1) != 0 ? hi[0] : lo[0], (c & 2) != 0 ? hi[1] : lo[1],
                         (c & 4) != 0 ? hi[2] : lo[2]};
    to_map(body.front().place, at, 1, corners[c]);
  }
  for (int p = 0; p < sight.plane_count; ++p) {
    const float* plane = sight.planes[p];
    const auto beyond = [&](const float(&at)[3]) {
      return at[0] * plane[0] + at[1] * plane[1] + at[2] * plane[2] < plane[3];
    };
    if (std::all_of(std::begin(corners), std::end(corners), beyond)) return true;
  }
  return false;
}

bool casts_in(const PlacedMesh& mesh, const MaterialScene& scene) {
  return mesh.fog < 0 && mesh.material < scene.materials.size() &&
         scene.materials[mesh.material].material.sort == sort_class::kOpaque;
}

uint32_t side_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines, const CastShadows& cast,
                       const wgpu::ShaderModule& module, wgpu::TextureFormat depth, bool up,
                       bool mirrored) {
  wgpu::VertexAttribute attrs[3] = {};
  const uint64_t offsets[3] = {offsetof(CastSide, from), offsetof(CastSide, to),
                               offsetof(CastSide, sweep)};
  for (uint32_t i = 0; i < 3; ++i) {
    attrs[i].shaderLocation = i;
    attrs[i].offset = offsets[i];
    attrs[i].format = wgpu::VertexFormat::Float32x3;
  }
  wgpu::VertexBufferLayout layout{};
  layout.arrayStride = sizeof(CastSide);
  layout.stepMode = wgpu::VertexStepMode::Instance;
  layout.attributeCount = 3;
  layout.attributes = attrs;
  wgpu::BlendState blend{};
  blend.color.srcFactor = blend.color.dstFactor = wgpu::BlendFactor::One;
  blend.color.operation = up ? wgpu::BlendOperation::Add : wgpu::BlendOperation::ReverseSubtract;
  wgpu::ColorTargetState target{};
  target.format = kCount;
  target.blend = &blend;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_side";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::DepthStencilState against{};
  against.format = depth;
  against.depthWriteEnabled = false;
  against.depthCompare = wgpu::CompareFunction::LessEqual;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = up ? "material.cast.up" : "material.cast.down";
  desc.layout = r::make_pipeline_layout(device, "material.cast", {cast.view_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_side";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &layout;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.frontFace = wgpu::FrontFace::CCW;
  desc.primitive.cullMode = up != mirrored ? wgpu::CullMode::Back : wgpu::CullMode::Front;
  desc.depthStencil = &against;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

}  // namespace

void add_cast_edges(const PlacedMesh& mesh, const CastRules& rules, std::vector<CastSide>* out) {
  const auto count = uint32_t(mesh.vertices.size());
  // The edges of the triangles turned from the light, each run with the triangle on its right.
  std::vector<uint64_t> edges;
  edges.reserve(mesh.indices.size());
  for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
    const uint32_t c[3] = {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]};
    if (c[0] >= count || c[1] >= count || c[2] >= count) continue;
    const float* p[3] = {mesh.vertices[c[0]].pos, mesh.vertices[c[1]].pos, mesh.vertices[c[2]].pos};
    float u[3], v[3];
    for (int k = 0; k < 3; ++k) {
      u[k] = p[1][k] - p[0][k];
      v[k] = p[2][k] - p[0][k];
    }
    const float turned = (u[1] * v[2] - u[2] * v[1]) * mesh.light_from[0] +
                         (u[2] * v[0] - u[0] * v[2]) * mesh.light_from[1] +
                         (u[0] * v[1] - u[1] * v[0]) * mesh.light_from[2];
    if (!(turned < 0)) continue;
    for (int k = 0; k < 3; ++k) edges.push_back(edge_key(c[(k + 1) % 3], c[k]));
  }
  std::sort(edges.begin(), edges.end());
  float sweep[3];
  const float away[3] = {-mesh.light_from[0] * rules.reach, -mesh.light_from[1] * rules.reach,
                         -mesh.light_from[2] * rules.reach};
  to_map(mesh.place, away, 0, sweep);
  for (const uint64_t edge : edges) {
    const auto from = uint32_t(edge >> 32), to = uint32_t(edge);
    if (std::binary_search(edges.begin(), edges.end(), edge_key(to, from))) continue;
    CastSide& side = out->emplace_back();
    to_map(mesh.place, mesh.vertices[from].pos, 1, side.from);
    to_map(mesh.place, mesh.vertices[to].pos, 1, side.to);
    std::copy_n(sweep, 3, side.sweep);
  }
}

void create_cast_shadows(gpu::Device& device, gpu::PipelineSet& pipelines, CastShadows& cast,
                         wgpu::TextureFormat colour, wgpu::TextureFormat depth) {
  cast.view_layout = r::make_layout(device, "material.cast", {r::Slot::uniform},
                                    wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  cast.count_layout = r::make_layout(device, "material.cast.count", {r::Slot::texture},
                                     wgpu::ShaderStage::Fragment);
  for (int v = 0; v < 2; ++v) {
    cast.blocks[v] = r::make_buffer(device, "material.cast.block", sizeof(CastBlock),
                                    wgpu::BufferUsage::Uniform);
    cast.groups[v] = r::make_group(device, "material.cast", cast.view_layout, {cast.blocks[v]});
  }
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::cast_shadows, "material.cast");
  for (int mirrored = 0; mirrored < 2; ++mirrored) {
    cast.up[mirrored] = side_pipeline(device, pipelines, cast, module, depth, true, mirrored != 0);
    cast.down[mirrored] =
        side_pipeline(device, pipelines, cast, module, depth, false, mirrored != 0);
  }
  // What is there times the dim; the frame keeps no alpha of its own.
  wgpu::BlendState blend{};
  blend.color.srcFactor = wgpu::BlendFactor::Zero;
  blend.color.dstFactor = wgpu::BlendFactor::Src;
  blend.alpha.srcFactor = wgpu::BlendFactor::Zero;
  blend.alpha.dstFactor = wgpu::BlendFactor::One;
  wgpu::ColorTargetState target{};
  target.format = colour;
  target.blend = &blend;
  target.writeMask =
      wgpu::ColorWriteMask::Red | wgpu::ColorWriteMask::Green | wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_dim";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.cast.dim";
  desc.layout =
      r::make_pipeline_layout(device, "material.cast.dim", {cast.view_layout, cast.count_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_whole";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  cast.dim = pipelines.add_render(device, desc);
  cast.made = true;
}

void clear_cast_shadows(CastShadows& cast) {
  cast.staged.clear();
  for (std::vector<CastRun>& runs : cast.runs) runs.clear();
}

void stage_cast_view(CastShadows& cast, const CastRules& rules, const MaterialScene& scene,
                     std::span<const PlacedMesh> meshes, const CastView& view) {
  if (!cast.made || !rules.on || view.view > 1) return;
  std::vector<CastRun>& runs = cast.runs[view.view];
  const uint8_t elsewhere = view.view == 0 ? 2 : 1;  // PlacedMesh::shown of the other view
  for (size_t first = 0, end = 0; first < meshes.size(); first = end) {
    end = first + 1;
    const uint32_t body = meshes[first].cast;
    if (body == 0) continue;
    while (end < meshes.size() && meshes[end].cast == body) ++end;
    if (meshes[first].shown == elsewhere) continue;
    if (off_picture(meshes.subspan(first, end - first), *view.sight)) continue;
    for (size_t from = first; from < end;) {
      // One batch: the meshes from here on that fit in it, the first whatever it holds.
      size_t vertices = 0, indices = 0, to = from;
      for (; to < end; ++to) {
        if (!casts_in(meshes[to], scene)) continue;
        const size_t v = meshes[to].vertices.size(), i = meshes[to].indices.size();
        if (vertices != 0 &&
            (vertices + v >= rules.batch || indices + i >= size_t(rules.batch) * 6))
          break;
        vertices += v;
        indices += i;
      }
      if (vertices != 0 && vertices < rules.batch / 2) {
        const auto start = uint32_t(cast.staged.size());
        for (size_t m = from; m < to; ++m)
          if (casts_in(meshes[m], scene)) add_cast_edges(meshes[m], rules, &cast.staged);
        const uint32_t count = uint32_t(cast.staged.size()) - start;
        if (count != 0) runs.push_back({start, count});
      }
      from = to;
    }
  }
  if (runs.empty()) return;
  cast.mirrored[view.view] = view.mirrored;
  CastBlock& block = cast.views[view.view];
  for (size_t col = 0; col < 4; ++col)
    for (size_t row = 0; row < 4; ++row) block.clip[col * 4 + row] = view.rows[row][col];
  std::copy_n(view.keep, 4, block.keep);
  block.dim[0] = rules.dim;
}

void send_cast_shadows(gpu::Device& device, CastShadows& cast) {
  if (cast.staged.empty()) return;
  const auto sides = uint32_t(cast.staged.size());
  if (sides > cast.room) {
    cast.room = std::max({sides, cast.room * 2, 4096u});
    cast.sides = r::make_buffer(device, "material.cast.sides",
                                uint64_t(cast.room) * sizeof(CastSide), wgpu::BufferUsage::Vertex);
  }
  for (size_t v = 0; v < 2; ++v)
    if (!cast.runs[v].empty())
      device.queue.WriteBuffer(cast.blocks[v], 0, &cast.views[v], sizeof(CastBlock));
  device.queue.WriteBuffer(cast.sides, 0, cast.staged.data(), size_t(sides) * sizeof(CastSide));
}

void encode_cast_shadows(gpu::Device& device, CastShadows& cast, const gpu::PipelineSet& pipelines,
                         wgpu::CommandEncoder& encoder, uint32_t view, const gpu::Target& colour,
                         const wgpu::TextureView& depth) {
  if (view > 1 || cast.runs[view].empty()) return;
  if (cast.count.width != colour.width || cast.count.height != colour.height) {
    cast.count =
        gpu::create_target(device, "material.cast.count", colour.width, colour.height, kCount);
    cast.count_group =
        r::make_group(device, "material.cast.count", cast.count_layout, {cast.count.view});
  }
  const int mirrored = cast.mirrored[view] ? 1 : 0;
  {
    wgpu::RenderPassColorAttachment count{};
    count.view = cast.count.view;
    count.loadOp = wgpu::LoadOp::Clear;
    count.storeOp = wgpu::StoreOp::Store;
    count.clearValue = {0, 0, 0, 0};
    wgpu::RenderPassDepthStencilAttachment against{};
    against.view = depth;
    against.depthReadOnly = true;
    wgpu::RenderPassDescriptor desc{};
    desc.label = "material.cast.count";
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &count;
    desc.depthStencilAttachment = &against;
    wgpu::RenderPassEncoder pass = gpu::begin_render_pass(encoder, desc);
    pass.SetBindGroup(0, cast.groups[view]);
    pass.SetVertexBuffer(0, cast.sides);
    for (const CastRun& run : cast.runs[view]) {
      for (const uint32_t pipeline : {cast.up[mirrored], cast.down[mirrored]}) {
        pass.SetPipeline(pipelines.render(pipeline));
        pass.Draw(6, run.count, 0, run.first);
      }
    }
    pass.End();
  }
  wgpu::RenderPassColorAttachment onto{};
  onto.view = colour.view;
  onto.loadOp = wgpu::LoadOp::Load;
  onto.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.label = "material.cast.dim";
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &onto;
  wgpu::RenderPassEncoder pass = gpu::begin_render_pass(encoder, desc);
  pass.SetPipeline(pipelines.render(cast.dim));
  pass.SetBindGroup(0, cast.groups[view]);
  pass.SetBindGroup(1, cast.count_group);
  pass.Draw(3);
  pass.End();
}

}  // namespace ge::brush::app
