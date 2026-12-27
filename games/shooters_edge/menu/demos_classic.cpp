// DEMOS in the loaded classic game's letters (demos_page.hpp), over the whole window: the sheet
// of demos_letters.hpp in the game's glyphs, smaller than its menu's so that many recordings and
// the whole board stand side by side; and the board over the whole screen as the game draws its
// own, when that holds every player.
//
// ge:summary DEMOS over the whole window in the classic glyph sheet, and the game's own full board
// ge:keywords menu classic demos draw_classic full-screen glyph-rows full-board letter-scale
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <cmath>
#include <string>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/classic_pages.hpp"
#include "shooters_edge/menu/demos_letters.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

// Screen px a glyph's px: whole, from 80 to 120 letters across a window lying down and 45 across
// one standing up; a player's own menu size makes it larger or smaller in step.
float letter_scale(const ClassicArt& art, int width, int height) {
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float fit = w > h ? std::min(w / 800, h / 420) : w / 360;
  float scale = std::max(1.0f, std::floor(fit + 0.4f));
  if (art.scale > 0) {
    const float menu = std::max(1.0f, std::floor(std::min(w / 320, h / art.screen_height())));
    scale = std::clamp(std::round(scale * art.scale / menu), 1.0f, std::max(1.0f, w / 320));
  }
  return scale;
}

}  // namespace

void DemosPage::draw_classic(ui::DrawList& list, const ClassicArt& art, int width, int height,
                             double t) {
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)}, ui::hex(0x000000, 0.8f));
  if (board_up()) {
    // The game's own board while it holds every player: those past its last line would be lost.
    const int held = board()->teamplay ? 12 : 14;
    const auto played =
        std::ranges::count_if(board()->rows, [](const ScoreRow& r) { return !r.spectator; });
    if (art.pages != nullptr && art.pages->board != nullptr && played <= held) {
      (board()->teamplay ? draw_team_scoreboard : draw_scoreboard)(list, art, width, height,
                                                                   *board(), board_view_);
      set_boxes({}, {}, {});
      return;
    }
  }
  ClassicLayout l;
  l.scale = letter_scale(art, width, height);
  const ClassicPen pen{list, art, l};
  const float s = l.scale;
  DemosLetters k;
  k.w = art.glyph_width * s, k.h = 8 * s, k.pitch = 10 * s, k.title_h = 16 * s;
  k.caret = "\x0b";
  k.plain = [](std::string_view text) { return glyph_safe(ge::classic::plain_text(text)); };
  k.text = [&](std::string_view text, float x, float y, DemosInk ink) {
    pen.text(text, x / s, y / s, ink == DemosInk::label, ink == DemosInk::faded ? 0.6f : 1.0f);
  };
  k.title = [&](std::string_view text, float x, float y) { pen.big_text(text, x / s, y / s); };
  k.mark = [&](const ui::Rect& row, float x) {
    list.rect(row, ui::hex(0xffffff, 0.12f));
    const int frame = static_cast<int>(std::floor(t * 4)) & 1;
    pen.glyph(static_cast<uint8_t>(12 + frame), (x - k.w * 1.25f) / s, (row.y + s) / s);
  };
  draw_demos_letters(list, *this, k, width, height, t);
}

}  // namespace shooters_edge::menu
