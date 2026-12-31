// QUAKE'S GLYPH SHEET OFF ITS PACKS: the 128 x 128 sheet (`conchars` in `gfx.wad`, index 0
// see-through, in `gfx/palette.lmp`'s colours) the client row's `caption_glyphs` hook gives
// (client/hud/caption_glyphs.hpp), so the demo video's words are written in Quake's letters.
//
// ge:summary Quake's row hook: the conchars glyph sheet read off its packs
// ge:keywords q1 conchars glyph-sheet gfx-wad palette caption q1_caption_glyphs
// ge:skill shooter ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#pragma once

#include <string>

#include "shooters_edge/client/hud/caption_glyphs.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

// The packs' sheet into `*out`; false with the reason when the packs lack the palette or the sheet.
bool q1_caption_glyphs(const CaptionFind& find, ge::ui::Image* out, std::string* why);

}  // namespace shooters_edge::client
