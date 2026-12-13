// The config pages: the files picked and ordered, the load page's rows, the typed name cleaned.
//
// ge:summary Config menu pages: the cfg list, its rows, exec and writeconfig, dimmed in a level
// ge:keywords cfg-files writeconfig exec saved-settings menu-pages cfg_choices
// ge:skill console ui
// ge:test tests/ui_menu_config_pages_test.cpp
#include "ui/menu_config_pages.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <utility>

#include "console/cvar.hpp"

namespace ge::ui {

namespace {

constexpr std::string_view kEnding = ".cfg";
constexpr std::string_view kFileHint = "Run the settings and keys in this file.";
constexpr std::string_view kDropped = "; \"\t\n";

bool has_cfg_ending(std::string_view name) {
  if (name.size() <= kEnding.size()) return false;
  return console::lower(name.substr(name.size() - kEnding.size())) == kEnding;
}

Item file_row(const std::string& name) {
  Item row;
  row.id = "cfg:" + name;
  row.text = name;
  row.hint = std::string(kFileHint);
  return row;
}

// Focus left on a row that is gone, or on one that cannot hold it, is dropped.
void settle_focus(Page& page) {
  const int n = static_cast<int>(page.items.size());
  if (page.focus < 0) return;
  if (page.focus >= n || !page.items[static_cast<size_t>(page.focus)].stop()) page.focus = -1;
}

// The text typed into a row, "" when the page or the row is missing.
std::string typed_text(Menu& menu, const std::string& page, const std::string& row) {
  const Page* p = menu.page(page);
  const Item* it = p == nullptr ? nullptr : p->find(row);
  return it == nullptr ? std::string() : it->entry;
}

}  // namespace

std::vector<std::string> cfg_choices(const std::vector<std::vector<std::string>>& folders,
                                     const std::vector<std::string>& content) {
  // Keyed by the folded name: the map sorts, and the first one met keeps the slot.
  std::map<std::string, std::string> by_folded;
  const auto offer = [&](const std::string& name) {
    if (has_cfg_ending(name)) by_folded.try_emplace(console::lower(name), name);
  };
  for (const auto& folder : folders) std::for_each(folder.begin(), folder.end(), offer);
  for (const std::string& name : content)
    if (name.find('/') == std::string::npos) offer(name);
  std::vector<std::string> out;
  out.reserve(by_folded.size());
  for (auto& slot : by_folded) out.push_back(std::move(slot.second));
  return out;
}

std::string cfg_typed_name(std::string_view typed) {
  std::string name(typed);
  std::erase_if(name, [](char c) { return kDropped.find(c) != std::string_view::npos; });
  if (has_cfg_ending(name)) name.erase(name.size() - kEnding.size());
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
  std::vector<Item> kept;
  std::copy_if(tail_.begin(), tail_.end(), std::back_inserter(kept),
               [&](const Item& it) { return files.empty() || it.id != empty_; });
  p->items.resize(files.size());
  std::transform(files.begin(), files.end(), p->items.begin(), file_row);
  p->items.insert(p->items.end(), kept.begin(), kept.end());
  settle_focus(*p);
}

void ConfigPages::guard(bool level_running) {
  if (!level_running) return;
  for (Page& page : menu_.pages())
    for (Item& it : page.items)
      if (it.opens == load_ || it.opens == save_) it.disabled = true;
}

void ConfigPages::save() {
  if (const std::string wanted = cfg_typed_name(typed_text(menu_, save_, name_)); !wanted.empty()) {
    menu_.close();
    con_.run("writeconfig " + wanted);
  }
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
