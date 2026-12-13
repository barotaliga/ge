// A classic pack's picture in colour (palette_picture.hpp).
//
// ge:summary A classic pack's indexed picture coloured by its palette, one index see-through
// ge:keywords palette palette_picture indexed-picture see-through
// ge:skill classic ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/classic/palette_picture.hpp"

#include <cstddef>

namespace ge::classic {

namespace ui = ge::ui;
namespace vfs = ge::vfs;

ui::Image palette_picture(const vfs::IndexedPicture& p, std::span<const uint8_t> palette,
                          int clear) {
  ui::Image img;
  img.width = p.width;
  img.height = p.height;
  img.rgba.resize(static_cast<size_t>(p.width) * static_cast<size_t>(p.height) * 4);
  for (size_t i = 0; i < p.indices.size(); i++) {
    const uint8_t k = p.indices[i];
    uint8_t* px = &img.rgba[i * 4];
    const size_t at = size_t{k} * 3;
    px[0] = palette[at];
    px[1] = palette[at + 1];
    px[2] = palette[at + 2];
    px[3] = k == clear ? 0 : 255;
  }
  return img;
}

}  // namespace ge::classic
