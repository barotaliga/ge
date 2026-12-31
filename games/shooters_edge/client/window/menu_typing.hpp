// A MENU'S ROW OF WORDS at the keyboard: your name, a server's name or address, a file's name.
// While such a row has the focus the letters typed go into it, so W, A, S, D, R and SPACE, which
// move a menu elsewhere, are letters here; the arrows, ENTER and ESCAPE still move, press and
// leave.
//
// ge:summary The keyboard on a menu row that takes words: letters typed, BACKSPACE, paste
// ge:keywords menu typing text row name hostname address backspace paste type_in_row wants_text
// ge:skill ui input
// ge:test tests/shooters_edge_menu_typing_test.cpp
#pragma once

#include <functional>
#include <string>

#include "input/event.hpp"
#include "input/state.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::client {

// The frame's presses in `mi` made those of a row that takes words: `queue`'s typed characters
// (and `paste`'s text for a Command-V or Ctrl-V, on one line) in `typed`, BACKSPACE and its repeats
// as `erase`, and the presses that letter keys and SPACE stand for taken out.
void type_in_row(const ge::input::Queue& queue, const ge::input::InputState& held,
                 const std::function<std::string()>& paste, ge::ui::MenuInput& mi);

}  // namespace shooters_edge::client
