// The sky's embedded pictures decoded, their mips worked and uploaded (render/sky_maps.hpp).
//
// ge:summary The sky's embedded pictures: decoded once, mips by box filter, uploaded as arrays
// ge:keywords render sky-map decode png texture-array mipmap upload prepared galaxy-map milky-way
// ge:skill render
// ge:test tests/render_stars_test.cpp
#include "render/sky_maps.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

#include "assets/image.hpp"

#if GE_MOON_MAPS
// The galaxy's picture, compiled in by cmake/EmbedBinary.cmake (render/module.cmake).
extern const unsigned char ge_milky_way[];
extern const std::size_t ge_milky_way_size;
#endif

namespace ge::render {

// The image's first `channels` channels, or nothing when it does not decode at `w` x `h`.
std::vector<uint8_t> decode_sky_map(std::span<const uint8_t> png, int w, int h, int channels) {
  if (png.empty()) return {};
  const std::optional<assets::Image> image = assets::decode_png(png);
  if (!image || image->width != w || image->height != h) return {};
  std::vector<uint8_t> out(static_cast<size_t>(w) * h * channels);
  for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) {
    for (int c = 0; c < channels; ++c) out[i * channels + c] = image->rgba[i * 4 + c];
  }
  return out;
}

SkyMap prepare_sky_map(int w, int h, int layers, int channels,
                       const std::function<std::vector<uint8_t>(int)>& layer) {
  SkyMap p;
  p.w = w;
  p.h = h;
  p.layers = layers;
  p.channels = channels;
  while ((static_cast<uint32_t>(h) >> p.levels) >= 1) ++p.levels;
  const auto ch = static_cast<size_t>(channels);
  p.bytes.resize(static_cast<size_t>(layers));
  for (int k = 0; k < layers; ++k) {
    const std::vector<uint8_t> top = layer(k);
    std::vector<double> level(top.begin(), top.end());
    auto lw = static_cast<uint32_t>(w), lh = static_cast<uint32_t>(h);
    for (uint32_t mip = 0; mip < p.levels; ++mip) {
      const size_t row = (lw * ch + 255u) / 256u * 256u;
      std::vector<uint8_t> bytes(row * lh, 0);
      for (uint32_t y = 0; y < lh; ++y) {
        for (size_t x = 0; x < lw * ch; ++x) {
          bytes[y * row + x] = static_cast<uint8_t>(
              std::lround(std::clamp(level[static_cast<size_t>(y) * lw * ch + x], 0.0, 255.0)));
        }
      }
      p.bytes[static_cast<size_t>(k)].push_back(std::move(bytes));
      if (mip + 1 == p.levels) break;
      const uint32_t nw = std::max(1u, lw / 2), nh = std::max(1u, lh / 2);
      std::vector<double> next(static_cast<size_t>(nw) * nh * ch);
      for (uint32_t y = 0; y < nh; ++y) {
        const uint32_t y0 = std::min(2 * y, lh - 1), y1 = std::min(2 * y + 1, lh - 1);
        for (uint32_t x = 0; x < nw; ++x) {
          const uint32_t x0 = std::min(2 * x, lw - 1), x1 = std::min(2 * x + 1, lw - 1);
          for (size_t c = 0; c < ch; ++c) {
            const auto at = [&](uint32_t xx, uint32_t yy) {
              return level[(static_cast<size_t>(yy) * lw + xx) * ch + c];
            };
            next[(static_cast<size_t>(y) * nw + x) * ch + c] =
                0.25 * (at(x0, y0) + at(x1, y0) + at(x0, y1) + at(x1, y1));
          }
        }
      }
      level = std::move(next);
      lw = nw;
      lh = nh;
    }
  }
  return p;
}

// The prepared bytes as an array texture of `format`.
wgpu::Texture upload_sky_map(gpu::Device& device, const char* label, const SkyMap& p,
                             wgpu::TextureFormat format) {
  wgpu::TextureDescriptor td{};
  td.label = label;
  td.size = {static_cast<uint32_t>(p.w), static_cast<uint32_t>(p.h),
             static_cast<uint32_t>(p.layers)};
  td.format = format;
  td.mipLevelCount = p.levels;
  td.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  wgpu::Texture texture = device.device.CreateTexture(&td);
  const auto ch = static_cast<uint32_t>(p.channels);
  for (int k = 0; k < p.layers; ++k) {
    auto lw = static_cast<uint32_t>(p.w), lh = static_cast<uint32_t>(p.h);
    for (uint32_t mip = 0; mip < p.levels; ++mip) {
      const std::vector<uint8_t>& bytes = p.bytes[static_cast<size_t>(k)][mip];
      wgpu::TexelCopyTextureInfo dst{};
      dst.texture = texture;
      dst.mipLevel = mip;
      dst.origin = {0, 0, static_cast<uint32_t>(k)};
      wgpu::TexelCopyBufferLayout copy{};
      copy.bytesPerRow = (lw * ch + 255u) / 256u * 256u;
      copy.rowsPerImage = lh;
      const wgpu::Extent3D size{lw, lh, 1};
      device.queue.WriteTexture(&dst, bytes.data(), bytes.size(), &copy, &size);
      lw = std::max(1u, lw / 2);
      lh = std::max(1u, lh / 2);
    }
  }
  return texture;
}

wgpu::TextureView sky_map_view(const wgpu::Texture& texture, int layers) {
  wgpu::TextureViewDescriptor vd{};
  vd.dimension = wgpu::TextureViewDimension::e2DArray;
  vd.arrayLayerCount = static_cast<uint32_t>(layers);
  return texture.CreateView(&vd);
}

std::vector<uint8_t> galaxy_map() {
#if GE_MOON_MAPS
  return decode_sky_map({ge_milky_way, ge_milky_way_size}, kGalaxyWidth, kGalaxyHeight, 3);
#else
  return {};
#endif
}

const SkyMap& galaxy_prepared() {
  static const SkyMap prepared = [] {
    const std::vector<uint8_t> rgb = galaxy_map();
    return prepare_sky_map(kGalaxyWidth, kGalaxyHeight, 1, 4, [&](int) {
      const size_t n = static_cast<size_t>(kGalaxyWidth) * kGalaxyHeight;
      std::vector<uint8_t> rgba(n * 4, 0);
      for (size_t i = 0; i < n && !rgb.empty(); ++i) {
        for (size_t c = 0; c < 3; ++c) rgba[i * 4 + c] = rgb[i * 3 + c];
      }
      return rgba;
    });
  }();
  return prepared;
}

}  // namespace ge::render
