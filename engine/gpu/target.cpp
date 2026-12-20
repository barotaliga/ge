// The target's texture and the readback's padded copy, map and unpadding.
//
// ge:summary Offscreen target creation; readback copy, async map and row unpadding
// ge:keywords gpu readback padded-rows 256-byte-rows bgra-swizzle unmap hdr-readback half-float
// ge:skill gpu
// ge:test tests/gpu_capture_test.cpp
#include "gpu/target.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "core/output.hpp"
#include "core/size.hpp"

namespace ge::gpu {

namespace out = core::output;

namespace {

// One IEEE 754 half's bits as a float (normals, subnormals, infinities; NaN reads as 0).
float half_bits_to_float(uint16_t h) {
  const uint32_t sign = (h >> 15) & 1u, exp = (h >> 10) & 31u, man = h & 1023u;
  float v = 0.0f;
  if (exp == 0) {
    v = std::ldexp(static_cast<float>(man), -24);
  } else if (exp == 31) {
    v = man == 0 ? 65504.0f : 0.0f;
  } else {
    v = std::ldexp(static_cast<float>(man | 1024u), static_cast<int>(exp) - 25);
  }
  return sign ? -v : v;
}

// Linear light in [0, 1] to an 8-bit sRGB code (the display picture, not simulation).
uint8_t encode_srgb8(float c) {
  c = std::clamp(c, 0.0f, 1.0f);
  const float e = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
  return static_cast<uint8_t>(std::lround(e * 255.0f));
}

}  // namespace

Target create_target(Device& device, std::string_view name, uint32_t width, uint32_t height,
                     wgpu::TextureFormat format) {
  Target t;
  t.name = std::string(name);
  t.format = format;
  t.width = width;
  t.height = height;
  wgpu::TextureDescriptor desc{};
  desc.label = wgpu::StringView(t.name.data(), t.name.size());
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc |
               wgpu::TextureUsage::TextureBinding;
  desc.size = {width, height, 1};
  desc.format = format;
  t.texture = device.device.CreateTexture(&desc);
  t.view = t.texture.CreateView();
  return t;
}

void Readback::copy(Device& device, wgpu::CommandEncoder& encoder, const Target& target) {
  const bool rgba = target.format == wgpu::TextureFormat::RGBA8Unorm ||
                    target.format == wgpu::TextureFormat::RGBA8UnormSrgb;
  const bool bgra = target.format == wgpu::TextureFormat::BGRA8Unorm ||
                    target.format == wgpu::TextureFormat::BGRA8UnormSrgb;
  const bool half = target.format == wgpu::TextureFormat::RGBA16Float;
  if (!rgba && !bgra && !half) {
    out::error("gpu: readback of '" + target.name +
               "': only 8-bit RGBA or BGRA targets and the RGBA16Float HDR surface read back to "
               "an Image. Read another float or a depth target through a pass that writes it to "
               "RGBA8; skill: gpu.");
    failed_ = true;
    return;
  }
  // A copy's rows are 256-byte aligned; take() drops the padding.
  const uint32_t texel = half ? 8u : 4u;
  const uint32_t row = (target.width * texel + 255) / 256 * 256;
  if (!buffer_ || row != row_bytes_ || target.height != height_) {
    const std::string label = target.name + ".readback";
    wgpu::BufferDescriptor desc{};
    desc.label = wgpu::StringView(label.data(), label.size());
    desc.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
    desc.size = uint64_t{row} * target.height;
    buffer_ = device.device.CreateBuffer(&desc);
  }
  width_ = target.width;
  height_ = target.height;
  row_bytes_ = row;
  bgra_ = bgra;
  half_ = half;
  white_ = target.hdr_white > 0.0f ? target.hdr_white : 1.0f;
  failed_ = false;
  mapped_ = false;
  wgpu::TexelCopyTextureInfo src{};
  src.texture = target.texture;
  wgpu::TexelCopyBufferInfo dst{};
  dst.buffer = buffer_;
  dst.layout.bytesPerRow = row;
  dst.layout.rowsPerImage = target.height;
  const wgpu::Extent3D size{target.width, target.height, 1};
  encoder.CopyTextureToBuffer(&src, &dst, &size);
}

void Readback::request(Device&) {
  if (failed_ || !buffer_) return;
  future_ = buffer_.MapAsync(
      wgpu::MapMode::Read, 0, core::to_size(buffer_.GetSize()),
      wgpu::CallbackMode::AllowProcessEvents,
      [this](wgpu::MapAsyncStatus status, wgpu::StringView message) {
        if (status == wgpu::MapAsyncStatus::Success) {
          mapped_ = true;
        } else {
          failed_ = true;
          out::error("gpu: readback map failed: " + to_string(message) + "; skill: gpu.");
        }
      });
}

bool Readback::ready(Device& device) {
  if (!mapped_ && !failed_) device.instance.ProcessEvents();
  return mapped_ || failed_;
}

void Readback::wait_mapped(Device& device) {
  if (future_.id != 0 && !mapped_ && !failed_) wait(device, future_);
}

Image Readback::take() {
  Image img;
  take_into(img);
  return img;
}

void Readback::take_bytes(std::vector<uint8_t>& bytes) {
  if (!mapped_) {
    bytes.clear();
    return;
  }
  const size_t texel = half_ ? 8 : 4;
  const size_t row = size_t{width_} * texel;
  bytes.resize(row * height_);
  const auto* src = static_cast<const uint8_t*>(buffer_.GetConstMappedRange());
  for (uint32_t y = 0; y < height_; ++y)
    std::memcpy(&bytes[size_t{y} * row], src + size_t{y} * row_bytes_, row);
  buffer_.Unmap();
  mapped_ = false;
}

void Readback::take_into(Image& img) {
  if (!mapped_) {
    img.width = img.height = 0;
    img.rgba.clear();
    return;
  }
  img.width = width_;
  img.height = height_;
  img.rgba.resize(size_t{width_} * height_ * 4);
  img.peak = 0;
  img.above_white = 0;
  size_t bright = 0;  // pixels with a colour channel past SDR white
  const auto* src = static_cast<const uint8_t*>(buffer_.GetConstMappedRange());
  for (uint32_t y = 0; y < height_; ++y) {
    uint8_t* d = &img.rgba[size_t{y} * width_ * 4];
    if (half_) {
      const uint8_t* line = src + size_t{y} * row_bytes_;
      const float w = white_;
      bool over = false;
      for (size_t i = 0; i < size_t{width_} * 4; ++i) {
        uint16_t h = 0;
        std::memcpy(&h, line + i * 2, 2);
        const float v = half_bits_to_float(h);
        if ((i & 3) == 3) {
          d[i] = static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
          if (over) ++bright;
          over = false;
          continue;
        }
        const float r = v / w;
        if (r > img.peak) img.peak = r;  // NaN compares false: never a peak
        over = over || r > 1.001f;       // past white by more than a half float's rounding
        d[i] = encode_srgb8(r);
      }
      continue;
    }
    std::memcpy(d, src + size_t{y} * row_bytes_, size_t{width_} * 4);
    if (bgra_) {
      for (size_t x = 0; x < width_; ++x) std::swap(d[x * 4], d[x * 4 + 2]);
    }
  }
  if (half_ && width_ > 0 && height_ > 0)
    img.above_white = static_cast<float>(bright) / static_cast<float>(size_t{width_} * height_);
  buffer_.Unmap();
  mapped_ = false;
}

Image read_now(Device& device, const Target& target) {
  Readback rb;
  wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
  rb.copy(device, encoder, target);
  wgpu::CommandBuffer commands = encoder.Finish();
  device.queue.Submit(1, &commands);
  rb.request(device);
  rb.wait_mapped(device);
  return rb.take();
}

}  // namespace ge::gpu
