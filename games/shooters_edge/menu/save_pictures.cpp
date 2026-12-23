// The pictures beside the saves (save_pictures.hpp).
//
// ge:summary A save's picture out of the save, else by the names its game gives, read once and kept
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
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/save_picture.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::string_view kSwitch = "scr_savepictures";

}  // namespace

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

const ge::ui::Image* SavePictures::own(const std::string& slot,
                                       const ge::classic::content::SearchPath& files) {
  std::string stamp = ge::classic::content::save_stamp(files, slot);
  if (stamp.empty()) return nullptr;
  Own& kept = own_[slot];
  if (kept.stamp == stamp) return kept.image.get();
  kept = {.stamp = std::move(stamp), .image = nullptr};
  if (ge::assets::Image file; ge::classic::content::read_save_picture(files, slot, file)) {
    kept.image = std::make_unique<ge::ui::Image>();
    kept.image->width = file.width;
    kept.image->height = file.height;
    kept.image->rgba = std::move(file.rgba);
  }
  return kept.image.get();
}

void add_save_pictures_cvar(ge::console::Cvars& cvars) {
  ge::classic::classic_mode(
      cvars.add({.name = std::string(kSwitch),
                 .fallback = "0",
                 .flags = ge::console::kArchive,
                 .help = "Whether every save keeps a picture of what you saw when you made it, "
                         "shown beside it on the LOAD and SAVE pages. A save made while this is "
                         "off has none.",
                 .kind = ge::console::CvarKind::boolean,
                 .values = "0: the pages as the game made them (the default); 1: with pictures",
                 .related = "menu_load menu_save"}));
}

bool save_pictures_on(const MenuTable& table, const ge::console::Console* console) {
  if (game_table(table).save_pictures != nullptr) return true;
  const ge::console::Cvar* c = console != nullptr ? console->cvars().find(kSwitch) : nullptr;
  return c != nullptr && c->value != "0";
}

void SavePictures::dress(ge::ui::Menu& menu, const Host& host,
                         const ge::classic::content::SearchPath* files) {
  const MenuTable& table = table_of(host);
  const auto names_of = game_table(table).save_pictures;
  if (files == nullptr) return;
  const bool on = save_pictures_on(table, host.console);
  const std::vector<std::string> slots = slot_names(table);
  for (const std::string_view id : {"load", "save"}) {
    ge::ui::Page* page = menu.page(id);
    if (page == nullptr) continue;
    for (ge::ui::Item& it : page->items) {
      const size_t i = static_cast<size_t>(std::ranges::find(slots, it.id) - slots.begin());
      if (i >= slots.size()) continue;  // BACK, a gap
      it.picture = nullptr;
      if (!on || i >= host.saves.size() || host.saves[i].empty()) continue;
      it.picture = own(it.id, *files);
      if (it.picture != nullptr || names_of == nullptr) continue;
      for (const std::string& name : names_of(it.id, host.saves[i])) {
        it.picture = picture(name, *files);
        if (it.picture != nullptr) break;
      }
    }
  }
}

ge::ui::Rect save_picture_box(const std::vector<ge::ui::Rect>& rows, const ge::ui::Image& image,
                              int width, int height) {
  const auto w = static_cast<float>(width), h = static_cast<float>(height);
  float top = h, right = 0, foot = 0;
  for (const ge::ui::Rect& r : rows) {
    if (r.w <= 0 || r.h <= 0) continue;
    top = std::min(top, r.y), right = std::max(right, r.right()), foot = std::max(foot, r.bottom());
  }
  if (image.empty() || foot <= 0 || width <= 0 || height <= 0) return {};
  const float gap = h / 50;
  const auto fit = [&](const ge::ui::Rect& room) {
    const float k = std::min(room.w / static_cast<float>(image.width),
                             room.h / static_cast<float>(image.height));
    const float pw = std::max(k, 0.0f) * static_cast<float>(image.width);
    return ge::ui::Rect{room.x + (room.w - pw) / 2, room.y, pw,
                        std::max(k, 0.0f) * static_cast<float>(image.height)};
  };
  const ge::ui::Rect under = fit({gap, foot + gap, w - 2 * gap, h - foot - 2 * gap});
  const ge::ui::Rect beside = fit({right + gap, top, w - right - 2 * gap, h - top - gap});
  const ge::ui::Rect& best = under.w >= beside.w ? under : beside;
  return best.w >= w / 10 ? best : ge::ui::Rect{};
}

}  // namespace shooters_edge::menu
