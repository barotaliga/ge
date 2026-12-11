// The native side path's Metal device (engine/gpu/native/metal_side.hpp): opened beside Dawn's
// Metal device, it clears an IOSurface image and reads the colour back on its own queue; Dawn
// imports the surface as a texture behind the side path's shared event and finds the same colour;
// the image is given back, drawn again and handed over again as the same texture. On a GPU with
// Metal 3 a mesh pipeline draws one triangle into such an image. Off Apple platforms (and on a Mac
// whose Dawn draws with anything but Metal) every test returns at once.
//
// ge:summary Tests for the native Metal device beside Dawn and the IOSurface it shares
// ge:keywords test gpu native-side-path metal iosurface shared-event mesh-shaders metal_side
// ge:skill gpu testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/metal_side.hpp"
#include "gpu_support.hpp"

namespace {

// One green triangle over the target's upper-left half (Metal's clip space has +y up), from the
// first of the workgroup's threads.
constexpr const char* kTriangleMsl = R"(
#include <metal_stdlib>
using namespace metal;
struct SideVertex {
  float4 position [[position]];
  float4 colour;
};
using SideTri = mesh<SideVertex, void, 3, 1, topology::triangle>;
[[mesh]] void side_mesh(SideTri out, uint tid [[thread_index_in_threadgroup]]) {
  if (tid != 0) return;
  out.set_primitive_count(1);
  SideVertex v;
  v.colour = float4(0.0, 1.0, 0.0, 1.0);
  v.position = float4(-1.0, 1.0, 0.0, 1.0);
  out.set_vertex(0, v);
  v.position = float4(1.0, 1.0, 0.0, 1.0);
  out.set_vertex(1, v);
  v.position = float4(-1.0, -1.0, 0.0, 1.0);
  out.set_vertex(2, v);
  out.set_index(0, 0);
  out.set_index(1, 1);
  out.set_index(2, 2);
}
fragment float4 side_fragment(SideVertex in [[stage_in]]) { return in.colour; }
)";

// The texture's top-left pixel through Dawn: copied to a buffer and mapped.
std::vector<uint8_t> dawn_pixel(ge::gpu::Device& d, const wgpu::Texture& texture) {
  wgpu::BufferDescriptor bd{};
  bd.size = 256;
  bd.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
  wgpu::Buffer buffer = d.device.CreateBuffer(&bd);
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  wgpu::TexelCopyTextureInfo src{};
  src.texture = texture;
  wgpu::TexelCopyBufferInfo dst{};
  dst.buffer = buffer;
  dst.layout.bytesPerRow = 256;
  dst.layout.rowsPerImage = 1;
  const wgpu::Extent3D one{1, 1, 1};
  enc.CopyTextureToBuffer(&src, &dst, &one);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
  bool mapped = false;
  ge::gpu::wait(d, buffer.MapAsync(wgpu::MapMode::Read, 0, 256, wgpu::CallbackMode::WaitAnyOnly,
                                   [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                                     mapped = s == wgpu::MapAsyncStatus::Success;
                                   }));
  if (!mapped) return {};
  const auto* p = static_cast<const uint8_t*>(buffer.GetConstMappedRange(0, 4));
  return {p, p + 4};
}

}  // namespace

TEST(off_metal_the_side_path_says_why) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend == "metal") return;
  std::string why;
  CHECK(ge::gpu::MetalSide::open(*d, &why) == nullptr);
  CHECK(!why.empty());
}

TEST(the_metal_side_path_draws_a_surface_and_dawn_takes_it_over) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = ge::gpu::MetalSide::open(*d, &why);
  CHECK(side != nullptr);
  if (!side) return;
  CHECK(side->caps().probed && side->caps().api == "metal");
  const ge::gpu::MetalSide::ImageId image = side->make_image(8, 4, &why);
  CHECK(image != 0);
  const float orange[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  CHECK(side->clear(image, orange, &why));
  std::vector<uint8_t> pixels;
  CHECK(side->read_back(image, &pixels, &why));
  CHECK(pixels.size() == size_t{8} * 4 * 4);
  if (pixels.size() < 4) return;
  CHECK(pixels[0] == 255 && pixels[1] >= 127 && pixels[1] <= 128 && pixels[2] == 0);

  if (!side->can_share(*d)) return;
  const wgpu::Texture texture = side->share(image, *d, &why);
  CHECK(texture != nullptr);
  if (!texture) return;
  CHECK(texture.GetWidth() == 8 && texture.GetHeight() == 4);
  CHECK(texture.GetFormat() == wgpu::TextureFormat::RGBA8Unorm);
  std::vector<uint8_t> seen = dawn_pixel(*d, texture);
  CHECK(seen.size() == 4u);
  if (seen.size() == 4u) CHECK(seen[0] == 255 && seen[2] == 0 && seen[3] == 255);
  CHECK(!side->clear(image, orange, &why));  // handed over: not the side path's to draw
  // The next frame's exchange: given back, drawn again, handed over again as the same texture.
  CHECK(!side->give_back(image + 1, *d, &why));
  CHECK(side->give_back(image, *d, &why));
  CHECK(!side->give_back(image, *d, &why));
  const float blue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
  CHECK(side->clear(image, blue, &why));
  const wgpu::Texture again = side->share(image, *d, &why);
  CHECK(again.Get() == texture.Get());
  seen = dawn_pixel(*d, texture);
  CHECK(seen.size() == 4u);
  if (seen.size() == 4u) CHECK(seen[0] == 0 && seen[1] == 0 && seen[2] == 255 && seen[3] == 255);
  CHECK(d->errors.load() == 0);
}

TEST(a_metal_mesh_shader_draws_a_triangle_into_a_side_surface) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = ge::gpu::MetalSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;
  const ge::gpu::MetalSide::PipelineId pipeline = side->mesh_pipeline(kTriangleMsl, &why);
  CHECK(pipeline != 0);
  if (pipeline == 0) return;
  const ge::gpu::MetalSide::ImageId image = side->make_image(16, 16, &why);
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  CHECK(side->draw_mesh(image, pipeline, 1, black, &why));
  std::vector<uint8_t> px;
  CHECK(side->read_back(image, &px, &why));
  if (px.size() != size_t{16} * 16 * 4) return;
  const auto at = [&](int x, int y) {
    return &px[((static_cast<size_t>(y) * 16) + static_cast<size_t>(x)) * 4];
  };
  CHECK(at(1, 1)[0] == 0 && at(1, 1)[1] == 255 && at(1, 1)[2] == 0);      // inside: green
  CHECK(at(14, 14)[0] == 0 && at(14, 14)[1] == 0 && at(14, 14)[2] == 0);  // outside: the clear
}
