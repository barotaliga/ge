// The pictures beside the saves (save_pictures.hpp).
//
// ge:summary A save's picture found by the names its game gives, read once and kept
// ge:keywords menu save-picture load-page read cache
// ge:skill ui
// ge:test tests/shooters_edge_menu_slots_test.cpp
#include "shooters_edge/menu/save_pictures.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::menu {

const ge::ui::Image* SavePictures::picture(const std::string& name,
                                           const ge::classic::content::SearchPath& files) {
  const auto known = read_.find(name);
  if (known != read_.end()) return known->second.get();
  std::unique_ptr<ge::ui::Image> made;
  if (std::optional<ge::assets::Image> file = ge::classic::content::open_picture(files, name)) {
    made = std::make_unique<ge::ui::Image>();
    made->width = file->width;
    made->height = file->height;
    made->rgba = std::move(file->rgba);
  }
  return read_.emplace(name, std::move(made)).first->second.get();
}

void SavePictures::dress(ge::ui::Menu& menu, const Host& host,
                         const ge::classic::content::SearchPath* files) {
  const MenuTable& table = table_of(host);
  const auto names_of = game_table(table).save_pictures;
  if (names_of == nullptr || files == nullptr) return;
  const std::vector<std::string> slots = slot_names(table);
  for (const std::string_view id : {"load", "save"}) {
    ge::ui::Page* page = menu.page(id);
    if (page == nullptr) continue;
    for (ge::ui::Item& it : page->items) {
      const size_t i = static_cast<size_t>(std::ranges::find(slots, it.id) - slots.begin());
      if (i >= slots.size()) continue;  // BACK, a gap
      it.picture = nullptr;
      if (i >= host.saves.size() || host.saves[i].empty()) continue;
      for (const std::string& name : names_of(it.id, host.saves[i])) {
        it.picture = picture(name, *files);
        if (it.picture != nullptr) break;
      }
    }
  }
}

}  // namespace shooters_edge::menu
