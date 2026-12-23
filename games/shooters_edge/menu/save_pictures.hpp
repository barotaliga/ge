// THE PICTURES BESIDE THE SAVES on LOAD and SAVE: a game's table names the files a save's picture
// may be in (`MenuTable::save_pictures`), the first its files hold is read once, and the save's row
// carries it (`ge::ui::Item::picture`). The modern look shows the focused row's picture large
// beside the column; a game's own look (own_look.hpp) reads it off the focused item and draws it
// where its page has the place. An empty slot has none.
//
// ge:summary A save's picture on LOAD and SAVE: the first file its game names, on the save's row
// ge:keywords menu save-picture save_pictures load-page save-page level-picture preview fallback
// ge:skill ui
// ge:test tests/shooters_edge_menu_slots_test.cpp
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/image.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

class SavePictures {
 public:
  // Every save row of `menu`'s LOAD and SAVE given its picture, or none.
  void dress(ge::ui::Menu& menu, const Host& host, const ge::classic::content::SearchPath* files);
  // Every picture let go (another game's files); the menu's rows must be built again.
  void clear() { read_.clear(); }

 private:
  const ge::ui::Image* picture(const std::string& name,
                               const ge::classic::content::SearchPath& files);

  // By name, as read once; null: the files hold none by it. A picture keeps its address, which
  // the rows and the GPU pass hold it by.
  std::map<std::string, std::unique_ptr<ge::ui::Image>, std::less<>> read_;
};

}  // namespace shooters_edge::menu
