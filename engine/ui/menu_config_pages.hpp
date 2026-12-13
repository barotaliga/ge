// Two engine pages for configs: one lists the saved files and runs the chosen one, the other
// takes a typed name and writes the current settings under it. The game hands over its file
// names and page ids; docs/console.md § The config and controls pages.
//
// ge:summary Config menu pages: saved cfg files listed and run, a typed name written as one
// ge:keywords config_files clean_config_name writeconfig exec cfg-files menu-pages saved-settings
// ge:skill ui console
// ge:test tests/ui_menu_config_pages_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ui/menu.hpp"
#include "ui/menu_settings.hpp"

namespace ge::ui {

// Sorted, de-duplicated ".cfg" names (ending matched without case, a bare ".cfg" refused): the
// console folders first in their order, then content names with no '/'. Case-folded sort; a
// folder's name wins a tie with a content one.
std::vector<std::string> config_files(const std::vector<std::vector<std::string>>& folders,
                                      const std::vector<std::string>& content);

// What `writeconfig` gets from the typed text: no slashes or quotes, no ".cfg" at the end.
std::string clean_config_name(std::string_view typed);

class ConfigPages {
 public:
  // Both page ids are already in `menu`. Whatever the load page holds now stays under the file
  // rows; `empty_label` shows there alone when no file is found. `name_row` and `save_row` are
  // the save page's text field and its button.
  ConfigPages(Menu& menu, SettingsConsole& console, std::string load_page, std::string save_page,
              std::string empty_label, std::string name_row, std::string save_row);

  // Rebuild the file rows; a game calls it as the load page opens.
  void fill(const std::vector<std::string>& files);
  // Run after the rows' refresh: with a level up, the two entry rows are dimmed.
  void guard(bool level_running);
  // Reads this frame's events; true when either page used one.
  bool handle(const std::vector<MenuEvent>& events);

 private:
  void save();
  Menu& menu_;
  SettingsConsole& con_;
  std::string load_, save_, empty_, name_, save_row_;
  std::vector<Item> tail_;
};

}  // namespace ge::ui
