// A SEARCH OVER A WHOLE MENU: a few letters typed, the rows they find on every page, the best
// first. `search_menu` walks the pages from the root the way a player would (the rows that open a
// page and the `tab:<page>` rows), so a page nothing leads to is never found, and each result says
// the way there in the pages' titles. Advanced rows are found whatever the mode, and a dimmed row
// is found too: it says why it is dimmed where it stands. `Menu::show_row` opens a result.
//
// THE WORDS. Every word typed must be found in the row: at the start of a word of its name, in
// its other words (`Item::words`: the setting's name, the names other games gave it), in its
// values, in its page's title, or, from three letters on, inside one of them. Case, spaces and
// marks do not count ("antialias" finds Anti-Aliasing, "picmip" finds r_picmip). A row whose name
// starts with what was typed comes before one found in the middle of a word, that before one found
// only by its values, its line of help or its page; rows alike keep the menu's order.
//
// A game shows the results on a page of its own with `Page::searched` off, so results never find
// themselves.
//
// ge:summary Search over every page of a menu: typed words to rows, ranked, with the way there
// ge:keywords ui menu search find settings search_menu menu-hit filter rows path ranked type
// ge:skill ui
// ge:test tests/ui_menu_search_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "ui/menu.hpp"

namespace ge::ui {

struct MenuHit {
  std::string page, item;  // for `Menu::show_row`
  std::string path;        // the titles from the root's page to the row's, "Video > Effects"
};

// At most `most` results; none for text without a letter or a digit.
std::vector<MenuHit> search_menu(const Menu& menu, std::string_view text, size_t most = 50);

}  // namespace ge::ui
