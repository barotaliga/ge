// Quake's glyph sheet off its packs (q1_caption_glyphs.hpp).
//
// ge:summary Quake's conchars glyph sheet read off gfx.wad in gfx/palette.lmp's colours
// ge:keywords q1 conchars glyph-sheet gfx-wad palette caption q1_caption_glyphs
// ge:skill shooter ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#include "shooters_edge/games/q1/client/q1_caption_glyphs.hpp"

#include <cstddef>

#include "vfs/wad.hpp"

namespace shooters_edge::client {

bool q1_caption_glyphs(const CaptionFind& find, ge::ui::Image* out, std::string* why) {
  std::vector<uint8_t> pal_store, wad_store;
  const std::span<const uint8_t> palette = find("gfx/palette.lmp", pal_store);
  if (palette.size() != 768) {
    if (why != nullptr) *why = "the packs have no gfx/palette.lmp of 768 bytes";
    return false;
  }
  const std::span<const uint8_t> wad_bytes = find("gfx.wad", wad_store);
  ge::vfs::Wad wad;
  std::string bad;
  if (wad_bytes.empty() || !ge::vfs::read_wad(wad_bytes, &wad, &bad)) {
    if (why != nullptr)
      *why = "the packs have no readable gfx.wad" + (bad.empty() ? "" : ": " + bad);
    return false;
  }
  const ge::vfs::WadEntry* e = ge::vfs::wad_find(wad, "conchars");
  ge::vfs::IndexedPicture p;
  if (e == nullptr ||
      !ge::vfs::read_raw_picture(ge::vfs::wad_lump(wad_bytes, *e), 128, 128, &p, &bad)) {
    if (why != nullptr) *why = "gfx.wad has no 128 x 128 glyph sheet \"conchars\"";
    return false;
  }
  out->width = p.width;
  out->height = p.height;
  out->rgba.resize(p.indices.size() * 4);
  for (size_t i = 0; i < p.indices.size(); i++) {
    const size_t at = size_t{p.indices[i]} * 3;
    out->rgba[i * 4] = palette[at];
    out->rgba[i * 4 + 1] = palette[at + 1];
    out->rgba[i * 4 + 2] = palette[at + 2];
    out->rgba[i * 4 + 3] = p.indices[i] == 0 ? 0 : 255;
  }
  return true;
}

}  // namespace shooters_edge::client
