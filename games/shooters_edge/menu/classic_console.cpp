// The console in a classic game's own look (classic_console.hpp).
//
// ge:summary The menu's pictures handed to the classic layer's console look
// ge:keywords console classic conback conchars glyph-sheet console-background
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/classic_console.hpp"

namespace shooters_edge::menu {

void classic_console(const ClassicArt& art, ClassicConsole& out) {
  ge::classic::console_look({.glyphs = &art.text_sheet(),
                             .own_glyphs = &art.console_glyphs,
                             .own_style = &art.console_style,
                             .own_glyph_width = art.console_glyph_width,
                             .back = art.find("conback"),
                             .back_at = art.console_back_at},
                            out);
}

}  // namespace shooters_edge::menu
