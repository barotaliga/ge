// The native side path's Vulkan device (engine/gpu/native/vulkan_side.hpp): opened on the GPU Dawn
// draws on, it clears an image of exportable memory and reads the colour back on its own queue,
// and Dawn imports that memory as a texture of the same size and begins access to it. Where the
// driver also has the semaphores Dawn's submits need (any desktop GPU's driver; not lavapipe), Dawn
// copies the texture out and finds the side path's colour: the hand-over proven end to end. On a
// GPU with mesh shaders (lavapipe has them) a mesh pipeline draws one triangle into such an image.
//
// ge:summary Tests for the native Vulkan device beside Dawn and the image it shares
// ge:keywords test gpu native-side-path vulkan shared-image external-memory import vulkan_side
// ge:keywords mesh-shaders draw_mesh
// ge:skill gpu testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vendor_upscaler.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu_support.hpp"
#include "gpu_vulkan_side_shaders.hpp"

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

TEST(the_side_path_draws_an_image_and_dawn_takes_it_over) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side) {
    CHECK(!why.empty());
    return;
  }
  const ge::gpu::VulkanSide::ImageId image = side->make_image(8, 4, &why);
  CHECK(image != 0);
  const float orange[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  CHECK(side->clear(image, orange, &why));
  std::vector<uint8_t> pixels;
  CHECK(side->read_back(image, &pixels, &why));
  CHECK(pixels.size() == size_t{8} * 4 * 4);
  if (pixels.size() < 4) return;
  CHECK(pixels[0] == 255 && pixels[1] == 128 && pixels[2] == 0 && pixels[3] == 255);

  if (!d->features.has(ge::gpu::Feature::shared_texture)) return;
  const wgpu::Texture texture = side->share(image, *d, &why);
  CHECK(texture != nullptr);
  if (!texture) return;
  CHECK(texture.GetWidth() == 8 && texture.GetHeight() == 4);
  CHECK(texture.GetFormat() == wgpu::TextureFormat::RGBA8Unorm);
  // Handed over: the side path no longer draws into it.
  CHECK(!side->clear(image, orange, &why));
  // The next frame's exchange: given back (Dawn's access ended), drawn again, handed over again
  // as the same texture.
  CHECK(!side->give_back(image + 1, *d, &why));
  CHECK(side->give_back(image, *d, &why));
  CHECK(!side->give_back(image, *d, &why));
  const float blue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
  CHECK(side->clear(image, blue, &why));
  CHECK(side->read_back(image, &pixels, &why));
  if (pixels.size() >= 4) CHECK(pixels[0] == 0 && pixels[2] == 255);
  const wgpu::Texture again = side->share(image, *d, &why);
  CHECK(again.Get() == texture.Get());
  CHECK(d->errors.load() == 0);
  if (!side->can_share(*d)) return;  // lavapipe: Dawn's first submit on it would lose the device
  const std::vector<uint8_t> seen = dawn_pixel(*d, texture);
  CHECK(seen.size() == 4u);
  if (seen.size() == 4u) CHECK(seen[0] == 0 && seen[1] == 0 && seen[2] == 255 && seen[3] == 255);
}

TEST(lavapipe_imports_but_cannot_share_without_semaphores) {
  auto d = ge::test::test_device();
  if (!d || !d->report.software || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || side->caps().device.find("llvmpipe") == std::string::npos) return;
  CHECK(d->features.has(ge::gpu::Feature::shared_texture));
  CHECK(!side->can_share(*d));
}

// A coarse shading rate draws the same triangle where the GPU shades per draw, and is refused
// with a reason where it cannot (lavapipe), so the pass falls back to full rate.
TEST(a_coarse_shading_rate_draws_where_the_gpu_has_it_and_is_refused_where_not) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;
  ge::gpu::VulkanSide::MeshInputs coarse;
  coarse.shading_rate = 2;
  why.clear();
  const ge::gpu::VulkanSide::PipelineId pipeline =
      side->mesh_pipeline(ge::test::kSideMeshSpirv, ge::test::kSideFragmentSpirv, &why, coarse);
  if (!side->caps().vrs_draw) {
    CHECK(pipeline == 0);
    CHECK(!why.empty());
    return;
  }
  CHECK(pipeline != 0);
  const ge::gpu::VulkanSide::ImageId image = side->make_image(16, 16, &why);
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  CHECK(side->draw_mesh(image, pipeline, 1, black, &why));
  std::vector<uint8_t> px;
  CHECK(side->read_back(image, &px, &why));
  if (px.size() != size_t{16} * 16 * 4) return;
  CHECK(px[((16 + 1) * 4) + 1] == 255);  // (1, 1) inside the triangle: green
}

TEST(a_mesh_shader_draws_a_triangle_into_a_side_image) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;
  const ge::gpu::VulkanSide::PipelineId pipeline =
      side->mesh_pipeline(ge::test::kSideMeshSpirv, ge::test::kSideFragmentSpirv, &why);
  CHECK(pipeline != 0);
  const ge::gpu::VulkanSide::ImageId image = side->make_image(16, 16, &why);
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

// The vendors' upscalers linked into this program (DLSS with -DGE_DLSS=ON) are each opened on the
// side device: named where they run, otherwise their reason given; with none linked, neither.
TEST(the_vendors_upscalers_linked_in_are_opened_or_say_why) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = ge::gpu::VulkanSide::open(*d, &why);
  if (!side) {
    CHECK(!why.empty());
    return;
  }
  const ge::gpu::NativeCaps& caps = side->caps();
  for (const ge::gpu::VendorUpscalerVk* u : ge::gpu::vendor_upscalers()) {
    const std::string name = u->name;
    if (name.rfind("test-", 0) == 0) continue;  // a test's stand-in (gpu_vulkan_side_upscale_test)
    const bool runs = caps.vendor_upscalers.find(name) != std::string::npos;
    const bool said = caps.vendor_why.find(name + ": ") != std::string::npos;
    CHECK_MSG(runs != said,
              name + ": runs '" + caps.vendor_upscalers + "', why '" + caps.vendor_why + "'");
    // On a software driver (lavapipe) no vendor's upscaler runs.
    if (d->report.software) CHECK_MSG(said, caps.vendor_why);
  }
  if (ge::gpu::vendor_upscalers().empty())
    CHECK(caps.vendor_upscalers.empty() && caps.vendor_why.empty());
}
