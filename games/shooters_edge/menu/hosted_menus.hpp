// A GAME'S MENUS RUN BY ITS OWN CODE: the hooks a game module hands the menu (`MenuTable::hosted`)
// when the loaded mod carries menus of its own (Quake III Arena's menu module). The menu starts
// them once its table and the game's files are set; while they run, every page the menu would
// open is theirs: they are told which (the main one, or the one over a level), handed the frame's
// keys, typed text and pointer, and draw themselves. The console lines they run go through the
// player's console, as typed; the sounds they start are played as the menu's own clicks. Once
// they say they closed, the menu is down. With none started the
// menu's own pages show, as without the hook.
//
// ge:summary The hooks of a game's own menu code run in place of the menu's pages
// ge:keywords menu hosted-menus mod-menu hooks start open update draw game-module take_sounds
// ge:skill ui
// ge:test tests/shooters_edge_q3_ui_host_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

struct HostedMenusStart {
  const ge::classic::content::SearchPath* files = nullptr;  // the game's, the mod's among them
  ge::console::Console* console = nullptr;                  // the player's
};

struct HostedMenus {
  // The menus the files' mod carries, started; null when it has none or they do not start (the
  // reason printed to the console).
  std::shared_ptr<void> (*start)(const HostedMenusStart& start);
  // A page opened: the one over a level when `in_level`, else the main one.
  void (*open)(void* menus, bool in_level);
  // A frame's input, `dt` seconds after the last; false once they closed themselves.
  bool (*update)(void* menus, const ge::ui::MenuInput& in, double dt);
  // The page up drawn over the window (`width` by `height` px), `t` seconds on the clock.
  void (*draw)(void* menus, ge::ui::DrawList& list, int width, int height, double t);
  // The sounds they started since the last call, by their names in the game's sound folder
  // (`misc/menu1.wav`), moved into `names`; each heard centred, as the menu's own clicks.
  void (*take_sounds)(void* menus, std::vector<std::string>& names);
};

}  // namespace shooters_edge::menu
