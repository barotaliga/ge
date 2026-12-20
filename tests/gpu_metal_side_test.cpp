// The native side path's Metal device (engine/gpu/native/metal_side.hpp): opened beside Dawn's
// Metal device, it clears an IOSurface image and reads the colour back on its own queue; Dawn
// imports the surface as a texture behind the side path's shared event and finds the same colour;
// the image is given back, drawn again and handed over again as the same texture. On a GPU with
// Metal 3 a mesh pipeline draws one triangle into such an image. Images in the frame's float
// formats reach Dawn in them, and MetalFX's spatial and temporal scalers fill an output twice the
// size from a coloured image and refuse what they cannot scale. A rasterization rate map draws
// the triangle into a smaller physical image and resolves it onto the screen. Off Apple platforms
// (and on a Mac whose Dawn draws with anything but Metal) every test returns at once.
//
// ge:summary Tests for the native Metal device beside Dawn and the IOSurface it shares
// ge:keywords test gpu native-side-path metal iosurface shared-event mesh-shaders metal_side
// ge:keywords metalfx upscale temporal-scaler spatial-scaler rasterization-rate-map vrs
// ge:keywords frame-generation frame-interpolator
// ge:skill gpu testing
#include <cstdint>
#include <cstdio>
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

namespace {

using Side = ge::gpu::MetalSide;

// The middle pixel of an RGBA8 read-back of a w x h image.
const uint8_t* middle(const std::vector<uint8_t>& px, uint32_t w, uint32_t h) {
  return &px[((static_cast<size_t>(h / 2) * w) + (w / 2)) * 4];
}

bool near(uint8_t a, int b, int slack) { return a >= b - slack && a <= b + slack; }

}  // namespace

TEST(side_images_in_the_frames_formats_reach_dawn_in_those_formats) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side || !side->can_share(*d)) return;
  const float grey[4] = {0.5f, 0.25f, 0.0f, 1.0f};
  const Side::ImageId hdr = side->make_image(8, 8, &why, Side::Format::rgba16f);
  const Side::ImageId motion = side->make_image(8, 8, &why, Side::Format::rg16f);
  CHECK(hdr != 0 && motion != 0);
  CHECK(side->clear(hdr, grey, &why));
  CHECK(side->clear(motion, grey, &why));
  std::vector<uint8_t> px;
  CHECK(side->read_back(hdr, &px, &why));
  CHECK(px.size() == size_t{8} * 8 * 8);  // eight bytes a pixel
  const wgpu::Texture a = side->share(hdr, *d, &why);
  const wgpu::Texture b = side->share(motion, *d, &why);
  CHECK(a && a.GetFormat() == wgpu::TextureFormat::RGBA16Float);
  CHECK(b && b.GetFormat() == wgpu::TextureFormat::RG16Float);
  CHECK(side->give_back(hdr, *d, &why) && side->give_back(motion, *d, &why));
  CHECK(d->errors.load() == 0);
}

TEST(metalfx_refuses_what_it_cannot_scale) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side) return;
  Side::ScalerDesc shrink;
  shrink.in_width = 64;
  shrink.in_height = 64;
  shrink.out_width = 32;  // smaller than its input
  shrink.out_height = 32;
  CHECK(side->make_scaler(shrink, &why) == 0);
  CHECK(!why.empty());
  Side::ScalerDesc motion_out = shrink;
  motion_out.out_width = motion_out.out_height = 128;
  motion_out.output = Side::Format::rg16f;
  CHECK(side->make_scaler(motion_out, &why) == 0);
  CHECK(!side->upscale(1, Side::UpscaleFrame{}, &why));  // no such scaler
}

