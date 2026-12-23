// THE PICTURES: the pack's 2D art (the status bar and its digits, the portraits, the icons, the
// console's font sheet and the menus' pictures) read out of the pack and turned from palette
// indices into colours, for a HUD or a menu to draw in place of its own art.
//
// The pictures come from two places: every picture lump and the font sheet in the pack's
// `gfx.wad`, named by their lump names in lower case (`sbar`, `num_0`, `face1`, `conchars`), and
// every picture file under `gfx/` in the pack (`gfx/ranking.lmp` is `gfx/ranking`). A file under
// `gfx/` that is not a picture (the palette, the colour map) is left out. A row with no wad (the
// Quake II) has only its picture files, PCX pictures under `pics/` drawn in the game's palette.
// Each picture's colours are the pack's palette's; index 255 is see-through in a picture, and index
// 0 in the font sheet, as the classic renderer drew them. `picture_rgba` scales and filters
// nothing: a HUD draws such a picture at a whole number of screen pixels a pixel, sampled nearest.
//
// ENHANCED (`enhance_picture`), a picture is drawn anew larger by the textures' grower
// (texture.hpp), as a drawing: every line of it is meant, none of it is grain. It ends at its sides
// and never wraps, what is seen through takes the colour beside it, so no fringe shows, and its
// outline is drawn as the slope or the ring its texels stood for. The font sheet's cells are set
// apart before it is drawn, so no glyph bleeds into the next.
//
// A HUD draws the result at `scale` picture pixels an art pixel, filtered.
//
// ge:summary The pack's 2D pictures (gfx.wad and gfx/*.lmp) read, turned into RGBA and drawn large
// ge:keywords classicenhance pictures wad lmp status-bar hud menu conchars palette transparent
// ge:keywords enhance_picture upscale 2d-art glyph-sheet alpha bleed charset
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pictures_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classicenhance/texture.hpp"
#include "vfs/wad.hpp"

namespace ge::classicenhance {

struct PackPicture {
  std::string name;       // `sbar`, `conchars`, `gfx/ranking`: the file's path under pictures/
  std::string from;       // `gfx.wad` or the picture's path in the pack
  int transparent = 255;  // the index drawn see-through
  vfs::IndexedPicture picture;
};

// Every picture in `pack`, the wad's in its directory's order then `gfx/`'s by path, with the
// palette; false with the reason when the pack has no palette, or the row names a wad the pack
// lacks or that is damaged. A wad lump that is neither a picture nor the font sheet is skipped.
bool pack_pictures(std::span<const uint8_t> pack, classic::Palette* palette,
                   std::vector<PackPicture>* out, std::string* error,
                   const classic::content::Profile& profile = classic::content::q1_profile());

// The picture in the palette's colours, `transparent` drawn with alpha 0.
assets::Image picture_rgba(const vfs::IndexedPicture& picture, const classic::Palette& palette,
                           int transparent);

// The picture drawn `options.scale` times larger (above; less when it would pass kLargestSide):
// RGBA, sRGB, the see-through texels at alpha 0 carrying their neighbours' colours.
assets::Image enhance_picture(const PackPicture& picture, const classic::Palette& palette,
                              const EnhanceOptions& options = {});
// A full-colour picture (`rgba`, alpha 0 see-through) drawn the same way; `glyph_sheet`: a
// font sheet of 16 x 16 cells, set apart so no glyph bleeds into the next.
assets::Image enhance_picture(const assets::Image& rgba, bool glyph_sheet,
                              const EnhanceOptions& options = {});

}  // namespace ge::classicenhance
