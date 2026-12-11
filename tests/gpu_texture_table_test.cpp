// The bindless texture table (engine/gpu/texture_table.hpp): slots handed out lowest first and
// taken back, and on a device with the resource table a fragment shader that reads three slots by
// number: two filled (red, green), the third empty (`hasResource` false: blue), then the first
// slot swapped for another texture; without the tier the table refuses with a player's reason.
//
// ge:summary Tests for the bindless texture table: slots, a shader reading textures by number
// ge:keywords test gpu bindless texture-table resource-table getresource hasresource
// ge:skill gpu testing
#include <cstdint>
#include <string>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu/texture_table.hpp"
#include "gpu_support.hpp"

namespace {

constexpr const char* kReader = R"(enable chromium_experimental_resource_table;

struct Out {
  @builtin(position) at: vec4f,
  @location(0) @interpolate(flat) slot: u32,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32, @builtin(instance_index) slot: u32) -> Out {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return Out(vec4f(p * 2.0 - 1.0, 0.0, 1.0), slot);
}

// One slot a draw (the instance's number): an index the same across the draw, as a material's is.
@fragment
fn fs_main(in: Out) -> @location(0) vec4f {
  let slot = in.slot;
  if (!hasResource<texture_2d<f32>>(slot)) {
    return vec4f(0.0, 0.0, 1.0, 1.0);
  }
  return textureLoad(getResource<texture_2d<f32>>(slot), vec2i(0, 0), 0);
}
)";

wgpu::Texture one_texel(ge::gpu::Device& d, uint8_t r, uint8_t g, uint8_t b) {
  wgpu::TextureDescriptor desc{};
  desc.size = {1, 1, 1};
  desc.format = wgpu::TextureFormat::RGBA8Unorm;
  desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  wgpu::Texture t = d.device.CreateTexture(&desc);
  const uint8_t texel[4] = {r, g, b, 255};
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = t;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = 4;
  layout.rowsPerImage = 1;
  const wgpu::Extent3D size{1, 1, 1};
  d.queue.WriteTexture(&dst, texel, sizeof texel, &layout, &size);
  return t;
}

// The three slots drawn into a 3 x 1 target, one draw a pixel, and read back.
ge::gpu::Image draw(ge::gpu::Device& d, const ge::gpu::TextureTable& table,
                    const wgpu::RenderPipeline& pipeline) {
  const ge::gpu::Target target = ge::gpu::create_target(d, "test.table", 3, 1);
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target.view;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  wgpu::RenderPassEncoder pass = e.BeginRenderPass(&desc);
  table.set_on(pass);
  pass.SetPipeline(pipeline);
  for (uint32_t slot = 0; slot < 3; ++slot) {  // each pixel its own draw, the slot its instance
    pass.SetViewport(static_cast<float>(slot), 0, 1, 1, 0, 1);
    pass.Draw(3, 1, 0, slot);
  }
  pass.End();
  wgpu::CommandBuffer commands = e.Finish();
  d.queue.Submit(1, &commands);
  return ge::gpu::read_now(d, target);
}

bool texel_is(const ge::gpu::Image& img, uint32_t x, uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t* p = &img.rgba[size_t{x} * 4];
  return p[0] == r && p[1] == g && p[2] == b;
}

}  // namespace

TEST(a_device_without_the_table_is_refused_with_a_reason) {
  ge::gpu::DeviceOptions options;
  options.force_off[static_cast<int>(ge::gpu::Feature::resource_table)] = true;
  auto d = ge::test::test_device(options);
  if (!d) return;
  ge::gpu::TextureTable table;
  std::string why;
  CHECK(!table.create(*d, 8, "test.table", &why));
  CHECK(!table.ready());
  CHECK(why.find("descriptor indexing") != std::string::npos);
  CHECK(table.add(nullptr) == ge::gpu::TextureTable::kNone);
}

TEST(slots_go_lowest_first_and_a_shader_reads_them_by_number) {
  auto d = ge::test::test_device();
  if (!d || !d->features.has(ge::gpu::Feature::resource_table)) return;
  ge::gpu::TextureTable table;
  CHECK(table.create(*d, 4, "test.table"));
  const wgpu::Texture red = one_texel(*d, 255, 0, 0), green = one_texel(*d, 0, 255, 0);
  const wgpu::Texture white = one_texel(*d, 255, 255, 255);
  CHECK(table.add(red.CreateView()) == 0);
  CHECK(table.add(green.CreateView()) == 1);
  CHECK(table.add(white.CreateView()) == 2);
  CHECK(table.drop(2));  // slot 2 empty again: the shader's hasResource says so
  CHECK(!table.drop(2));
  CHECK(table.used() == 2);

  ge::gpu::PipelineSet set;
  const wgpu::ShaderModule m = ge::gpu::create_shader(*d, kReader, "test.table");
  wgpu::ColorTargetState target{};
  target.format = wgpu::TextureFormat::RGBA8Unorm;
  wgpu::FragmentState fragment{};
  fragment.module = m;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.layout = ge::gpu::table_layout(*d, "test.table", {});
  desc.vertex.module = m;
  desc.vertex.entryPoint = "vs_main";
  desc.fragment = &fragment;
  const uint32_t id = set.add_render(*d, desc);
  CHECK(set.finish(*d));
  ge::gpu::end_load(*d);

  ge::gpu::Image img = draw(*d, table, set.render(id));
  CHECK(img.rgba.size() == 12);
  if (img.rgba.size() != 12) return;
  CHECK(texel_is(img, 0, 255, 0, 0));
  CHECK(texel_is(img, 1, 0, 255, 0));
  CHECK(texel_is(img, 2, 0, 0, 255));

  CHECK(table.replace(0, white.CreateView()));  // a texture streamed in over a slot
  CHECK(table.add(green.CreateView()) == 2);    // the lowest free slot again
  img = draw(*d, table, set.render(id));
  if (img.rgba.size() != 12) return;
  CHECK(texel_is(img, 0, 255, 255, 255));
  CHECK(texel_is(img, 2, 0, 255, 0));
}
