// The console in a classic game's own look (console_look.hpp).
//
// ge:summary Builds the classic console's font, colours and background from the game's pictures
// ge:keywords console classic conback conchars glyph-sheet console-background
// ge:skill ui console classic
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/classic/console_look.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "ui/charset_font.hpp"

namespace ge::classic {

namespace ui = ge::ui;

namespace {

// A game's own console letters as a grid font: each pixel's ink its see-through times its
// brightness (a sheet of white letters on clear), each cell drawn `width` of its height wide
// (squeezed from its whole cell into the left of it) and stepped by that much, filtered at any
// size. False when the sheet is not square in 16 x 16 cells.
bool own_sheet_font(const ui::Image& sheet, float width, ui::Font& out) {
  constexpr int kCells = 16;
  if (sheet.empty() || sheet.width != sheet.height || sheet.width % kCells != 0) return false;
  const int size = sheet.width;
  const int cell = size / kCells;
  const int drawn =
      std::clamp(static_cast<int>(std::lround(static_cast<float>(cell) * width)), 1, cell);
  const auto ink = [&sheet, size](int x, int y) {
    const uint8_t* px =
        &sheet.rgba[(static_cast<size_t>(y) * static_cast<size_t>(size) + static_cast<size_t>(x)) *
                    4];
    return static_cast<int>(px[3]) * std::max({px[0], px[1], px[2]}) / 255;
  };
  std::vector<uint8_t> coverage(static_cast<size_t>(size) * static_cast<size_t>(size));
  for (int y = 0; y < size; ++y)
    for (int cx = 0; cx < size; cx += cell)
      for (int dx = 0; dx < drawn; ++dx) {
        const int from = cx + dx * cell / drawn, to = cx + (dx + 1) * cell / drawn;
        int sum = 0;
        for (int x = from; x < to; ++x) sum += ink(x, y);
        coverage[static_cast<size_t>(y) * static_cast<size_t>(size) +
                 static_cast<size_t>(cx + dx)] = static_cast<uint8_t>(sum / std::max(1, to - from));
      }
  std::vector<ui::GridFace> faces;
  faces.push_back({.size = size,
                   .columns = kCells,
                   .rows = kCells,
                   .coverage = std::move(coverage),
                   .baseline = 0.875f,
                   .advance = static_cast<float>(drawn) / static_cast<float>(cell),
                   .missing = '?'});
  return out.load_grid(std::move(faces));
}

}  // namespace

void console_look(const ConsoleArt& art, ClassicConsole& out) {
  out.font = ui::Font();
  out.style = {};
  out.back = nullptr;
  out.back_at = nullptr;
  if (art.own_glyphs != nullptr && !art.own_glyphs->empty() && art.own_style != nullptr &&
      *art.own_style) {  // a game's own console look
    if (!own_sheet_font(*art.own_glyphs, art.own_glyph_width, out.font)) return;
    out.style = **art.own_style;
    out.style.font = &out.font;
    out.back = art.back;
    out.back_at = art.back_at;
    return;
  }
  if (art.glyphs == nullptr || art.glyphs->empty() || !ui::sheet_font(*art.glyphs, out.font))
    return;
  ui::ConsoleStyle& st = out.style;
  st.font = &out.font;
  // The game's console: its lines in the sheet's own light grey, what the player typed and the
  // game's notices a little brighter, chat in the sheet's colours a shade warmer.
  st.kinds = {ui::hex(0xd8d8d8), ui::hex(0xffffff), ui::hex(0xf0e0b0), ui::hex(0xb8d8f0),
              ui::hex(0xf0c8f0), ui::hex(0xe0e8c8), ui::hex(0xffffff), ui::hex(0xffe090)};
  st.input = ui::hex(0xffffff);
  st.hint = ui::hex(0x8c7c64);
  st.cursor = ui::hex(0xe8d8b0);
  st.cursor_glyph = 11;         // the sheet's own cursor: its box cell
  st.edge = ui::hex(0x8c5c2c);  // the scroll marks; the panel has no edge line
  st.edge_px = 0;               // the game's console background ends in its own border
  st.list_fill = ui::hex(0x1c140c, 0.94f);
  st.list_lit = ui::hex(0x5c3c1c);
  st.list_name = ui::hex(0xe8dcc8);
  st.list_detail = ui::hex(0x9c8c74);
  st.notify_band = ui::hex(0x000000, 0.0f);  // the game wrote its notices straight on the view
  st.image_focus_y = 1;                      // the picture slides down with the panel
  st.bar_glyphs = true;  // the foot's download bar from the sheet's own bar pieces
  out.back = art.back;
}

const ui::Image* ClassicConsole::background() const {
  if (back_name.empty() || back_name == "conback" || !read_back) return back;
  if (back_name != read_name_) {
    read_name_ = back_name;
    read_ok_ = read_back(back_name, &own_back_);
  }
  return read_ok_ ? &own_back_ : back;
}

const ui::Image* ClassicConsole::background_at(double time_s) const {
  if (!back_at || !(back_name.empty() || back_name == "conback")) return background();
  // Drawn anew no oftener than a fast display shows it: what it costs, paid once a picture.
  constexpr double kAgainS = 1.0 / 120;
  if (moving_back_.empty() || time_s < moving_at_ || time_s - moving_at_ >= kAgainS) {
    back_at(time_s, moving_back_);
    moving_back_.revision++;  // the GPU's copy is old
    moving_at_ = time_s;
  }
  return moving_back_.empty() ? background() : &moving_back_;
}

void draw_game_console(ui::DrawList& list, const ge::console::ConsoleView& view,
                       const ClassicConsole& look, double t) {
  if (look.on())
    ui::draw_console(list, view, look.style,
                     view.cover() > 0 ? look.background_at(t) : look.background(), t);
  else
    ui::draw_console(list, view, {}, nullptr, t);
}

void draw_game_centre(ui::DrawList& list, const ge::console::ConsoleView& view,
                      const ClassicConsole& look, std::string_view text) {
  ui::draw_console_centre(list, view, look.on() ? look.style : ui::ConsoleStyle{}, text);
}

}  // namespace ge::classic
