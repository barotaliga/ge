// A 46 map's frame shown as it is made (material_lines.hpp): the triangles' cover, the lines
// gathered from the frame's draws, the pipeline and its one draw.
//
// ge:summary Triangle edges, normals and overdraw gathered from a material draw's calls; drawn
// ge:keywords material lines gather_material_lines clip_triangle_cover overdraw r_showtris
// ge:skill brush render
#include "brush/app/material_lines.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_lines.wgsl.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

namespace r = ge::render;

namespace {

struct LinesBlock {
  float clip[16];  // column by column
  float colour[4];
};

using Corner = std::array<float, 4>;

// The polygon `in` cut to where `side(p)` is not negative.
template <class Side>
void cut(const std::vector<Corner>& in, std::vector<Corner>& out, Side side) {
  out.clear();
  for (size_t i = 0; i < in.size(); ++i) {
    const Corner& p = in[i];
    const Corner& q = in[(i + 1) % in.size()];
    const float sp = side(p), sq = side(q);
    if (sp >= 0) out.push_back(p);
    if ((sp >= 0) != (sq >= 0)) {
      const float t = sp / (sp - sq);
      Corner m;
      for (int k = 0; k < 4; ++k) m[size_t(k)] = p[size_t(k)] + (q[size_t(k)] - p[size_t(k)]) * t;
      out.push_back(m);
    }
  }
}

// A point of a model's space placed in the map by a record's rows.
void placed(const float place[3][4], const float at[3], float out[3]) {
  for (int k = 0; k < 3; ++k) {
    out[k] = place[k][0] * at[0] + place[k][1] * at[1] + place[k][2] * at[2] + place[k][3];
  }
}

void clip_of(const float rows[4][4], const float at[3], float out[4]) {
  for (int k = 0; k < 4; ++k) {
    out[k] = rows[k][0] * at[0] + rows[k][1] * at[1] + rows[k][2] * at[2] + rows[k][3];
  }
}

}  // namespace

double clip_triangle_cover(const float a[4], const float b[4], const float c[4], bool* front) {
  // Near the eye a corner's w runs to nothing: cut there, then at the picture's four edges.
  constexpr float kNear = 1e-3f;
  std::vector<Corner> poly = {Corner{a[0], a[1], a[2], a[3]}, Corner{b[0], b[1], b[2], b[3]},
                              Corner{c[0], c[1], c[2], c[3]}};
  std::vector<Corner> next;
  cut(poly, next, [](const Corner& p) { return p[3] - kNear; });
  poly.swap(next);
  cut(poly, next, [](const Corner& p) { return p[3] - p[0]; });
  poly.swap(next);
  cut(poly, next, [](const Corner& p) { return p[3] + p[0]; });
  poly.swap(next);
  cut(poly, next, [](const Corner& p) { return p[3] - p[1]; });
  poly.swap(next);
  cut(poly, next, [](const Corner& p) { return p[3] + p[1]; });
  poly.swap(next);
  if (front != nullptr) *front = true;
  if (poly.size() < 3) return 0;
  double twice = 0;
  for (size_t i = 0; i < poly.size(); ++i) {
    const Corner& p = poly[i];
    const Corner& q = poly[(i + 1) % poly.size()];
    const double px = double(p[0]) / p[3], py = double(p[1]) / p[3];
    const double qx = double(q[0]) / q[3], qy = double(q[1]) / q[3];
    twice += px * qy - qx * py;
  }
  if (front != nullptr) *front = twice >= 0;
  // The picture spans -1..1 each way: four in all.
  return (twice < 0 ? -twice : twice) * 0.5 / 4.0;
}

