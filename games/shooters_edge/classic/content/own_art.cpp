// A player's own small art, fitted to the pack's (own_art.hpp).
//
// ge:summary Finds a player's letters, bar and menu pictures and fits them to the pack's size
// ge:keywords own_art fitted_art art_times resize see-through premultiplied
// ge:skill classic
// ge:test tests/classic_content_own_pictures_test.cpp
#include "shooters_edge/classic/content/own_art.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "bsp/surface_maps.hpp"

namespace ge::classic::content {

int art_times(int width, int w, int most) {
  int k = 1;
  // The next one up once he is past half way to it.
  while (k * 2 <= most && width * 2 > w * k * 3) k *= 2;
  return k;
}

uint32_t fitted_art(const assets::Image& img, int w, int h, int most, assets::Image* out) {
  const int k = art_times(img.width, w, most);
  const int to_w = w * k, to_h = h * k;
  if (img.width == to_w && img.height == to_h) {
    *out = img;
    return uint32_t(k);
  }
  // Each colour counts by how much of it is seen, so a letter's edge takes nothing from what is
  // see-through beside it.
  std::vector<uint8_t> seen = img.rgba;
  for (size_t i = 0; i + 3 < seen.size(); i += 4)
    for (size_t c = 0; c < 3; ++c) seen[i + c] = uint8_t((seen[i + c] * seen[i + 3] + 127) / 255);
  std::vector<uint8_t> sized = bsp::resized_picture(seen, uint32_t(img.width), uint32_t(img.height),
                                                    uint32_t(to_w), uint32_t(to_h));
  for (size_t i = 0; i + 3 < sized.size(); i += 4) {
    const int a = sized[i + 3];
    if (a == 0) continue;
    for (size_t c = 0; c < 3; ++c) {
      const int full = (sized[i + c] * 255 + a / 2) / a;
      sized[i + c] = uint8_t(full > 255 ? 255 : full);
    }
  }
  *out = {to_w, to_h, std::move(sized)};
  return uint32_t(k);
}

uint32_t own_art(const SearchPath& files, std::span<const std::string> places, int w, int h,
                 std::string_view own, int most, assets::Image* out) {
  if (w <= 0 || h <= 0) return 0;
  const std::optional<OwnPicture> mine = own_picture(files, places, own);
  if (!mine || mine->image.width <= 0 || mine->image.height <= 0) return 0;
  return fitted_art(mine->image, w, h, most, out);
}

}  // namespace ge::classic::content
