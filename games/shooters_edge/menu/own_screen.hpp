// A GAME'S OWN SCREEN IN THE MENU: a screen the game module draws itself and that has the menu's
// keys while it is up (`MenuTable::own_screen`; Quake III Arena's report after a single-player
// arena). `menu_own <words>` on the console opens it, made from those words; the menu is up while
// it is, every frame's input is handed to it and it draws itself over the world (the level stays
// drawn under it). The console lines it runs go through the player's console, as typed; the sounds
// it starts are played as the menu's own clicks. Once it says it closed, the menu is down. A game
// whose table has none says so and opens nothing.
//
// ge:summary A game's own screen in the menu, opened by menu_own with the words it is made from
// ge:keywords menu own-screen menu_own game-screen hooks open update draw take_sounds postgame
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

struct OwnScreenOpen {
  const ge::classic::content::SearchPath* files = nullptr;  // the game's (null: none loaded)
  ge::console::Console* console = nullptr;                  // the player's
  std::string_view words;                                   // what `menu_own` was given
  PictureUpgrade upgrade = {};                              // classic-enhance's copies
};

struct OwnScreen {
  // The screen made from the words; null when they make none (the reason printed to the console).
  std::shared_ptr<void> (*open)(const OwnScreenOpen& open);
  // A frame's input, `dt` seconds after the last; false once it closed itself.
  bool (*update)(void* screen, const ge::ui::MenuInput& in, double dt);
  // It drawn over the window (`width` by `height` px), `t` seconds on the clock.
  void (*draw)(void* screen, ge::ui::DrawList& list, int width, int height, double t);
  // The sounds it started since the last call, by their names in the game's sound folder, moved
  // into `names`; each heard centred, as the menu's own clicks.
  void (*take_sounds)(void* screen, std::vector<std::string>& names);
};

}  // namespace shooters_edge::menu
