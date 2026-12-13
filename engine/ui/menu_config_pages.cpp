// The config pages: the files picked and ordered, the load page's rows, the typed name cleaned.
//
// ge:summary Config menu pages: the cfg list, its rows, exec and writeconfig, dimmed in a level
// ge:keywords cfg-files writeconfig exec saved-settings menu-pages config_files
// ge:skill ui console
// ge:test tests/ui_menu_config_pages_test.cpp
#include "ui/menu_config_pages.hpp"

#include <algorithm>
#include <utility>

#include "console/cvar.hpp"

namespace ge::ui {

namespace {

constexpr std::string_view kEnding = ".cfg";
constexpr std::string_view kFileHint = "Run the settings and keys in this file.";

bool ends_cfg(std::string_view name) {
  return name.size() > kEnding.size() &&
         console::lower(name.substr(name.size() - kEnding.size())) == kEnding;
}

}  // namespace

std::vector<std::string> config_files(const std::vector<std::vector<std::string>>& folders,
                                      const std::vector<std::string>& content) {
  std::vector<std::string> found;
  for (const auto& folder : folders)
    std::copy_if(folder.begin(), folder.end(), std::back_inserter(found), ends_cfg);
  for (const std::string& name : content)
    if (ends_cfg(name) && name.find('/') == std::string::npos) found.push_back(name);
  std::stable_sort(found.begin(), found.end(), [](const std::string& a, const std::string& b) {
    return console::lower(a) < console::lower(b);
  });
  const auto twin = [](const std::string& a, const std::string& b) {
    return console::lower(a) == console::lower(b);
  };
  found.erase(std::unique(found.begin(), found.end(), twin), found.end());
  return found;
}

std::string clean_config_name(std::string_view typed) {
  std::string name;
  for (const char c : typed)
    if (c != ';' && c != '"' && c != ' ' && c != '\n' && c != '\t') name += c;
  if (ends_cfg(name)) name.resize(name.size() - kEnding.size());
  return name;
}

ConfigPages::ConfigPages(Menu& menu, SettingsConsole& console, std::string load_page,
                         std::string save_page, std::string empty_label, std::string name_row,
                         std::string save_row)
    : menu_(menu),
      con_(console),
      load_(std::move(load_page)),
      save_(std::move(save_page)),
      empty_(std::move(empty_label)),
      name_(std::move(name_row)),
      save_row_(std::move(save_row)) {
  if (const Page* p = menu_.page(load_)) tail_ = p->items;
}

void ConfigPages::fill(const std::vector<std::string>& files) {
  Page* p = menu_.page(load_);
  if (!p) return;
  std::vector<Item> rows;
  rows.reserve(files.size() + tail_.size());
  for (const std::string& f : files) {
    Item& it = rows.emplace_back();
    it.id = "cfg:" + f;
    it.text = f;
    it.hint = std::string(kFileHint);
  }
  for (const Item& own : tail_)
    if (own.id != empty_ || files.empty()) rows.push_back(own);
  p->items = std::move(rows);
  const bool off = p->focus >= static_cast<int>(p->items.size()) ||
                   (p->focus >= 0 && !p->items[static_cast<size_t>(p->focus)].stop());
  if (off) p->focus = -1;
}

void ConfigPages::guard(bool level_running) {
  if (!level_running) return;
  for (Page& page : menu_.pages())
    for (Item& it : page.items)
      if (it.opens == load_ || it.opens == save_) it.disabled = true;
}

void ConfigPages::save() {
  const Page* p = menu_.page(save_);
  const Item* typed = p ? p->find(name_) : nullptr;
  if (!typed) return;
  const std::string name = clean_config_name(typed->entry);
  if (name.empty()) return;
  con_.run("writeconfig " + name);
  menu_.close();
}

bool ConfigPages::handle(const std::vector<MenuEvent>& events) {
  bool mine = false;
  for (const MenuEvent& e : events) {
    if (e.kind != EventKind::activated) continue;
    if (e.page == load_ && e.item.starts_with("cfg:")) {
      con_.run("exec " + e.item.substr(4));
      menu_.close();
      mine = true;
    } else if (e.page == save_ && (e.item == name_ || e.item == save_row_)) {
      save();
      mine = true;
    }
  }
  return mine;
}

}  // namespace ge::ui
