// WORDS IN A CLASSIC GAME'S GLYPH SHEET: lines of a caption drawn over a picture in the 16 x 16
// cell sheet every classic game writes its console in (its second half gold), or in the engine's
// rounded charset when there is no sheet, the gold lines tinted. A line is `caption_size` px tall
// (8 px at 360 lines of picture, 24 at 1080), so the sheet's cells land on a whole number of
// screen pixels. The text keeps the sheet's own bytes (its gold half, its brackets and rules),
// which the charset, lacking them, draws as plain ASCII (`plain_text`).
//
// Where the sheet comes from is the game's: its packs (the client row's `caption_glyphs`,
// client/hud/caption_glyphs.hpp) or classic enhance's copy in the pack's cache
// (`caption_glyphs_from_png`). The demo video's corner (client/demos/demo_caption.hpp) is the first
// user.
//
// ge:summary Caption lines drawn in a classic glyph sheet or the charset; plain text; PNG sheets
// ge:keywords caption glyph-sheet conchars charset plain_text draw_caption draw_centre gold
// ge:keywords caption_size caption-line font-bytes
// ge:skill classic ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace ge::classic {

struct CaptionLine {
  std::string text;
  bool gold = false;  // drawn from the glyph sheet's second half (the charset: tinted)
};

// The font's bytes as plain ASCII: the gold half folded onto the white, the gold figures as their
// digits, the brackets and rules as `[`, `]` and `-`, the dots as `.`, every other control byte
// dropped, and a colour mark (a caret and the character after it) left out.
std::string plain_text(std::string_view text);
// The same for a server's log: carets stay, and so do line ends and tabs.
std::string plain_log(std::string_view text);

// A line's height in pixels for a picture `height` px tall: 8 px for every 360 lines, at least 8.
int caption_size(int height);

// A glyph sheet from a PNG (classic-enhance's `pictures/conchars.png`); false when it is missing,
// not a PNG, or not 16 cells a side (its sides a multiple of 16).
bool caption_glyphs_from_png(const std::filesystem::path& path, ge::ui::Image* out);

// `lines` in the upper left of a `width` x `height` picture in `glyphs` (empty: the charset), then
// `notices` under them after a gap.
void draw_caption(ge::ui::DrawList& dl, const ge::ui::Image& glyphs, int width, int height,
                  std::span<const CaptionLine> lines, std::span<const CaptionLine> notices = {});
// How far down the picture (px) `draw_caption` reaches with that many lines and notices: 0 for
// none.
float caption_bottom(const ge::ui::Image& glyphs, int height, size_t lines, size_t notices);
// A centre print's lines, each centred, the block a third of the way down.
void draw_centre(ge::ui::DrawList& dl, const ge::ui::Image& glyphs, int width, int height,
                 std::string_view text);

}  // namespace ge::classic