void gather_material_lines(const MaterialDraw& d, const MaterialView& view, const float rows[4][4],
                           std::vector<float>* points, double* overdraw) {
  if (points != nullptr) points->clear();
  if (overdraw != nullptr) *overdraw = 0;
  const bool tris = points != nullptr && view.show_tris;
  const bool normals = points != nullptr && view.show_normals;
  const bool count = overdraw != nullptr && view.measure_overdraw;
  if ((!tris && !normals && !count) || d.scene == nullptr) return;
  const MaterialScene& scene = *d.scene;
  // A pipeline's face culled, by its number.
  std::vector<uint8_t> culls(d.pipelines.size() + 1, uint8_t(Cull::none));
  for (const auto& [state, id] : d.pipelines) {
    if (id >= culls.size()) culls.resize(size_t(id) + 1, uint8_t(Cull::none));
    culls[id] = std::get<4>(state);
  }
  std::vector<uint32_t> stamp;  // a vertex's normal drawn for this call already
  uint32_t mark = 0;
  const auto push = [&](const float p[3]) {
    if (points->size() / 3 >= kMostLinePoints) return;
    points->insert(points->end(), p, p + 3);
  };
  double cover = 0;
  const MaterialDraw::Call* last = nullptr;
  for (size_t i = d.portal_calls; i < d.calls.size() && i < d.staged.size(); ++i) {
    const MaterialDraw::Call& call = d.calls[i];
    if (call.from == 3) continue;  // a model played on the GPU: its places are made there
    const std::span<const SceneVertex> vertices =
        call.from == 1 ? std::span<const SceneVertex>(d.own_staged)
                       : std::span<const SceneVertex>(scene.vertices);
    const std::span<const uint32_t> indices = call.from == 0
                                                  ? std::span<const uint32_t>(scene.indices)
                                                  : std::span<const uint32_t>(d.own_index_staged);
    if (size_t(call.first) + call.count > indices.size()) continue;
    // The sky is painted round the eye, not shown as triangles: only its cover counts.
    const bool sky = d.staged[i].at_far != 0;
    const float(*place)[4] = d.staged[i].place;
    // The stages of one surface after the first: its lines are there already.
    const bool again = last != nullptr && last->from == call.from && last->first == call.first &&
                       last->base == call.base && last->count == call.count;
    last = &call;
    const auto culled = Cull(call.pipeline < culls.size() ? culls[call.pipeline] : 2);
    if (normals && !again && !sky) {
      ++mark;
      if (stamp.size() < vertices.size()) stamp.resize(vertices.size(), 0);
    }
    for (uint32_t t = 0; t + 2 < call.count; t += 3) {
      float at[3][3];
      bool whole = true;
      for (int k = 0; k < 3; ++k) {
        const uint32_t v = indices[call.first + t + uint32_t(k)] + call.base;
        if (v >= vertices.size()) {
          whole = false;
          break;
        }
        placed(place, vertices[v].pos, at[k]);
        if (normals && !again && !sky && stamp[v] != mark) {
          stamp[v] = mark;
          float n[3], tip[3];
          const float local[3] = {vertices[v].pos[0] + 2 * vertices[v].nrm[0],
                                  vertices[v].pos[1] + 2 * vertices[v].nrm[1],
                                  vertices[v].pos[2] + 2 * vertices[v].nrm[2]};
          placed(place, local, tip);
          std::copy_n(at[k], 3, n);
          push(n);
          push(tip);
        }
      }
      if (!whole) continue;
      if (tris && !again && !sky) {
        for (int k = 0; k < 3; ++k) {
          push(at[k]);
          push(at[(k + 1) % 3]);
        }
      }
      if (count) {
        float ca[4], cb[4], cc[4];
        clip_of(rows, at[0], ca);
        clip_of(rows, at[1], cb);
        clip_of(rows, at[2], cc);
        bool front = true;
        const double part = clip_triangle_cover(ca, cb, cc, &front);
        if ((culled == Cull::front && !front) || (culled == Cull::back && front)) continue;
        cover += part;
      }
    }
  }
  if (overdraw != nullptr) *overdraw = cover;
}

void create_material_lines(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialLines& lines,
                           wgpu::TextureFormat colour, wgpu::TextureFormat depth) {
  lines.layout = r::make_layout(device, "material.lines", {r::Slot::uniform},
                                wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  lines.block = r::make_buffer(device, "material.lines.block", sizeof(LinesBlock),
                               wgpu::BufferUsage::Uniform);
  lines.group = r::make_group(device, "material.lines", lines.layout, {lines.block});
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material_lines, "material.lines");
  wgpu::VertexAttribute attribute{};
  attribute.format = wgpu::VertexFormat::Float32x3;
  attribute.offset = 0;
  attribute.shaderLocation = 0;
  wgpu::VertexBufferLayout layout{};
  layout.arrayStride = 3 * sizeof(float);
  layout.attributeCount = 1;
  layout.attributes = &attribute;
  wgpu::ColorTargetState target{};
  target.format = colour;
  target.writeMask =
      wgpu::ColorWriteMask::Red | wgpu::ColorWriteMask::Green | wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::DepthStencilState over{};
  over.format = depth;
  over.depthWriteEnabled = false;
  over.depthCompare = wgpu::CompareFunction::Always;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.lines";
  desc.layout = r::make_pipeline_layout(device, "material.lines", {lines.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &layout;
  desc.primitive.topology = wgpu::PrimitiveTopology::LineList;
  desc.depthStencil = depth == wgpu::TextureFormat::Undefined ? nullptr : &over;
  desc.fragment = &fragment;
  lines.pipeline = pipelines.add_render(device, desc);
  lines.made = true;
}

void prepare_material_lines(gpu::Device& device, MaterialLines& lines,
                            const std::vector<float>& points, const float rows[4][4], float white) {
  lines.count = 0;
  if (!lines.made || points.size() < 6) return;
  const auto ends = uint32_t(std::min<size_t>(points.size() / 3, kMostLinePoints)) & ~1u;
  if (ends > lines.room) {
    lines.room = std::max(ends, std::min(lines.room * 2, kMostLinePoints));
    lines.points =
        r::make_buffer(device, "material.lines.points", uint64_t(lines.room) * 3 * sizeof(float),
                       wgpu::BufferUsage::Vertex);
  }
  device.queue.WriteBuffer(lines.points, 0, points.data(), size_t(ends) * 3 * sizeof(float));
  LinesBlock block{};
  for (size_t col = 0; col < 4; ++col)
    for (size_t row = 0; row < 4; ++row) block.clip[col * 4 + row] = rows[row][col];
  for (int k = 0; k < 3; ++k) block.colour[k] = white;
  block.colour[3] = 1;
  device.queue.WriteBuffer(lines.block, 0, &block, sizeof block);
  lines.count = ends;
}

void encode_material_lines(const MaterialLines& lines, const gpu::PipelineSet& pipelines,
                           wgpu::RenderPassEncoder& pass) {
  if (lines.count < 2) return;
  pass.SetPipeline(pipelines.render(lines.pipeline));
  pass.SetBindGroup(0, lines.group);
  pass.SetVertexBuffer(0, lines.points);
  pass.Draw(lines.count);
}

}  // namespace ge::brush::app
