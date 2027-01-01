// The microphone's rows (ui/mic_rows.hpp).
//
// ge:summary The microphone rows filled from the desk, their events, and the meter drawn
// ge:keywords mic-rows microphone-choice hear-yourself level-meter draw_mic_meter
// ge:skill ui audio
// ge:test tests/ui_mic_rows_test.cpp
#include "ui/mic_rows.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "ui/draw.hpp"

namespace ge::ui {

MicRows::MicRows(Menu& menu, MicDesk& desk, MicWords words)
    : menu_(menu), desk_(desk), words_(std::move(words)) {}

bool MicRows::add(std::string_view page, std::string_view after, std::string_view sensitivity) {
  Page* p = menu_.page(page);
  if (p == nullptr) return false;
  auto at = p->items.end();
  if (!after.empty()) {
    const Item* row = p->find(after);
    if (row == nullptr) return false;
    at = p->items.begin() + (row - p->items.data()) + 1;
  }
  page_ = page;
  sensitivity_ = sensitivity;
  Item device, test, says;
  device.id = kDevice;
  device.text = words_.device;
  device.kind = ItemKind::choice;
  device.words = "voice_device mic input";
  test.id = kTest;
  test.text = words_.test;
  test.kind = ItemKind::toggle;
  test.hint = words_.hint;
  test.words = "voice_test mic test loopback";
  says.id = kSays;
  says.kind = ItemKind::label;
  std::vector<Item> rows{std::move(device), std::move(test), std::move(says)};
  p->items.insert(at, std::make_move_iterator(rows.begin()), std::make_move_iterator(rows.end()));
  for (const std::string_view id : {kTest, std::string_view(sensitivity_)}) {
    Item* row = p->find(id);
    if (row == nullptr) continue;
    row->paints_aspect = 12;
    row->paints = [this](DrawList& dl, const Rect& place, float opacity) {
      if (desk_.testing()) draw_mic_meter(dl, place, desk_.meter(), opacity);
    };
  }
  refresh();
  return true;
}

void MicRows::refresh() {
  Page* page = menu_.page(page_);
  if (page == nullptr) return;
  if (Item* row = page->find(kDevice)) {
    const std::string chosen = desk_.device();
    std::vector<std::string> shown{words_.usual};
    listed_ = {""};
    for (const std::string& d : desk_.devices()) {
      shown.push_back(d);
      listed_.push_back(d);
    }
    auto at = std::find(listed_.begin(), listed_.end(), chosen);
    if (at == listed_.end()) {  // pulled out: still the choice, for when it is back
      shown.push_back(chosen + words_.gone);
      listed_.push_back(chosen);
      at = listed_.end() - 1;
    }
    row->choice = static_cast<int>(at - listed_.begin());
    row->choices = std::move(shown);
    row->changed = !chosen.empty();
  }
  if (Item* row = page->find(kTest)) row->on = desk_.testing();
  if (Item* row = page->find(kSays)) row->text = desk_.words();
}

void MicRows::handle(const std::vector<MenuEvent>& events) {
  for (const MenuEvent& e : events) {
    if (e.kind == EventKind::closed && e.page == page_) desk_.test(false);
    if (e.kind == EventKind::opened && e.page != page_) desk_.test(false);
    if (e.kind != EventKind::changed || e.page != page_) continue;
    const Page* page = menu_.page(page_);
    const Item* row = page != nullptr ? page->find(e.item) : nullptr;
    if (row == nullptr) continue;
    if (e.item == kTest) desk_.test(row->on);
    if (e.item == kDevice && row->choice >= 0 && row->choice < static_cast<int>(listed_.size()))
      desk_.choose(listed_[static_cast<size_t>(row->choice)]);
  }
}

void draw_mic_meter(DrawList& dl, const Rect& place, const MicMeter& m, float opacity) {
  const auto across = [&](float db) { return std::clamp((db + 60) / 60, 0.0f, 1.0f) * place.w; };
  const float round = place.h * 0.2f;
  dl.rect(place, {0.05f, 0.06f, 0.08f, 0.75f * opacity}, round);
  const float level = across(m.level_db);
  if (level > 1) {
    const Color lit =
        m.open ? Color{0.35f, 0.85f, 0.45f, opacity} : Color{0.55f, 0.58f, 0.62f, opacity};
    dl.rect({place.x, place.y, level, place.h}, lit, round);
  }
  if (m.opens_db > -60)
    dl.rect({place.x + across(m.opens_db) - 1, place.y, 2, place.h}, {1, 1, 1, 0.9f * opacity});
}

}  // namespace ge::ui
