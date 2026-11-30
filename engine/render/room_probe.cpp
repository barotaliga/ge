// The room round the eye (room_probe.hpp): the cube, its faces' views and the keep pass.
//
// ge:summary The room round the eye: the cube, the faces' matrices and the keep pass
// ge:keywords room-probe cube_face_matrices create_room_probe encode_room_probe_keep cubemap
// ge:skill render
// ge:test tests/render_room_probe_test.cpp
#include "render/room_probe.hpp"

#include <cstring>

#include "render/room_probe_keep.wgsl.hpp"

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

wgpu::Texture cube_texture(gpu::Device& device, const char* label, uint32_t size) {
  wgpu::TextureDescriptor desc{};
  desc.label = label;
  desc.size = {size, size, 6};
  desc.format = kHdrFormat;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  return device.device.CreateTexture(&desc);
}

wgpu::TextureView cube_view(const wgpu::Texture& t) {
  wgpu::TextureViewDescriptor v{};
  v.dimension = wgpu::TextureViewDimension::Cube;
  v.arrayLayerCount = 6;
  return t.CreateView(&v);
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

void create_room_probe(gpu::Device& device, gpu::PipelineSet& pipelines, RoomProbe& probe,
                       uint32_t size) {
  probe.size = size;
  probe.cube = cube_texture(device, "room_probe", size);
  probe.cube_view = cube_view(probe.cube);
  for (int f = 0; f < 6; ++f) {
    wgpu::TextureViewDescriptor v{};
    v.dimension = wgpu::TextureViewDimension::e2D;
    v.baseArrayLayer = static_cast<uint32_t>(f);
    v.arrayLayerCount = 1;
    probe.layer_views[f] = probe.cube.CreateView(&v);
  }
  probe.layout = make_layout(device, "room_probe.keep", {Slot::texture, Slot::depth, Slot::uniform},
                             wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::room_probe_keep, "room_probe.keep");
  wgpu::ColorTargetState colour{};
  colour.format = kHdrFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "room_probe.keep";
  desc.layout = make_pipeline_layout(device, "room_probe.keep", {probe.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.fragment = &fragment;
  probe.p_keep = pipelines.add_render(device, desc);
}

void bind_room_probe_face(gpu::Device& device, RoomProbe& probe, int face,
                          const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                          const wgpu::Buffer& uniforms) {
  probe.keep[face] = make_group(device, "room_probe.keep", probe.layout, {colour, depth, uniforms});
}

void encode_room_probe_keep(const RoomProbe& probe, const gpu::PipelineSet& pipelines,
                            FrameRecorder& rec, wgpu::CommandEncoder& encoder, int face,
                            const char* label, int part, int parts) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = probe.layer_views[face];
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, label, part, parts);
  pass.SetPipeline(pipelines.render(probe.p_keep));
  pass.SetBindGroup(0, probe.keep[face]);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

}  // namespace ge::render
