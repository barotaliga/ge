// THE PICTURES BESIDE THE SAVES on LOAD and SAVE, in every game: the picture of its moment the save
// itself holds (classic/content/save_picture.hpp), else the first of the files the game's table
// names (`MenuTable::save_pictures`) that its files hold; the save's row carries it
// (`ge::ui::Item::picture`). The modern look shows the focused row's picture large beside the
// column; a game's own look (own_look.hpp) reads it off the focused item and draws it where its
// page has the place. The classic set's pages (Quake's, Quake II's) had no such picture: outside
// classic mode (`vid_classic` 0) it stands in the room they leave (`save_picture_box`); in it they
// are as they were. An empty slot has none, nor has a classic text save.
//
// ge:summary A save's picture on LOAD and SAVE: its own, else a file its game names, on its row
// ge:keywords menu save-picture save_pictures load-page save-page level-picture preview fallback
// ge:keywords save_picture_box save-moment own-picture
// ge:skill ui
// ge:test tests/shooters_edge_menu_slots_test.cpp
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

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
  void clear() { read_.clear(), own_.clear(); }

 private:
  // The picture the save `slot` holds, read again when the save was written again; null: none.
  const ge::ui::Image* own(const std::string& slot, const ge::classic::content::SearchPath& files);
  const ge::ui::Image* picture(const std::string& name,
                               const ge::classic::content::SearchPath& files);

  // By name, as read once; null: the files hold none by it. A picture keeps its address, which
  // the rows and the GPU pass hold it by.
  std::map<std::string, std::unique_ptr<ge::ui::Image>, std::less<>> read_;
  struct Own {
    std::string stamp;  // of the save it was read from (save_stamp)
    std::unique_ptr<ge::ui::Image> image;
  };
  std::map<std::string, Own, std::less<>> own_;  // by slot
};

// Where a page of the classic set, its rows drawn at `rows` (an empty box: not drawn) on a
// `width` x `height` window, has room for `image` in its own shape: under the rows or right of
// them, whichever shows it larger; empty when neither is a tenth of the window wide.
ge::ui::Rect save_picture_box(const std::vector<ge::ui::Rect>& rows, const ge::ui::Image& image,
                              int width, int height);

}  // namespace shooters_edge::menu
