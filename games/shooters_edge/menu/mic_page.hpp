// THE MICROPHONE ON THE MODERN MENU'S AUDIO PAGE: the engine's rows (`ge::ui::MicRows`: Mic Device,
// Mic Test), the same in every game, under the Microphone row, with the names other games' players
// search by. What is wrong with the microphone is said where the row's hint stands, and the meter
// beside Mic Test. The window hands its microphone in (`GameMenu::set_microphone`); with none (a
// lab, a server) the page has none of them. The test ends when its page is left.
//
// ge:summary The modern menu's microphone rows: the device, hear yourself, the meter, its words
// ge:keywords mic-page microphone mic-device mic-test hear-yourself level-meter set_microphone
// ge:keywords voice_device voice_test audio-page voice-chat
// ge:skill ui audio
// ge:test tests/shooters_edge_menu_mic_test.cpp
#pragma once

#include <optional>
#include <vector>

#include "ui/mic_rows.hpp"

namespace shooters_edge::menu {

class MicPage {
 public:
  // The window's microphone; null: no rows. It outlives the menu.
  void set_desk(ge::ui::MicDesk* desk) { desk_ = desk; }
  // The rows put on `menu`'s audio page, just built anew; `shown` false: this menu has none.
  void build(ge::ui::Menu& menu, bool shown);
  // Each frame, before the menu's input; and its events after it.
  void refresh(ge::ui::Menu& menu);
  void handle(const std::vector<ge::ui::MenuEvent>& events);
  // The menu put away on top of `menu`'s page: a test begun on it ends.
  void leave(const ge::ui::Menu& menu);
  // An event of these rows, which no row of the game's tables answers.
  bool owns(const ge::ui::MenuEvent& e) const;
  // The meter beside Mic Test, in the looks that draw their own rows; `rows` each row's box.
  void draw(ge::ui::DrawList& list, const ge::ui::Menu& menu, const std::vector<ge::ui::Rect>& rows,
            int width, int height) const;

 private:
  ge::ui::MicDesk* desk_ = nullptr;
  std::optional<ge::ui::MicRows> rows_;
};

// Where the meter stands for the row `box`: after it, or in its right end when it is as wide as the
// page.
ge::ui::Rect mic_meter_place(const ge::ui::Rect& box, int width, int height);

}  // namespace shooters_edge::menu
