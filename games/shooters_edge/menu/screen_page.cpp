// The modern menu's screen rows (screen_page.hpp).
//
// ge:summary The screen rows put on the video page under its doors, with hints and old names
// ge:keywords screen-page build refresh handle old-names hints
// ge:skill ui platform
// ge:test tests/shooters_edge_menu_screen_test.cpp
#include "shooters_edge/menu/screen_page.hpp"

#include <string>
#include <string_view>

#include "shooters_edge/menu/main_menu_internal.hpp"
#include "shooters_edge/menu/modern/old_names.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::ScreenRows;

constexpr std::string_view kVideoPage = "video", kAfter = "effects";

struct RowWords {
  std::string_view row, hint, setting;  // the setting whose old names find the row
};
constexpr RowWords kWords[] = {
    {ScreenRows::kCover, "A window, a window over the whole screen, or a mode of the screen.",
     "vid_fullscreen"},
    {ScreenRows::kDisplay, "The screen the game is on.", "vid_display"},
    {ScreenRows::kAspect, "The picture's shape; the resolutions below are the ones of it.", ""},
    {ScreenRows::kSize, "How many pixels wide and high. Only what your screen can show.",
     "vid_resolution"},
    {ScreenRows::kRate, "How many pictures a second the screen shows.", "vid_refresh"},
    {ScreenRows::kApply, "Shows your choice, and asks whether to keep it.", ""},
};

}  // namespace

void ScreenPage::build(ge::ui::Menu& menu, bool shown) {
  rows_.reset();
  if (desk_ == nullptr || !shown || menu.page(kVideoPage) == nullptr) return;
  ge::ui::ScreenWords words;
  words.keep_title = "Keep this screen?";  // a game's own title letters are wide
  rows_.emplace(menu, *desk_, words);
  rows_->add(kVideoPage, kAfter);
  ge::ui::Page& page = *menu.page(kVideoPage);
  for (const RowWords& w : kWords) {
    ge::ui::Item* row = page.find(w.row);
    if (row == nullptr) continue;
    row->hint = w.hint;
    std::string_view names = modern::old_names(w.setting);
    while (!names.empty()) {
      const size_t end = std::min(names.find(' '), names.size());
      detail::main_menu::add_word(row->words, names.substr(0, end));
      names.remove_prefix(std::min(end + 1, names.size()));
    }
  }
}

void ScreenPage::refresh() {
  if (rows_) rows_->refresh();
}

void ScreenPage::handle(const std::vector<ge::ui::MenuEvent>& events) {
  if (rows_) rows_->handle(events);
}

bool ScreenPage::owns(const ge::ui::MenuEvent& e) const {
  return rows_ && (e.page == ScreenRows::kKeepPage || e.item.starts_with("screen_"));
}

}  // namespace shooters_edge::menu
