// ge:summary A classic pack's palette read by its content row
// ge:keywords palette colormap fullbright read_palette to_rgba
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_texture_test.cpp
#include "shooters_edge/classic/enhance/palette.hpp"

#include <cstring>

namespace ge::classic {

bool read_palette(const content::Profile& p, const vfs::Pak& pak, std::span<const uint8_t> bytes,
                  Palette* out, std::string* error) {
  const vfs::PakEntry* pal = vfs::pak_find(pak, p.palette);
  const std::span<const uint8_t> rgb = pal == nullptr
                                           ? std::span<const uint8_t>{}
                                           : content::palette_of(p, vfs::pak_file(bytes, *pal));
  if (rgb.size() < out->rgb.size()) {
    *error = "the pack has no palette in " + std::string(p.palette) + "; it is not " +
             std::string(p.what) + "'s pack (profile " + std::string(p.id) + ")";
    return false;
  }
  std::memcpy(out->rgb.data(), rgb.data(), out->rgb.size());
  return true;
}

assets::Image to_rgba(std::span<const uint8_t> indexed, int width, int height,
                      const Palette& palette) {
  assets::Image img{width, height, std::vector<uint8_t>(size_t(width) * size_t(height) * 4, 255)};
  for (size_t i = 0; i < size_t(width) * size_t(height) && i < indexed.size(); i++) {
    const size_t p = size_t(indexed[i]) * 3;
    img.rgba[4 * i] = palette.rgb[p];
    img.rgba[4 * i + 1] = palette.rgb[p + 1];
    img.rgba[4 * i + 2] = palette.rgb[p + 2];
  }
  return img;
}

}  // namespace ge::classic
