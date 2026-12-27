// LOAD CONFIG and SAVE CONFIG (config_pages.hpp).
//
// ge:summary LOAD CONFIG and SAVE CONFIG: the config files found, one a row, run or written
// ge:keywords load-config save-config exec writeconfig cfg
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/config_pages.hpp"

#include <filesystem>
#include <system_error>
#include <utility>

#include "ui/menu_config_pages.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::ItemKind;

constexpr Entry kConfigEntries[] = {
    {.page = kLoadConfigPage, .id = "none", .text = "No Files Found.", .kind = ItemKind::label},
    {.page = kLoadConfigPage, .id = "back", .text = "BACK", .kind = ItemKind::back},
    {.page = kSaveConfigPage,
     .id = "file",
     .text = "Enter filename:",
     .kind = ItemKind::text,
     .hint = "The name of the file your keys and settings are written to."},
    {.page = kSaveConfigPage,
     .id = "save",
     .text = "SAVE",
     .hint = "Write your keys and settings to that file."},
    {.page = kSaveConfigPage, .id = "back", .text = "BACK", .kind = ItemKind::back},
};

constexpr std::string_view kRowPrefix = "cfg:";

}  // namespace

std::span<const Entry> config_entries() { return kConfigEntries; }

std::vector<std::string> config_files(const ge::console::Console& con,
                                      const ge::vfs::SearchPath* files) {
  std::vector<std::vector<std::string>> folders;
  for (const std::filesystem::path& dir : con.search_path()) {
    std::vector<std::string>& in = folders.emplace_back();
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
      if (it->is_regular_file(ec)) in.push_back(it->path().filename().string());
  }
  std::vector<std::string> packed;
  if (files != nullptr)
    for (const ge::vfs::Listed& f : ge::vfs::list(*files)) packed.emplace_back(f.name);
  return ge::ui::cfg_choices(folders, packed);
}

void fill_load_config(ge::ui::Page& page, std::span<const std::string> names) {
  std::vector<ge::ui::Item> kept, rows;
  ge::ui::Item none{.id = "none", .text = "No Files Found.", .kind = ge::ui::ItemKind::label};
  for (ge::ui::Item& it : page.items) {
    if (it.id.starts_with(kRowPrefix)) continue;
    if (it.id == "none") {
      none = std::move(it);
      continue;
    }
    kept.push_back(std::move(it));
  }
  for (const std::string& name : names) {
    ge::ui::Item row{.id = std::string(kRowPrefix) + name, .text = name};
    row.hint = "Run the settings and keys in this file.";
    rows.push_back(std::move(row));
  }
  if (rows.empty()) rows.push_back(std::move(none));
  // The files go first, the page's own rows (BACK) after them.
  rows.insert(rows.end(), std::make_move_iterator(kept.begin()),
              std::make_move_iterator(kept.end()));
  page.items = std::move(rows);
  if (page.focus >= static_cast<int>(page.items.size()) ||
      (page.focus >= 0 && !page.items[static_cast<size_t>(page.focus)].stop()))
    page.focus = -1;  // the menu moves it to the first stop
}

bool config_event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, ge::console::Console& con) {
  if (e.kind != ge::ui::EventKind::activated || !config_page(e.page)) return false;
  if (e.page == kLoadConfigPage) {
    if (!e.item.starts_with(kRowPrefix)) return false;
    con.execute("exec " + e.item.substr(kRowPrefix.size()));
    menu.close();
    return true;
  }
  if (e.item != "file" && e.item != "save") return false;
  const ge::ui::Page* page = menu.page(kSaveConfigPage);
  const ge::ui::Item* field = page != nullptr ? page->find("file") : nullptr;
  const std::string name = field != nullptr ? ge::ui::cfg_typed_name(field->entry) : std::string();
  if (name.empty()) return true;  // nothing typed: the page stays
  con.execute("writeconfig " + name);
  menu.close();
  return true;
}

}  // namespace shooters_edge::menu
