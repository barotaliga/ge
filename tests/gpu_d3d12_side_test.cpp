// The native side path's Direct3D 12 device (engine/gpu/native/d3d12_side.hpp): opened beside
// Dawn's D3D12 device, it clears a texture in a shared heap and reads the colour back on its own
// queue; Dawn opens the texture's DXGI shared handle behind the side path's shared fence and finds
// the same colour; the texture is given back, cleared again and handed over again as the same
// texture. Off Windows (and on a Windows machine whose Dawn draws with anything but D3D12) every
// test returns at once, after the refusal is checked.
//
// ge:summary Tests for the native Direct3D 12 device beside Dawn and the texture it shares
// ge:keywords test gpu native-side-path d3d12 dxgi-shared-handle shared-fence d3d12_side
// ge:skill gpu testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/d3d12_side.hpp"
#include "gpu_support.hpp"

namespace {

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

TEST(off_d3d12_the_side_path_says_why) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend == "d3d12") return;
  std::string why;
  CHECK(ge::gpu::D3D12Side::open(*d, &why) == nullptr);
  CHECK(!why.empty());
#if !defined(_WIN32)
  const ge::gpu::NativeCaps caps = ge::gpu::probe_d3d12(0, 0);
  CHECK(!caps.probed && caps.api == "d3d12" && !caps.why.empty());
#endif
}

TEST(the_d3d12_side_path_clears_a_texture_and_dawn_takes_it_over) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "d3d12") return;
  std::string why;
  auto side = ge::gpu::D3D12Side::open(*d, &why);
  CHECK(side != nullptr);
  if (!side) return;
  CHECK(side->caps().probed && side->caps().api == "d3d12");
  CHECK(side->caps().async_compute && side->caps().share_memory);
  const ge::gpu::D3D12Side::ImageId image = side->make_image(8, 4, &why);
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
