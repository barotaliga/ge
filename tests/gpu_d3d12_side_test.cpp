// The native side path's Direct3D 12 device (engine/gpu/native/d3d12_side.hpp): opened beside
// Dawn's D3D12 device, it clears a texture in a shared heap and reads the colour back on its own
// queue; Dawn opens the texture's DXGI shared handle behind the side path's shared fence and finds
// the same colour; the texture is given back, cleared again and handed over again as the same
// texture. A pipeline from HLSL draws a triangle whose colour is each shaded pixel's place: at
// rate 2 (where the GPU has a rate per draw) every 2 x 2 block has one colour, and a rate image of
// 4 x 4 tiles (tier 2) makes every 4 x 4 block one colour. Off Windows (and on a Windows machine
// whose Dawn draws with anything but D3D12) every test returns at once, after the refusal is
// checked.
//
// ge:summary Tests for the native Direct3D 12 device beside Dawn and the texture it shares
// ge:keywords test gpu native-side-path d3d12 dxgi-shared-handle shared-fence d3d12_side
// ge:keywords variable-rate-shading shading-rate-image hlsl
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

namespace {

// A full-screen triangle whose colour is each shaded pixel's own x and y (SV_Position, in
// sixteenths of a pixel, low bits): one shading for a block of pixels gives the block one colour.
constexpr const char* kPositionHlsl = R"(
float4 vs_main(uint id : SV_VertexID) : SV_Position {
  float2 corner = float2((id << 1) & 2, id & 2);
  return float4(corner * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}
float4 ps_main(float4 pos : SV_Position) : SV_Target {
  uint2 p = uint2(pos.xy * 16.0);
  return float4((p.x & 255) / 255.0, (p.y & 255) / 255.0, 0.0, 1.0);
}
)";

using Side = ge::gpu::D3D12Side;

// Whether every pixel of each `side` x `side` block of a w x h RGBA8 image has one colour.
bool blocks_alike(const std::vector<uint8_t>& px, uint32_t w, uint32_t h, uint32_t side) {
  for (uint32_t y = 0; y < h; ++y) {
    for (uint32_t x = 0; x < w; ++x) {
      const uint8_t* a = &px[((size_t{y} * w) + x) * 4];
      const uint32_t by = y / side * side, bx = x / side * side;
      const uint8_t* b = &px[((size_t{by} * w) + bx) * 4];
      if (a[0] != b[0] || a[1] != b[1]) return false;
    }
  }
  return true;
}

}  // namespace

TEST(the_d3d12_side_path_shades_a_draw_at_its_rate) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "d3d12") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side) return;
  CHECK(side->pipeline("not hlsl", &why) == 0);
  CHECK(!why.empty());
  const Side::PipelineId pipeline = side->pipeline(kPositionHlsl, &why);
  CHECK(pipeline != 0);
  if (pipeline == 0) return;
  const Side::ImageId image = side->make_image(32, 32, &why);
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  std::vector<uint8_t> px;
  CHECK(side->draw(image, pipeline, 3, black, Side::Rate{}, &why));
  CHECK(side->read_back(image, &px, &why));
  CHECK(px.size() == size_t{32} * 32 * 4);
  if (px.size() != size_t{32} * 32 * 4) return;
  CHECK(!blocks_alike(px, 32, 32, 2));  // every pixel shaded on its own
  CHECK(!side->draw(image, pipeline, 3, black, Side::Rate{3, 0}, &why));
  if (!side->caps().vrs_draw) {
    CHECK(!side->draw(image, pipeline, 3, black, Side::Rate{2, 0}, &why));
    return;
  }
  CHECK(side->draw(image, pipeline, 3, black, Side::Rate{2, 0}, &why));
  CHECK(side->read_back(image, &px, &why));
  CHECK(blocks_alike(px, 32, 32, 2));
  CHECK(!blocks_alike(px, 32, 32, 4));

  if (!side->caps().vrs_image || side->rate_tile() == 0) return;
  const uint32_t tile = side->rate_tile();
  const uint32_t tiles = (32 + tile - 1) / tile;
  CHECK(side->make_rate_image(32, 32, {1}, &why) == 0 || tiles == 1);  // one side a tile
  const Side::RateImageId coarse =
      side->make_rate_image(32, 32, std::vector<uint8_t>(size_t{tiles} * tiles, 4), &why);
  CHECK(coarse != 0);
  CHECK(side->draw(image, pipeline, 3, black, Side::Rate{1, coarse}, &why));
  CHECK(side->read_back(image, &px, &why));
  CHECK(blocks_alike(px, 32, 32, 4));  // the image's 4 x 4 over the draw's 1 x 1
  CHECK(d->errors.load() == 0);
}
