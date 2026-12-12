// kits/brush/app/atlas_pages.hpp: the texture atlas as a virtual texture's pages: the size padded
// to a page times a power of two, the mips below the file's the 2 x 2 means down to one page, and a
// page cut from the right level with its border, the padding taking the atlas's edge texel.
//
// ge:summary Tests for the texture atlas streamed as virtual-texture pages
// ge:keywords test brush virtual-texture r_virtual_textures atlas pages fill
// ge:skill brush testing
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "brush/app/atlas_pages.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;

// A 300 x 200 atlas of two levels: level 0's texel (x, y) is (x, y, 7, 255) (x and y over 255
// wrapped), level 1 a flat (9, 9, 9, 255).
ba::Atlas sample_atlas() {
  ba::Atlas a;
  a.width = 300;
  a.height = 200;
  a.mips = 2;
  std::vector<uint8_t> top(size_t(a.width) * a.height * 4);
  for (uint32_t y = 0; y < a.height; ++y) {
    for (uint32_t x = 0; x < a.width; ++x) {
      uint8_t* t = &top[((size_t(y) * a.width) + x) * 4];
      t[0] = uint8_t(x), t[1] = uint8_t(y), t[2] = 7, t[3] = 255;
    }
  }
  a.levels.push_back(std::move(top));
  a.levels.emplace_back(size_t(150) * 100 * 4, uint8_t{9});
  return a;
}

TEST(the_atlas_is_padded_to_pages) {
  const ba::Atlas a = sample_atlas();
  const ge::render::VirtualTextureDesc d = ba::atlas_pages_desc(a);
  CHECK(d.width == 4 * ba::kAtlasPage && d.height == 2 * ba::kAtlasPage);
  CHECK(d.page == ba::kAtlasPage && d.atlas_tiles_x == ba::kAtlasTiles);
  CHECK(ba::atlas_pages_desc(ba::Atlas{}).width == 0);
}

TEST(mips_below_the_files_are_means_to_one_page) {
  const ba::Atlas a = sample_atlas();
  const ge::render::VirtualTextureDesc d = ba::atlas_pages_desc(a);
  const auto extra = ba::atlas_extra_mips(a, d);
  // 512 x 256 down to a page of 128: mips 0..2; the file has 0 and 1, so one more.
  CHECK(extra.size() == 1);
  CHECK(extra[0].size() == size_t(128) * 64 * 4);
  CHECK(extra[0][0] == 9 && extra[0][3] == 9);  // the flat level's mean
}

TEST(a_page_is_cut_from_its_level_with_its_border) {
  const ba::Atlas a = sample_atlas();
  const ge::render::VirtualTextureDesc d = ba::atlas_pages_desc(a);
  auto extra =
      std::make_shared<const std::vector<std::vector<uint8_t>>>(ba::atlas_extra_mips(a, d));
  const ge::render::VtFill fill = ba::atlas_pages_fill(a, d, extra);
  const uint32_t tile = d.page + (2 * d.border);
  std::vector<uint8_t> t(size_t(tile) * tile * 4);
  fill(0, 1, 0, t.data());  // mip 0, the second page across
  const auto at = [&](uint32_t x, uint32_t y) { return &t[((size_t(y) * tile) + x) * 4]; };
  // The page's first texel is the atlas's (128, 0); the border before it (124, 0).
  CHECK(at(d.border, d.border)[0] == 128 && at(d.border, d.border)[1] == 0);
  CHECK(at(0, d.border)[0] == 124);
  // Above the atlas's top edge the border takes the edge's row.
  CHECK(at(d.border, 0)[1] == 0);
  // Past the atlas's right edge (300) the padding takes the edge's column: page 2's texels.
  fill(0, 2, 0, t.data());
  CHECK(at(d.border + 60, d.border)[0] == (299 & 0xFF));
  // The extra mip's page.
  fill(2, 0, 0, t.data());
  CHECK(at(d.border, d.border)[2] == 9);
}

}  // namespace
