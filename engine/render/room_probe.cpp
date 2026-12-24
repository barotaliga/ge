// The room round the eye (room_probe.hpp): the cube, its faces' views, the keep pass and the
// softened levels.
//
// ge:summary The room round the eye: the cube, the faces' matrices, the keep and soften passes
// ge:keywords room-probe cube_face_matrices create_room_probe encode_room_probe_keep cubemap
// ge:skill render
// ge:test tests/render_room_probe_test.cpp
#include "render/room_probe.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "render/room_probe_keep.wgsl.hpp"
#include "render/room_probe_soften.wgsl.hpp"

namespace ge::render {

namespace {

// Each face's screen right (sc), screen down (tc) and axis (ma), as an axis 0..2 and a sign: the
// cube texture's own face table, so a face drawn by these views samples back along its direction.
struct FaceAxes {
  int sc, tc, ma;
  float s_sc, s_tc, s_ma;
};
constexpr FaceAxes kFaces[6] = {
    {2, 1, 0, -1, -1, +1},  // +x
    {2, 1, 0, +1, -1, -1},  // -x
    {0, 2, 1, +1, +1, +1},  // +y
    {0, 2, 1, +1, -1, -1},  // -y
    {0, 1, 2, +1, -1, +1},  // +z
    {0, 1, 2, -1, -1, -1},  // -z
};

wgpu::Texture cube_texture(gpu::Device& device, const char* label, uint32_t size,
                           uint32_t levels = 1, uint32_t rooms = 1) {
  wgpu::TextureDescriptor desc{};
  desc.label = label;
  desc.size = {size, size, 6 * rooms};
  desc.format = kHdrFormat;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
               wgpu::TextureUsage::CopyDst;
  if (levels > 1) desc.usage |= wgpu::TextureUsage::StorageBinding;
  desc.mipLevelCount = levels;
  return device.device.CreateTexture(&desc);
}

// Room `room`'s levels `level` on (`count`; none given: all of them).
wgpu::TextureView cube_view(const wgpu::Texture& t, uint32_t level = 0,
                            uint32_t count = wgpu::kMipLevelCountUndefined, uint32_t room = 0) {
  wgpu::TextureViewDescriptor v{};
  v.baseMipLevel = level;
  v.mipLevelCount = count;
  v.dimension = wgpu::TextureViewDimension::Cube;
  v.baseArrayLayer = 6 * room;
  v.arrayLayerCount = 6;
  return t.CreateView(&v);
}

void create_soften(gpu::Device& device, gpu::PipelineSet& pipelines, RoomProbe& probe) {
  wgpu::SamplerDescriptor sd{};
  sd.label = "room_probe.linear";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  probe.sampler = device.device.CreateSampler(&sd);
  probe.soften_layout =
      make_layout(device, "room_probe.soften", {Slot::cube, Slot::sampler, Slot::store_layers},
                  wgpu::ShaderStage::Compute);
  wgpu::ComputePipelineDescriptor desc{};
  desc.compute.module = gpu::create_shader(device, wgsl::room_probe_soften, "room_probe.soften");
  desc.layout = make_pipeline_layout(device, "room_probe.soften", {probe.soften_layout});
  wgpu::ConstantEntry still{};
  still.key = "kStill";
  still.value = probe.still ? 1 : 0;
  desc.compute.constantCount = 1;
  desc.compute.constants = &still;
  desc.label = "room_probe.soften.first";
  desc.compute.entryPoint = "first";
  probe.p_first = pipelines.add_compute(device, desc);
  desc.label = "room_probe.soften.next";
  desc.compute.entryPoint = "next";
  probe.p_next = pipelines.add_compute(device, desc);
  for (uint32_t room = 0; room < probe.rooms; ++room)
    for (uint32_t level = 1; level < probe.levels; ++level) {
      wgpu::TextureViewDescriptor v{};
      v.dimension = wgpu::TextureViewDimension::e2DArray;
      v.baseArrayLayer = 6 * room;
      v.arrayLayerCount = 6;
      v.baseMipLevel = level;
      v.mipLevelCount = 1;
      probe.soften.push_back(make_group(
          device, "room_probe.soften", probe.soften_layout,
          {cube_view(probe.cube, level - 1, 1, room), probe.sampler, probe.cube.CreateView(&v)}));
    }
}

}  // namespace

wgpu::Texture make_blank_cube(gpu::Device& device, const char* label, wgpu::TextureView& view) {
  wgpu::Texture t = cube_texture(device, label, 1);
  view = cube_view(t);
  return t;
}

void cube_face_matrices(int face, double near_m, float vp[16], float inv[16]) {
  const FaceAxes& a = kFaces[face];
  std::memset(vp, 0, 16 * sizeof(float));
  std::memset(inv, 0, 16 * sizeof(float));
  // clip = (sc, -tc, near, ma): the screen's right sc, its up -tc (rows run down tc), the depth
  // near / ma reversed, with no far plane.
  vp[a.sc * 4 + 0] = a.s_sc;
  vp[a.tc * 4 + 1] = -a.s_tc;
  vp[3 * 4 + 2] = static_cast<float>(near_m);
  vp[a.ma * 4 + 3] = a.s_ma;
  // (X, Y, Z) on the screen back: sc = X, tc = -Y, ma = 1, over w = Z / near.
  inv[0 * 4 + a.sc] = a.s_sc;
  inv[1 * 4 + a.tc] = -a.s_tc;
  inv[3 * 4 + a.ma] = a.s_ma;
  inv[2 * 4 + 3] = static_cast<float>(1 / near_m);
}

void frustum_rows(FrameUniforms& u) {
  // The planes off the matrix's rows, inside >= 0 and unit: left, right, bottom, top, near.
  const auto row = [&](int r, int k) { return u.view_proj[k * 4 + r]; };
  for (int k = 0; k < 4; ++k) {
    u.planes[0][k] = row(3, k) + row(0, k);
    u.planes[1][k] = row(3, k) - row(0, k);
    u.planes[2][k] = row(3, k) + row(1, k);
    u.planes[3][k] = row(3, k) - row(1, k);
    u.planes[4][k] = row(3, k) - row(2, k);
    u.planes[5][k] = 0;
  }
  for (int p = 0; p < 5; ++p) {
    const float* q = u.planes[p];
    const float len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
    for (int k = 0; k < 4; ++k) u.planes[p][k] /= len;
  }
}

void cube_face_uniforms(FrameUniforms& u, const double eye[3], int face, uint32_t size,
                        double near_m) {
  cube_face_matrices(face, near_m, u.view_proj, u.inv_view_proj);
  std::memcpy(u.prev_view_proj, u.view_proj, sizeof u.prev_view_proj);
  for (int i = 0; i < 3; ++i) {
    u.eye[i] = static_cast<float>(eye[i]);
    u.eye_delta[i] = 0;
  }
  for (float& j : u.jitter) j = 0;
  for (float& f : u.fog) f = 0;
  const float n = static_cast<float>(size);
  u.size[0] = u.size[1] = n;
  u.size[2] = u.size[3] = 1 / n;
  frustum_rows(u);
}

void create_room_probe(gpu::Device& device, gpu::PipelineSet& pipelines, RoomProbe& probe,
                       uint32_t size, bool soft) {
  create_room_probe(device, pipelines, probe,
                    RoomProbeSettings{.size = size, .soft = soft ? kRoomProbeSoft : 0});
}

void create_room_probe(gpu::Device& device, gpu::PipelineSet& pipelines, RoomProbe& probe,
                       const RoomProbeSettings& settings) {
  const uint32_t size = settings.size, soft = std::min(settings.soft, kRoomProbeMostSoft);
  probe.size = size;
  probe.rooms = std::max(settings.rooms, 1u);
  probe.still = settings.still;
  probe.levels = 1;
  while (probe.levels <= soft && (size >> probe.levels) >= 2) ++probe.levels;
  probe.cube = cube_texture(device, "room_probe", size, probe.levels, probe.rooms);
  if (probe.still) {
    wgpu::TextureViewDescriptor v{};
    v.dimension = wgpu::TextureViewDimension::CubeArray;
    v.arrayLayerCount = 6 * probe.rooms;
    probe.cube_view = probe.cube.CreateView(&v);
  } else {
    probe.cube_view = cube_view(probe.cube);
  }
  for (uint32_t layer = 0; layer < 6 * probe.rooms; ++layer) {
    wgpu::TextureViewDescriptor v{};
    v.dimension = wgpu::TextureViewDimension::e2D;
    v.baseArrayLayer = layer;
    v.arrayLayerCount = 1;
    v.mipLevelCount = 1;
    probe.layer_views.push_back(probe.cube.CreateView(&v));
  }
  probe.layout = make_layout(device, "room_probe.keep", {Slot::texture, Slot::depth, Slot::uniform},
                             wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::room_probe_keep, "room_probe.keep");
  wgpu::ColorTargetState colour{};
  colour.format = kHdrFormat;
  // A still room's face over the one it had: the colour by the pass's share, the distance as is.
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Constant,
                wgpu::BlendFactor::OneMinusConstant};
  if (probe.still) colour.blend = &over;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = probe.still ? "fs_still" : "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::ConstantEntry still[2] = {};
  still[0].key = "kSky";
  still[0].value = settings.sky;
  still[1].key = "kFine";
  still[1].value = std::max(settings.fine, 1u);
  if (probe.still) {
    fragment.constantCount = 2;
    fragment.constants = still;
  }
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "room_probe.keep";
  desc.layout = make_pipeline_layout(device, "room_probe.keep", {probe.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.fragment = &fragment;
  probe.p_keep = pipelines.add_render(device, desc);
  if (probe.levels > 1) create_soften(device, pipelines, probe);
}

void bind_room_probe_face(gpu::Device& device, RoomProbe& probe, int face,
                          const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                          const wgpu::Buffer& uniforms) {
  probe.keep[face] = make_group(device, "room_probe.keep", probe.layout, {colour, depth, uniforms});
}

void encode_room_probe_keep(const RoomProbe& probe, const gpu::PipelineSet& pipelines,
                            FrameRecorder& rec, wgpu::CommandEncoder& encoder, int face,
                            const char* label, int part, int parts, uint32_t room, double share) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = probe.layer_views[6 * room + static_cast<uint32_t>(face)];
  colour.loadOp = share < 1 ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, label, part, parts);
  pass.SetPipeline(pipelines.render(probe.p_keep));
  pass.SetBindGroup(0, probe.keep[face]);
  const wgpu::Color part_of{share, share, share, share};
  if (probe.still) pass.SetBlendConstant(&part_of);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

void encode_room_probe_soften(const RoomProbe& probe, const gpu::PipelineSet& pipelines,
                              FrameRecorder& rec, wgpu::CommandEncoder& encoder, uint32_t room) {
  // A pass a level, as each reads the one before (hiz.cpp).
  const int parts = static_cast<int>(probe.levels) - 1;
  for (int k = 0; k < parts; ++k) {
    wgpu::ComputePassEncoder pass = rec.compute_part(encoder, "room.soften", k, parts);
    pass.SetPipeline(pipelines.compute(k == 0 ? probe.p_first : probe.p_next));
    pass.SetBindGroup(0, probe.soften[room * (probe.levels - 1) + static_cast<uint32_t>(k)]);
    const uint32_t groups = ((probe.size >> (k + 1)) + 7) / 8;
    pass.DispatchWorkgroups(groups, groups, 6);
    ++rec.current().dispatches;
    pass.End();
  }
}

}  // namespace ge::render
