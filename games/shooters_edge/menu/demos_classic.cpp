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

#include "shooters_edge/menu/classic_pages.hpp"
#include "shooters_edge/menu/demos_letters.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

// The game's own board has its own pictures and thick letters: the map stays well seen behind it.
constexpr float kFinaleDark = 0.3f;

void DemosPage::draw_classic(ui::DrawList& list, const ClassicArt& art, int width, int height,
                             double t) {
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)}, ui::hex(0x000000, 0.8f));
  if (board_up()) {
    // The game's own board while it holds every player: those past its last line would be lost.
    const int held = board()->teamplay ? 12 : 14;
    const auto played =
        std::ranges::count_if(board()->rows, [](const ScoreRow& r) { return !r.spectator; });
    if (art.pages != nullptr && art.pages->board != nullptr && played <= held) {
      draw_map(list, {0, 0, static_cast<float>(width), static_cast<float>(height)}, kFinaleDark, 0);
      (board()->teamplay ? draw_team_scoreboard : draw_scoreboard)(list, art, width, height,
                                                                   *board(), board_view_);
      set_boxes({}, {}, {});
      return;
    }
  }
  const LetterKit k = classic_letters(list, art, width, height, t);
  draw_demos_letters(list, *this, k, width, height, t);
}

}  // namespace shooters_edge::menu
