// The map's texture atlas cut into a virtual texture's pages (atlas_pages.hpp).
//
// ge:summary The texture atlas's virtual-texture shape, its mips below the file's, the page filler,
// ge:summary the stream's frame
// ge:keywords virtual-texture r_virtual_textures atlas pages fill mips
// ge:skill brush render
// ge:test tests/brush_atlas_pages_test.cpp
#include "brush/app/atlas_pages.hpp"

#include "brush/app/bsp_draw.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <string>
#include <utility>

namespace ge::brush::app {

namespace {

// A level's size, a texel at least each way.
uint32_t side(uint32_t full, uint32_t mip) { return std::max(full >> mip, 1u); }

// Reads texels of one mip, the padding past its edge taking the edge's texel.
struct MipReader {
  const uint8_t* rgba = nullptr;
  uint32_t w = 1, h = 1;
  const uint8_t* at(int64_t x, int64_t y) const {
    const auto cx = size_t(std::clamp<int64_t>(x, 0, int64_t(w) - 1));
    const auto cy = size_t(std::clamp<int64_t>(y, 0, int64_t(h) - 1));
    return rgba + ((cy * w) + cx) * 4;
  }
};

MipReader reader(const Atlas& atlas, const std::vector<std::vector<uint8_t>>& extra,
                 const render::VirtualTextureDesc& desc, uint32_t mip) {
  if (mip < atlas.mips)
    return {atlas.levels[mip].data(), side(atlas.width, mip), side(atlas.height, mip)};
  return {extra[mip - atlas.mips].data(), side(desc.width, mip), side(desc.height, mip)};
}

}  // namespace

render::VirtualTextureDesc atlas_pages_desc(const Atlas& atlas) {
  render::VirtualTextureDesc d;
  if (atlas.width == 0 || atlas.height == 0 || atlas.levels.empty()) return d;
  const auto pages = [](uint32_t texels) {
    return std::bit_ceil((texels + kAtlasPage - 1) / kAtlasPage);
  };
  d.page = kAtlasPage;
  d.width = kAtlasPage * pages(atlas.width);
  d.height = kAtlasPage * pages(atlas.height);
  d.atlas_tiles_x = d.atlas_tiles_y = kAtlasTiles;
  d.srgb = true;  // the atlas's bytes are sRGB colour: read back linear, as the whole atlas is
  return d;
}

std::vector<std::vector<uint8_t>> atlas_extra_mips(const Atlas& atlas,
                                                   const render::VirtualTextureDesc& desc) {
  std::vector<std::vector<uint8_t>> extra;
  std::string why;
  const render::VtLayout lay = render::vt_layout(desc, &why);
  for (uint32_t m = atlas.mips; m < lay.mips; ++m) {
    const MipReader up = reader(atlas, extra, desc, m - 1);
    const uint32_t w = side(desc.width, m), h = side(desc.height, m);
    std::vector<uint8_t> level(size_t(w) * h * 4);
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        const uint8_t* q[4] = {up.at(2 * int64_t(x), 2 * int64_t(y)),
                               up.at((2 * int64_t(x)) + 1, 2 * int64_t(y)),
                               up.at(2 * int64_t(x), (2 * int64_t(y)) + 1),
                               up.at((2 * int64_t(x)) + 1, (2 * int64_t(y)) + 1)};
        uint8_t* out = &level[((size_t(y) * w) + x) * 4];
        for (int c = 0; c < 4; ++c)
          out[c] = uint8_t((q[0][c] + q[1][c] + q[2][c] + q[3][c] + 2) / 4);
      }
    }
    extra.push_back(std::move(level));
  }
  return extra;
}

render::VtFill atlas_pages_fill(const Atlas& atlas, const render::VirtualTextureDesc& desc,
                                std::shared_ptr<const std::vector<std::vector<uint8_t>>> extra) {
  return [&atlas, desc, extra = std::move(extra)](uint32_t mip, uint32_t px, uint32_t py,
                                                  uint8_t* rgba) {
    const MipReader r = reader(atlas, *extra, desc, mip);
    const uint32_t tile = desc.page + (2 * desc.border);
    const int64_t x0 = (int64_t(px) * desc.page) - desc.border;
    const int64_t y0 = (int64_t(py) * desc.page) - desc.border;
    for (uint32_t ty = 0; ty < tile; ++ty)
      for (uint32_t tx = 0; tx < tile; ++tx)
        std::memcpy(rgba + ((size_t(ty) * tile) + tx) * 4, r.at(x0 + tx, y0 + ty), 4);
  };
}

bool create_atlas_pages(gpu::Device& device, BspDraw& d, const Scene& scene) {
  d.pages.reset();
  d.page_mips.reset();
  if (!d.pages_wanted) return false;
  if (d.narrow) return false;  // its shaders have no room for the stream's textures
  const render::VirtualTextureDesc desc = atlas_pages_desc(scene.textures);
  if (desc.width == 0) return false;
  auto mips = std::make_shared<const std::vector<std::vector<uint8_t>>>(
      atlas_extra_mips(scene.textures, desc));
  auto vt = std::make_shared<render::VirtualTexture>();
  if (!vt->create(device, desc, atlas_pages_fill(scene.textures, desc, mips), "bsp.pages"))
    return false;
  d.pages = std::move(vt);
  d.page_mips = std::move(mips);
  return true;
}

void set_bsp_pages(BspDraw& d, bool on) { d.pages_wanted = on; }

void begin_bsp_pages(BspDraw& d, wgpu::CommandEncoder& encoder) {
  if (d.pages) d.pages->begin(encoder);
}

void end_bsp_pages(gpu::Device& device, BspDraw& d, wgpu::CommandEncoder& encoder) {
  if (d.pages) d.pages->end(device, encoder);
}

void bsp_pages_submitted(gpu::Device& device, BspDraw& d) {
  if (!d.pages) return;
  d.pages->after_submit(device);
  d.page_gate.submitted(device);
}

}  // namespace ge::brush::app
