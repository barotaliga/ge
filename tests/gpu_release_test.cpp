// Graphics memory goes when its last handle does. A map's worth of textures and buffers is made,
// drawn from and let go, over and over, as a server that changes maps every minute asks: nothing
// may be refused by the device, also when the map goes while its last frame is still being
// recorded, and the process's memory (where the GPU is the CPU, as in the container) must not grow
// by the maps. The browser's half (engine/gpu/web_release.cpp) counts by the same rules.
//
// ge:summary Tests that textures and buffers let go are freed, map after map, mid-frame too
// ge:keywords test gpu memory leak release destroy texture buffer map-change rss
// ge:skill gpu testing
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"

namespace {

constexpr uint32_t kSide = 2048, kLayers = 4;  // 64 MiB of texels
constexpr int kMaps = 24;                      // 1.5 GiB in all, were none freed

// The process's resident memory in MiB; 0 where /proc does not say.
long resident_mib() {
  std::ifstream in("/proc/self/statm");
  long total = 0, resident = 0;
  return in >> total >> resident ? resident * 4 / 1024 : 0;
}

struct Map {
  wgpu::BindGroup group;  // all a pass keeps: the texture and the buffer live by it
};

Map load(ge::gpu::Device& d, const wgpu::BindGroupLayout& layout,
         const std::vector<uint8_t>& texels) {
  wgpu::TextureDescriptor desc{};
  desc.label = "test.map";
  desc.size = {kSide, kSide, kLayers};
  desc.format = wgpu::TextureFormat::RGBA8Unorm;
  desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  const wgpu::Texture texture = d.device.CreateTexture(&desc);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = texture;
  wgpu::TexelCopyBufferLayout rows{};
  rows.bytesPerRow = kSide * 4;
  rows.rowsPerImage = kSide;
  d.queue.WriteTexture(&dst, texels.data(), texels.size(), &rows, &desc.size);
  wgpu::BufferDescriptor bd{};
  bd.label = "test.map.block";
  bd.size = 256;
  bd.usage = wgpu::BufferUsage::Uniform;
  wgpu::TextureViewDescriptor all{};
  all.dimension = wgpu::TextureViewDimension::e2DArray;
  wgpu::BindGroupEntry entries[2]{};
  entries[0].binding = 0;
  entries[0].buffer = d.device.CreateBuffer(&bd);
  entries[1].binding = 1;
  entries[1].textureView = texture.CreateView(&all);
  wgpu::BindGroupDescriptor gd{};
  gd.label = "test.map";
  gd.layout = layout;
  gd.entryCount = 2;
  gd.entries = entries;
  return {d.device.CreateBindGroup(&gd)};
}

}  // namespace

TEST(a_map_let_go_gives_its_memory_back) {
  ge::gpu::DeviceOptions options{};
  options.label = "test.release";
  options.validation = 1;
  const auto d = ge::test::test_device(options);
  if (!d) return;
  constexpr const char* kShader = R"(
@group(0) @binding(0) var<uniform> block: vec4f;
@group(0) @binding(1) var map: texture_2d_array<f32>;
@vertex fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  return vec4f(vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0, 0.0, 1.0);
}
@fragment fn fs_main() -> @location(0) vec4f {
  return textureLoad(map, vec2i(7, 7), 3, 0) + block;
}
)";
  wgpu::ShaderSourceWGSL source{};
  source.code = kShader;
  wgpu::ShaderModuleDescriptor md{};
  md.nextInChain = &source;
  const wgpu::ShaderModule module = d->device.CreateShaderModule(&md);
  wgpu::ColorTargetState colour{};
  colour.format = ge::gpu::create_target(*d, "test.format", 1, 1).texture.GetFormat();
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor pd{};
  pd.vertex.module = module;
  pd.fragment = &fragment;
  const wgpu::RenderPipeline pipeline = d->device.CreateRenderPipeline(&pd);
  const wgpu::BindGroupLayout layout = pipeline.GetBindGroupLayout(0);

  const std::vector<uint8_t> texels(size_t{kSide} * kSide * 4 * kLayers, 0xff);
  long settled = 0;
  for (int i = 0; i < kMaps; i++) {
    const ge::gpu::Target target = ge::gpu::create_target(*d, "test.frame", 2, 2);
    Map map = load(*d, layout, texels);
    wgpu::RenderPassColorAttachment into{};
    into.view = target.view;
    into.loadOp = wgpu::LoadOp::Clear;
    into.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor rd{};
    rd.colorAttachmentCount = 1;
    rd.colorAttachments = &into;
    wgpu::CommandEncoder encoder = d->device.CreateCommandEncoder();
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rd);
    pass.SetPipeline(pipeline);
    pass.SetBindGroup(0, map.group);
    pass.Draw(3);
    pass.End();
    if (i % 2) map = {};  // gone while the frame that drew it is still being recorded
    const wgpu::CommandBuffer commands = encoder.Finish();
    d->queue.Submit(1, &commands);
    const ge::gpu::Image image = ge::gpu::read_now(*d, target);
    CHECK_MSG(image.rgba[0] == 0xff, "map " + std::to_string(i) + " drew nothing");
    if (i == 5) settled = resident_mib();
  }
  CHECK(d->errors == 0);
  // The maps after the sixth are 1.1 GiB: a few may still wait for the GPU, never most of them.
  const long grown = resident_mib() - settled;
  std::fprintf(stderr, "grown by %ld MiB over %d maps of 64\n", grown, kMaps - 6);
  if (settled > 0) CHECK_MSG(grown < 400, "grew by " + std::to_string(grown) + " MiB");
}
