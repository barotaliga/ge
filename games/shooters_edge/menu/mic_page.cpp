// The modern menu's microphone rows (mic_page.hpp).
//
// ge:summary The microphone rows put on the audio page, their words as the hint, the meter placed
// ge:keywords mic-page build refresh handle mic_meter_place hint old-names
// ge:skill ui audio
// ge:test tests/shooters_edge_menu_mic_test.cpp
#include "shooters_edge/menu/mic_page.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>

#include "shooters_edge/menu/main_menu_internal.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::MicRows;

constexpr std::string_view kAudioPage = "audio", kAfter = "voice_mode";
constexpr std::string_view kDeviceHint = "The microphone your voice is taken from.";
constexpr std::string_view kTestHint =
    "Hear your own voice as the others do. Nobody else hears it.";

}  // namespace

void MicPage::build(ge::ui::Menu& menu, bool shown) {
  rows_.reset();
  ge::ui::Page* page = menu.page(kAudioPage);
  if (desk_ == nullptr || !shown || page == nullptr || page->find(kAfter) == nullptr) return;
  rows_.emplace(menu, *desk_);
  rows_->add(kAudioPage, kAfter);
  // What is wrong is the test's hint: a line of its own would be an empty row most of the time.
  std::erase_if(page->items, [](const ge::ui::Item& it) { return it.id == MicRows::kSays; });
  if (ge::ui::Item* row = page->find(MicRows::kDevice)) {
    row->hint = kDeviceHint;
    detail::main_menu::add_word(row->words, "microphone");
  }
  if (ge::ui::Item* row = page->find(MicRows::kTest))
    detail::main_menu::add_word(row->words, "microphone");
  refresh(menu);
}

void MicPage::refresh(ge::ui::Menu& menu) {
  if (!rows_) return;
  rows_->refresh();
  ge::ui::Page* page = menu.page(kAudioPage);
  ge::ui::Item* row = page != nullptr ? page->find(MicRows::kTest) : nullptr;
  if (row == nullptr) return;
  const std::string wrong = desk_->words();
  row->hint = wrong.empty() ? std::string(kTestHint) : wrong;
}

void MicPage::handle(const std::vector<ge::ui::MenuEvent>& events) {
  if (rows_) rows_->handle(events);
}

void MicPage::leave(const ge::ui::Menu& menu) {
  if (rows_ && menu.top().id == kAudioPage) desk_->test(false);
}

bool MicPage::owns(const ge::ui::MenuEvent& e) const {
  return rows_ && (e.item == MicRows::kDevice || e.item == MicRows::kTest);
}

ge::ui::Rect mic_meter_place(const ge::ui::Rect& box, int width, int height) {
  const auto w = static_cast<float>(width), h = static_cast<float>(height);
  if (box.w <= 0 || box.h <= 0) return {};
  const float tall = std::max(4.0f, std::round(box.h * 0.45f));
  const float wide = std::round(std::min(0.18f * w, 0.28f * h));
  const float edge = std::round(h / 30), y = std::round(box.y + (box.h - tall) / 2);
  // After a row no wider than its words; in the right end of one as wide as the page.
  if (const float after = std::round(box.right() + box.h); after + wide <= w - edge)
    return {after, y, wide, tall};
  return {std::round(std::min(box.right(), w - edge) - wide), y, wide, tall};
}

void MicPage::draw(ge::ui::DrawList& list, const ge::ui::Menu& menu,
                   const std::vector<ge::ui::Rect>& rows, int width, int height) const {
  if (!rows_ || !desk_->testing() || menu.top().id != kAudioPage) return;
  const std::vector<ge::ui::Item>& items = menu.top().items;
  for (size_t i = 0; i < items.size() && i < rows.size(); i++) {
    if (items[i].id != MicRows::kTest) continue;
    const ge::ui::Rect place = mic_meter_place(rows[i], width, height);
    if (place.w <= 0) continue;
    const float edge = std::max(1.0f, std::round(place.h / 8));  // seen over a dark level too
    list.rect({place.x - edge, place.y - edge, place.w + 2 * edge, place.h + 2 * edge},
              {0.75f, 0.75f, 0.75f, 0.6f}, place.h * 0.3f);
    list.rect(place, {0.05f, 0.06f, 0.08f, 1}, place.h * 0.2f);
    ge::ui::draw_mic_meter(list, place, desk_->meter(), 1);
  }
}

}  // namespace shooters_edge::menu