TEST(metalfx_spatial_scaler_fills_the_output_from_the_colour) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side || side->caps().upscaler.empty()) return;
  Side::ScalerDesc desc;
  desc.temporal = false;
  desc.in_width = desc.in_height = 16;
  desc.out_width = desc.out_height = 32;
  desc.colour = desc.output = Side::Format::rgba8;
  const Side::ScalerId scaler = side->make_scaler(desc, &why);
  CHECK(scaler != 0);
  if (scaler == 0) return;
  const Side::ImageId colour = side->make_image(16, 16, &why);
  const Side::ImageId output = side->make_image(32, 32, &why);
  const float orange[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  CHECK(side->clear(colour, orange, &why) && side->clear(output, black, &why));
  Side::UpscaleFrame frame;
  frame.colour = colour;
  frame.output = output;
  CHECK(side->upscale(scaler, frame, &why));
  frame.output = colour;  // the wrong size for the output
  CHECK(!side->upscale(scaler, frame, &why));
  std::vector<uint8_t> px;
  CHECK(side->read_back(output, &px, &why));
  if (px.size() != size_t{32} * 32 * 4) return;
  const uint8_t* m = middle(px, 32, 32);
  CHECK(near(m[0], 255, 8) && near(m[1], 128, 12) && near(m[2], 0, 8));
}

TEST(metalfx_temporal_scaler_resolves_jittered_frames_into_the_output) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side || side->caps().upscaler != "metalfx") return;
  Side::ScalerDesc desc;
  desc.in_width = desc.in_height = 32;
  desc.out_width = desc.out_height = 64;
  desc.colour = desc.output = Side::Format::rgba8;
  const Side::ScalerId scaler = side->make_scaler(desc, &why);
  CHECK(scaler != 0);
  if (scaler == 0) return;
  const Side::ImageId colour = side->make_image(32, 32, &why);
  const Side::ImageId depth = side->make_image(32, 32, &why);  // packed: all bytes 0 is depth 0
  const Side::ImageId motion = side->make_image(32, 32, &why, Side::Format::rg16f);
  const Side::ImageId output = side->make_image(64, 64, &why);
  const float orange[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  CHECK(side->clear(colour, orange, &why) && side->clear(depth, zero, &why));
  CHECK(side->clear(motion, zero, &why) && side->clear(output, zero, &why));
  const float jitter[4][2] = {
      {0.0f, -0.1667f}, {-0.25f, 0.1667f}, {0.25f, -0.3889f}, {-0.375f, 0.0556f}};
  for (int i = 0; i < 4; ++i) {
    Side::UpscaleFrame frame;
    frame.colour = colour;
    frame.depth = depth;
    frame.motion = motion;
    frame.output = output;
    frame.jitter_x = jitter[i][0];
    frame.jitter_y = jitter[i][1];
    frame.reset = i == 0;
    CHECK(side->upscale(scaler, frame, &why));
  }
  std::vector<uint8_t> px;
  CHECK(side->read_back(output, &px, &why));
  if (px.size() != size_t{64} * 64 * 4) return;
  const uint8_t* m = middle(px, 64, 64);
  CHECK(near(m[0], 255, 16) && near(m[1], 128, 20) && near(m[2], 0, 16));
}

TEST(the_frame_interpolator_refuses_what_it_cannot_make) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side) return;
  Side::InterpolatorDesc desc;
  desc.width = 32;
  desc.height = 0;  // no pixels
  CHECK(side->make_interpolator(desc, &why) == 0);
  CHECK(!why.empty());
  CHECK(!side->interpolate(1, Side::InterpolateFrame{}, &why));  // no such interpolator
  if (side->caps().frame_gen.empty()) {
    desc.height = 32;  // before macOS 26: refused with the reason
    why.clear();
    CHECK(side->make_interpolator(desc, &why) == 0);
    CHECK(why == side->caps().frame_gen_why);
  }
}

