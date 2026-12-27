// DEMOS in Quake III Arena's letters (q3_look.hpp), over the whole window: the sheet of
// demos_letters.hpp in the game's letters (`q3_letters`), BACK and PLAY in the window's corners.
// The boxes drawn go back to the page (`DemosPage::set_boxes`), so the pointer works on them.
//
// ge:summary DEMOS drawn over the whole window in Quake III Arena's letters, with BACK and PLAY
// ge:keywords q3-menu demos demo-browser full-screen search folders scoreboard play-button draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <utility>
#include <vector>

#include "shooters_edge/menu/demos_letters.hpp"
#include "shooters_edge/q3/menu/q3_sheet.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

void draw_q3_demos(ui::DrawList& list, DemosPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame) {
  const Q3Sheet sheet(list, art, frame);
  LetterKit k = sheet.letters();
  k.foot_side = kQ3RoundW * sheet.scale();
  std::vector<DemosButton> corners;
  if (!page.board_up()) {
    corners.push_back({sheet.round_button("back", "BACK", 0, false), DemosPress::back});
    if (!page.in_folders() && page.selection() != nullptr)
      corners.push_back({sheet.round_button("play", "PLAY", 1, true), DemosPress::play});
  }
  draw_demos_letters(list, page, k, frame.width, frame.height, frame.t, std::move(corners));
}

}  // namespace shooters_edge::menu
