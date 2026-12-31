// WHETHER THE WINDOW IS ON ITS TITLE: the title (the night or a classic game's console
// background, the main menu over it) stays up until a game is played. Closing the title's menu
// leaves it; so does a map's world played with the menu shut, as when the map was started from
// the console (`map`, `newgame`) and the menu was never opened. The menu opened after that is
// drawn over the game, not over the title.
//
// ge:summary Whether the window is still on its title: a map played with the menu shut leaves it
// ge:keywords title on_title main-menu togglemenu escape newgame map console-started
// ge:skill ui shooter
// ge:test tests/shooters_edge_title_state_test.cpp
#pragma once

namespace shooters_edge::client {

// `on_title` after a frame: false once a map's world is drawn (`map_played`) with the menu shut.
inline bool still_on_title(bool on_title, bool menu_open, bool map_played) {
  return on_title && (menu_open || !map_played);
}

}  // namespace shooters_edge::client
