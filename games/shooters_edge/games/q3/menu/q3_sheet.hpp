// QUAKE III ARENA'S LETTERS FOR THE PAGES OVER THE WHOLE WINDOW (menu/letter_sheet.hpp): the game's
// 640 x 480 px from the window's corner, 48 letters across one standing; the small letters (the
// picked line on its bar, pulsing yellow), a title in the banner's or the menu's capitals, and the
// round buttons along the bottom.
//
// ge:summary Quake III Arena's letters, titles and round buttons as a whole-window page's kit
// ge:keywords q3-menu full-screen letters kit round-buttons back play fight sheet pulse
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/letter_sheet.hpp"

namespace shooters_edge::menu {

inline constexpr float kQ3RoundW = 128, kQ3RoundH = 64;  // a round button, the game's px

class Q3Sheet {
 public:
  // Darkens the window. Everything given must outlive the sheet and its letters.
  Q3Sheet(ge::ui::DrawList& list, const Q3MenuArt& art, const OwnLookFrame& frame);
  Q3Sheet(const Q3Sheet&) = delete;
  Q3Sheet& operator=(const Q3Sheet&) = delete;

  float scale() const { return layout_.scale; }
  // The foot keeps `kQ3RoundH` for the buttons.
  LetterKit letters() const;
  // The button of picture `name` (`words` where the packs lack it), its middle `along` the way
  // from the left corner (0) to the right one (1); `lit` glows as what ENTER does. Its box.
  ge::ui::Rect round_button(std::string_view name, std::string_view words, float along,
                            bool lit) const;
  // A picture in a box of window px.
  void picture(const ge::ui::Image& image, const ge::ui::Rect& box) const;

 private:
  ge::ui::DrawList& list_;
  const Q3MenuArt& art_;
  Q3Layout layout_;
  Q3Pen pen_;
  float width_, height_, pulse_;
};

}  // namespace shooters_edge::menu