TEST(the_frame_interpolator_makes_the_frame_between_two_still_ones) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side) return;
  // Apple silicon on macOS 26 has the interpolator: a refusal there is a failure, not a skip.
  const ge::gpu::NativeCaps& caps = side->caps();
  if (caps.frame_gen != "metalfx") {
    CHECK(!caps.frame_gen_why.empty());
    if (caps.device.rfind("Apple", 0) == 0 && caps.frame_gen_why == ge::gpu::kFrameGenRefused) {
      std::printf("frame interpolator missing on %s: %s\n", caps.device.c_str(),
                  caps.frame_gen_why.c_str());
      CHECK(false);
    }
    return;  // before macOS 26
  }
  Side::InterpolatorDesc desc;
  desc.width = desc.height = 64;
  desc.colour = desc.output = Side::Format::rgba8;
  const Side::InterpolatorId fi = side->make_interpolator(desc, &why);
  CHECK(fi != 0);
  if (fi == 0) return;
  const Side::ImageId previous = side->make_image(64, 64, &why);
  const Side::ImageId colour = side->make_image(64, 64, &why);
  const Side::ImageId depth = side->make_image(64, 64, &why);  // packed: all bytes 0 is depth 0
  const Side::ImageId motion = side->make_image(64, 64, &why, Side::Format::rg16f);
  const Side::ImageId output = side->make_image(64, 64, &why);
  const float orange[4] = {1.0f, 0.5f, 0.0f, 1.0f};
  const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  CHECK(side->clear(previous, orange, &why) && side->clear(colour, orange, &why));
  CHECK(side->clear(depth, zero, &why) && side->clear(motion, zero, &why));
  CHECK(side->clear(output, zero, &why));
  Side::InterpolateFrame frame;
  frame.previous = previous;
  frame.colour = colour;
  frame.depth = depth;
  frame.motion = motion;
  frame.output = output;
  frame.aspect = 1.0f;
  // The same image twice is refused as the output.
  frame.output = colour;
  CHECK(!side->interpolate(fi, frame, &why));
  frame.output = output;
  for (int i = 0; i < 3; ++i) {
    frame.reset = i == 0;
    CHECK(side->interpolate(fi, frame, &why));
  }
  // Nothing moved between two orange frames: the frame between them is orange too.
  std::vector<uint8_t> px;
  CHECK(side->read_back(output, &px, &why));
  if (px.size() != size_t{64} * 64 * 4) return;
  const uint8_t* m = middle(px, 64, 64);
  CHECK(near(m[0], 255, 16) && near(m[1], 128, 20) && near(m[2], 0, 16));
}

TEST(a_rate_map_refuses_a_screen_of_no_pixels) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side || !side->caps().vrs_image) return;
  Side::RateMapDesc desc;
  desc.width = 0;
  desc.height = 16;
  CHECK(side->make_rate_map(desc, &why) == 0);
  CHECK(!why.empty());
}

TEST(a_mesh_drawn_at_a_rate_map_renders_fewer_pixels_and_resolves_to_the_screen) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = Side::open(*d, &why);
  if (!side || !side->caps().vrs_image || !side->caps().mesh_shaders) return;
  Side::RateMapDesc desc;
  desc.width = 512;  // Metal sizes the physical image in tiles: a small map may not shrink
  desc.height = 512;
  desc.columns = {1.0f, 0.25f};  // the right half at a quarter of the rate
  desc.rows = {1.0f, 0.25f};     // the bottom half the same
  const Side::RateMapId rate = side->make_rate_map(desc, &why);
  CHECK(rate != 0);
  if (rate == 0) return;
  uint32_t pw = 0;
  uint32_t ph = 0;
  side->rate_map_size(rate, &pw, &ph);
  if (!(pw > 0 && pw < 512 && ph > 0 && ph < 512)) {
    std::printf("rate map physical size %ux%u for a 512x512 screen\n", pw, ph);
  }
  CHECK(pw > 0 && pw < 512 && ph > 0 && ph < 512);
  const Side::PipelineId pipeline = side->mesh_pipeline(kTriangleMsl, &why);
  CHECK(pipeline != 0);
  if (pipeline == 0) return;
  const Side::ImageId image = side->make_image(512, 512, &why);
  const Side::ImageId small = side->make_image(256, 256, &why);
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  CHECK(!side->draw_mesh(small, pipeline, 1, black, &why, rate));  // the map is for 512 x 512
  CHECK(side->draw_mesh(image, pipeline, 1, black, &why, rate));
  std::vector<uint8_t> px;
  CHECK(side->read_back(image, &px, &why));
  if (px.size() != size_t{512} * 512 * 4) return;
  const auto at = [&](int x, int y) {
    return &px[((static_cast<size_t>(y) * 512) + static_cast<size_t>(x)) * 4];
  };
  CHECK(at(8, 8)[0] == 0 && at(8, 8)[1] == 255 && at(8, 8)[2] == 0);            // inside: green
  CHECK(at(500, 500)[0] == 0 && at(500, 500)[1] == 0 && at(500, 500)[2] == 0);  // the clear
}
