// LOAD CONFIG AND SAVE CONFIG: two pages any game's menu may open, over the console's `exec` and
// `writeconfig`. A game lists the pages in its table and puts doors to them where it wants them
// (Quake III Arena's SETUP), and adds the pages' rows (`config_entries`) to its table.
//
// - LOAD CONFIG lists every `.cfg` the player could `exec` by name: the files in the console's
//   folders (where `cfg_save` and `writeconfig` write) and those at the top of the game's packs,
//   once each, in name order; "No Files Found." when there is none. ENTER on one runs it and goes
//   back a page.
// - SAVE CONFIG has a name typed on the page; ENTER on it, or SAVE, writes the binds and saved
//   settings to that file (`writeconfig`, which adds `.cfg`) and goes back a page. An empty name
//   writes nothing.
// - Neither is offered while a level is played (the doors are dimmed): a config run mid-match
//   would change the match's own settings under it.
//
// ge:summary LOAD CONFIG and SAVE CONFIG pages: the config files listed, run, or written by name
// ge:keywords load-config save-config loadconfig saveconfig exec writeconfig cfg config-file
// ge:keywords menu page shooters-edge
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

inline constexpr std::string_view kLoadConfigPage = "loadconfig";
inline constexpr std::string_view kSaveConfigPage = "saveconfig";

// Whether `page` is one of the two.
inline bool config_page(std::string_view page) {
  return page == kLoadConfigPage || page == kSaveConfigPage;
}

// The pages' rows for a game's table: LOAD CONFIG's line for no files and BACK (the files are put
// before BACK as the page opens), SAVE CONFIG's name typed, SAVE and BACK.
std::span<const Entry> config_entries();

// The configs `exec` could run by name: the `.cfg` files in `con`'s folders and at the top of
// `files` (null: none), each once whatever its case, in name order.
std::vector<std::string> config_files(const ge::console::Console& con,
                                      const ge::vfs::SearchPath* files);

// LOAD CONFIG's rows: one a file before its BACK, its id `cfg:<name>`; with none, its
// "No Files Found." line shown in their place.
void fill_load_config(ge::ui::Page& page, std::span<const std::string> names);

// One menu event on either page: true when it was theirs (a config run or written, the page left).
bool config_event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, ge::console::Console& con);

}  // namespace shooters_edge::menu
