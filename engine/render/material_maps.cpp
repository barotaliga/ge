// A skin's material pictures packed: each brought to one size, the layers interleaved, the mips
// averaged as light with the normals' spread turned into roughness, and the upload.
//
// ge:summary A skin's material pictures packed: resampled, layered, the mips and the upload
// ge:keywords render material maps pack mip toksvig upload
// ge:skill render
// ge:test tests/render_material_maps_test.cpp
#include "render/material_maps.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/parallel.hpp"

namespace ge::render {

namespace {

constexpr size_t kBands = 16;

bool has(const assets::Image* i) {
  return i && i->width > 0 && i->height > 0 &&
         i->rgba.size() >= size_t(i->width) * size_t(i->height) * 4;
}

uint8_t nearest(float byte) { return static_cast<uint8_t>(std::floor(byte + 0.5f)); }  // 0..255
uint8_t byte_of(float v) { return nearest(std::clamp(v, 0.0f, 1.0f) * 255.0f); }

// Linear light 0..1 back to an sRGB byte, by the nearest of the 256 the table decodes to.
struct Srgb {
  std::array<float, 256> linear{};
  std::array<uint8_t, 4097> encoded{};
  Srgb() {
    for (size_t i = 0; i < 256; ++i) linear[i] = assets::srgb_to_linear(static_cast<uint8_t>(i));
    size_t b = 0;
    for (size_t i = 0; i < encoded.size(); ++i) {
      const float v = static_cast<float>(i) / 4096.0f;
      while (b < 255 && linear[b + 1] - v < v - linear[b]) ++b;
      encoded[i] = static_cast<uint8_t>(b);
    }
  }
  uint8_t encode(float v) const {
    return encoded[static_cast<size_t>(std::floor(std::clamp(v, 0.0f, 1.0f) * 4096.0f + 0.5f))];
  }
};
const Srgb& srgb() {
  static const Srgb table;
  return table;
}

// `img` at the middle of texel (x, y) of a w x h picture, between its four nearest texels.
void read_at(const assets::Image& img, uint32_t x, uint32_t y, uint32_t w, uint32_t h,
             uint8_t out[4]) {
  const auto iw = static_cast<uint32_t>(img.width), ih = static_cast<uint32_t>(img.height);
  if (iw == w && ih == h) {
    std::copy_n(&img.rgba[(size_t{y} * w + x) * 4], 4, out);
    return;
  }
  const float fx = (static_cast<float>(x) + 0.5f) * static_cast<float>(iw) / static_cast<float>(w);
  const float fy = (static_cast<float>(y) + 0.5f) * static_cast<float>(ih) / static_cast<float>(h);
  const float gx = std::max(fx - 0.5f, 0.0f), gy = std::max(fy - 0.5f, 0.0f);
  const uint32_t x0 = std::min(static_cast<uint32_t>(gx), iw - 1), x1 = std::min(x0 + 1, iw - 1);
  const uint32_t y0 = std::min(static_cast<uint32_t>(gy), ih - 1), y1 = std::min(y0 + 1, ih - 1);
  const float tx = gx - static_cast<float>(x0), ty = gy - static_cast<float>(y0);
  for (size_t k = 0; k < 4; ++k) {
    const float a = img.rgba[(size_t{y0} * iw + x0) * 4 + k];
    const float b = img.rgba[(size_t{y0} * iw + x1) * 4 + k];
    const float c = img.rgba[(size_t{y1} * iw + x0) * 4 + k];
    const float d = img.rgba[(size_t{y1} * iw + x1) * 4 + k];
    const float top = a + (b - a) * tx, low = c + (d - c) * tx;
    out[k] = nearest(top + (low - top) * ty);
  }
}

// The mip under `src` (sw x sh a layer): each texel the average of the ones it covers.
std::vector<uint8_t> halve(const std::vector<uint8_t>& src, uint32_t sw, uint32_t sh, uint32_t dw,
                           uint32_t dh, uint32_t layers) {
  const Srgb& t = srgb();
  std::vector<uint8_t> out(size_t{dw} * dh * 4 * layers);
  const size_t plane = size_t{sw} * sh * 4, small = size_t{dw} * dh * 4;
  core::parallel_bands(dh, kBands, [&](size_t from, size_t to) {
    for (size_t y = from; y < to; ++y) {
      const size_t y0 = y * sh / dh, y1 = std::max((y + 1) * sh / dh, y0 + 1);
      for (size_t x = 0; x < dw; ++x) {
        const size_t x0 = x * sw / dw, x1 = std::max((x + 1) * sw / dw, x0 + 1);
        float sum[3][4] = {}, normal_z = 0;
        for (size_t v = y0; v < y1; ++v) {
          for (size_t u = x0; u < x1; ++u) {
            const size_t at = (v * sw + u) * 4;
            for (size_t k = 0; k < 3; ++k) sum[0][k] += t.linear[src[at + k]];
            sum[0][3] += src[at + 3];
            const uint8_t* s = &src[plane + at];
            const float nx = (static_cast<float>(s[0]) - 128.0f) / 127.0f;
            const float ny = (static_cast<float>(s[1]) - 128.0f) / 127.0f;
            sum[1][0] += nx;
            sum[1][1] += ny;
            normal_z += std::sqrt(std::max(1.0f - nx * nx - ny * ny, 0.0f));
            // Lobes average by their width squared (roughness to the fourth).
            const float r = static_cast<float>(s[2]) / 255.0f;
            sum[1][2] += r * r * r * r;
            sum[1][3] += s[3];
            if (layers > 2) {
              const uint8_t* e = &src[plane * 2 + at];
              for (size_t k = 0; k < 3; ++k) sum[2][k] += t.linear[e[k]];
            }
          }
        }
        const float per = 1.0f / static_cast<float>((y1 - y0) * (x1 - x0));
        uint8_t* o = &out[(y * dw + x) * 4];
        for (size_t k = 0; k < 3; ++k) o[k] = t.encode(sum[0][k] * per);
        o[3] = nearest(sum[0][3] * per);
        uint8_t* s = &out[small + (y * dw + x) * 4];
        const float nx = sum[1][0] * per, ny = sum[1][1] * per, nz = normal_z * per;
        const float len = std::max(std::sqrt(nx * nx + ny * ny + nz * nz), 1e-3f);
        s[0] = static_cast<uint8_t>(std::clamp(nx / len * 127.0f + 128.5f, 0.0f, 255.0f));
        s[1] = static_cast<uint8_t>(std::clamp(ny / len * 127.0f + 128.5f, 0.0f, 255.0f));
        // How far apart the normals under it point: the variance their average's length gives.
        const float spread = std::min(2.0f * (1.0f - len) / len, 1.0f);
        s[2] = byte_of(std::sqrt(std::sqrt(sum[1][2] * per + spread)));
        s[3] = nearest(sum[1][3] * per);
        if (layers > 2) {
          uint8_t* e = &out[small * 2 + (y * dw + x) * 4];
          for (size_t k = 0; k < 3; ++k) e[k] = t.encode(sum[2][k] * per);
          e[3] = 255;
        }
      }
    }
  });
  return out;
}

}  // namespace

MaterialMaps pack_material_maps(const MaterialPictures& p) {
  MaterialMaps m;
  if (!has(p.colour)) return m;
  int w = 0, h = 0;
  for (const assets::Image* i : {p.colour, p.normal, p.surface, p.emissive}) {
    if (!has(i)) continue;
    w = std::max(w, i->width);
    h = std::max(h, i->height);
  }
  if (std::max(w, h) > static_cast<int>(kMaterialSide)) return m;
  m.width = static_cast<uint32_t>(w);
  m.height = static_cast<uint32_t>(h);
  m.layers = has(p.emissive) ? 3 : 2;
  const size_t plane = size_t{m.width} * m.height * 4;
  std::vector<uint8_t> top(plane * m.layers);
  const uint8_t flat_surface[4] = {255, byte_of(p.rough), byte_of(p.metal), 255};
  core::parallel_bands(m.height, kBands, [&](size_t from, size_t to) {
    for (auto y = static_cast<uint32_t>(from); y < to; ++y) {
      for (uint32_t x = 0; x < m.width; ++x) {
        uint8_t* o = &top[(size_t{y} * m.width + x) * 4];
        uint8_t normal[4] = {128, 128, 255, 255}, surface[4];
        std::copy_n(flat_surface, 4, surface);
        if (has(p.normal)) read_at(*p.normal, x, y, m.width, m.height, normal);
        if (has(p.surface)) read_at(*p.surface, x, y, m.width, m.height, surface);
        read_at(*p.colour, x, y, m.width, m.height, o);
        o[3] = surface[0];
        uint8_t* s = o + plane;
        s[0] = normal[0];
        s[1] = normal[1];
        s[2] = surface[1];
        s[3] = surface[2];
        if (m.layers > 2) read_at(*p.emissive, x, y, m.width, m.height, o + plane * 2);
      }
    }
  });
  m.levels.push_back(std::move(top));
  uint32_t lw = m.width, lh = m.height;
  while (lw > 1 || lh > 1) {
    const uint32_t nw = std::max(lw / 2, 1u), nh = std::max(lh / 2, 1u);
    m.levels.push_back(halve(m.levels.back(), lw, lh, nw, nh, m.layers));
    lw = nw;
    lh = nh;
  }
  return m;
}

wgpu::Texture make_material_texture(gpu::Device& device, std::string_view label,
                                    const MaterialMaps& maps, wgpu::TextureView& view) {
  wgpu::TextureDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  desc.dimension = wgpu::TextureDimension::e2D;
  desc.size = {maps.width, maps.height, maps.layers};
  desc.format = wgpu::TextureFormat::RGBA8Unorm;
  desc.mipLevelCount = static_cast<uint32_t>(maps.levels.size());
  wgpu::Texture texture = device.device.CreateTexture(&desc);
  for (uint32_t l = 0; l < desc.mipLevelCount; ++l) {
    const uint32_t w = std::max(maps.width >> l, 1u), h = std::max(maps.height >> l, 1u);
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = texture;
    dst.mipLevel = l;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = w * 4;
    layout.rowsPerImage = h;
    const wgpu::Extent3D size{w, h, maps.layers};
    device.queue.WriteTexture(&dst, maps.levels[l].data(), maps.levels[l].size(), &layout, &size);
  }
  wgpu::TextureViewDescriptor all{};
  all.dimension = wgpu::TextureViewDimension::e2DArray;
  view = texture.CreateView(&all);
  return texture;
}

wgpu::Sampler material_sampler(gpu::Device& device) {
  wgpu::SamplerDescriptor desc{};
  desc.label = "material";
  desc.addressModeU = wgpu::AddressMode::Repeat;
  desc.addressModeV = wgpu::AddressMode::Repeat;
  desc.magFilter = wgpu::FilterMode::Linear;
  desc.minFilter = wgpu::FilterMode::Linear;
  desc.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  desc.maxAnisotropy = 8;
  return device.device.CreateSampler(&desc);
}

}  // namespace ge::render
