// The screen pieces every game on this technology shares (screen_parts.hpp).
//
// ge:summary The shared screen pieces: the console's colours and the crosshair marks read in order
// ge:keywords gen3 crosshair crosshair-marks console-style
// ge:skill gen3
// ge:test tests/gen3_screen_parts_test.cpp
#include "gen3/screen_parts.hpp"

#include <utility>

namespace ge::gen3 {

ui::ConsoleStyle console_style(ui::Color edge) {
  ui::ConsoleStyle st;
  const ui::Color white = ui::hex(0xffffff);
  const ui::Color chat = ui::hex(0x00ff00);
  st.kinds = {
      white, white, chat, ui::hex(0x00ffff), ui::hex(0xff00ff), chat, white, ui::hex(0xffff00)};
  st.input = white;
  st.cursor = white;
  st.edge = edge;
  st.edge_px = 2;
  st.list_fill = ui::hex(0x000000, 0.9f);
  st.list_lit = ui::hex(0x404040);
  st.notify_band = ui::hex(0x000000, 0.0f);
  st.image_focus_y = 0;
  st.cursor_glyph = 11;
  return st;
}

bool crosshair_marks(const OpenPicture& open, float drawn_px, CrosshairSet& out) {
  for (char c = 'a'; c <= 'j'; c++) {
    std::optional<ui::Image> mark = open(std::string("gfx/2d/crosshair") + c + ".tga");
    if (!mark || mark->width <= 0 || mark->height <= 0) break;
    out.marks.push_back(std::move(*mark));
  }
  if (out.marks.empty()) return false;
  out.density = static_cast<float>(out.marks[0].width) / drawn_px;
  return true;
}

}  // namespace ge::gen3
