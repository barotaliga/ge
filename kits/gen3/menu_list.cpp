// A stage's lists and sliders: rows chosen and scrolled by click, key and the bar, a mouse button
// held on an arrow or a thumb, and a slider's value under the pointer.
//
// ge:summary Menu lists and sliders: rows, scroll bar parts, held arrows, dragged thumbs, values
// ge:keywords menu-list listbox feeder scrollbar thumb page-up doubleclick notselectable slider
// ge:keywords autoscroll drag
// ge:skill gen3 ui input
// ge:test tests/gen3_menu_stage_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "gen3/keys.hpp"
#include "gen3/menu_stage.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

constexpr int32_t kDoubleClickMs = 300;
constexpr int32_t kFirstRepeatMs = 500, kFasterEveryMs = 150, kFasterByMs = 40, kFastestMs = 20;
constexpr float kThumbHalfW = 6, kThumbUp = 2, kThumbH = 20;
constexpr float kRowPad = 2;  // above a list's first row and below its last

// A list along the way its rows run.
struct Along {
  float at = 0, run = 0, step = 0;  // its start, its length, a row's
  float beside = 0;                 // how far the pointer is from the edge the bar lies on
  float pointer = 0;                // from the start
};
Along along(const MenuItem& i, const MenuRect& r, float x, float y) {
  if (i.sideways) return {r.x, r.w, i.element_w, r.y + r.h - y, x - r.x};
  return {r.y, r.h, i.element_h, r.x + r.w - x, y - r.y};
}
// The thumb's way past the first arrow, the thumb's own length taken off.
float thumb_way(const Along& a) { return a.run - 3 * kMenuScrollSize - 2; }

}  // namespace

int32_t MenuStage::rows(const MenuItem& i) const {
  return frame_.rows ? frame_.rows(i.special) : 0;
}

int32_t MenuStage::rows_seen(MenuSpot s) {
  const Along a = along(item_of(s), rect_of(s), x_, y_);
  return a.step > 0 ? std::max(static_cast<int32_t>(a.run / a.step), 1) : 1;
}

// The first row shown when the list is at its end.
int32_t MenuStage::last_first(MenuSpot s) {
  const Along a = along(item_of(s), rect_of(s), x_, y_);
  const float seen = a.step > 0 ? a.run / a.step : 0;
  return std::max(static_cast<int32_t>(static_cast<float>(rows(item_of(s))) - seen + 1), 0);
}

MenuStage::Part MenuStage::part_at(MenuSpot s) {
  constexpr float kS = kMenuScrollSize;
  const Along a = along(item_of(s), rect_of(s), x_, y_);
  if (a.beside <= 0 || a.beside >= kS || a.pointer <= 0 || a.pointer >= a.run) return Part::none;
  if (a.pointer < kS) return Part::back;
  if (a.pointer > a.run - kS) return Part::on;
  const int32_t most = last_first(s);
  float thumb = 1 + kS;
  if (most > 0) {
    const float share = static_cast<float>(place_of(s).first_row) / static_cast<float>(most);
    thumb += std::floor(share * thumb_way(a));
  }
  if (a.pointer <= thumb) return Part::page_back;
  return a.pointer < thumb + kS ? Part::thumb : Part::page_on;
}

// The row under the pointer, -1 when there is none.
int32_t MenuStage::row_at(MenuSpot s) {
  const MenuItem& i = item_of(s);
  const Along a = along(i, rect_of(s), x_, y_);
  if (i.sideways && !i.pictures) return -1;
  const float from = i.sideways ? 0 : kRowPad;
  if (a.beside <= kMenuScrollSize || a.step <= 0 || a.pointer <= 0 || a.pointer >= a.run - kRowPad)
    return -1;
  const auto down = static_cast<int32_t>(std::max(a.pointer - from, 0.0F) / a.step);
  const int32_t drawn = std::max(static_cast<int32_t>((a.run - kRowPad) / a.step), 1);
  const int32_t row = place_of(s).first_row + down;
  return down < drawn && row < rows(i) ? row : -1;
}

void MenuStage::scroll_to(MenuSpot s, int32_t first) {
  place_of(s).first_row = std::clamp(first, 0, last_first(s));
}

// Chooses a row (the nearest there is) and brings it into view.
void MenuStage::go_to_row(MenuSpot s, int32_t row) {
  const int32_t count = rows(item_of(s));
  if (count <= 0) return;
  MenuPlace& at = place_of(s);
  const int32_t now = std::clamp(row, 0, count - 1);
  at.first_row = std::clamp(at.first_row, std::max(now - rows_seen(s) + 1, 0), now);
  at.chosen_row = run_of(s).row = now;
  if (host_.chosen) host_.chosen(item_of(s).special, now);
}

bool MenuStage::list_key(MenuSpot s, int32_t key) {
  const MenuItem& i = item_of(s);
  int32_t by = 0;
  if (key == kKeyyMouse1 || key == kKeyyMouse2) {
    list_click(s);
    return true;
  }
  if (key == kKeyyHome || key == kKeyyEnd) {
    scroll_to(s, key == kKeyyHome ? 0 : last_first(s));
    return true;
  }
  if (key == (i.sideways ? kKeyyLeft : kKeyyUp))
    by = -1;
  else if (key == (i.sideways ? kKeyyRight : kKeyyDown))
    by = 1;
  else if (key == kKeyyPageUp || key == kKeyyPageDown)
    by = key == kKeyyPageUp ? -rows_seen(s) : rows_seen(s);
  if (by == 0) return false;
  if (i.not_selectable)
    scroll_to(s, place_of(s).first_row + by);
  else
    go_to_row(s, run_of(s).row + by);
  return true;
}

void MenuStage::list_click(MenuSpot s) {
  MenuPlace& at = place_of(s);
  switch (part_at(s)) {
    case Part::back:
      return scroll_to(s, at.first_row - 1);
    case Part::on:
      return scroll_to(s, at.first_row + 1);
    case Part::page_back:
      return scroll_to(s, at.first_row - rows_seen(s));
    case Part::page_on:
      return scroll_to(s, at.first_row + rows_seen(s));
    case Part::thumb:
      return;
    case Part::none:
      break;
  }
  const int32_t row = row_at(s);
  if (row < 0) return;
  run_of(s).row = row;
  if (row != at.chosen_row) {
    at.chosen_row = row;
    if (host_.chosen) host_.chosen(item_of(s).special, row);
  }
  const bool twice = frame_.time_ms < second_click_ms_;
  second_click_ms_ = frame_.time_ms + kDoubleClickMs;
  if (twice) run(item_of(s).double_click, s);
}

bool MenuStage::slider_click(MenuSpot s) {
  const float left = slider_left(menu_of(s), item_of(s), frame_);
  if (item_of(s).setting.empty() || !under(s)) return false;
  if (x_ <= left - kThumbHalfW || x_ >= left + kMenuSliderWidth) return false;
  slide(s);
  return true;
}

// The slider's setting put where the pointer is along the bar.
void MenuStage::slide(MenuSpot s) {
  const MenuItem& i = item_of(s);
  const float left = slider_left(menu_of(s), i, frame_);
  const float share = std::clamp((x_ - left) / kMenuSliderWidth, 0.0F, 1.0F);
  char text[64];
  std::snprintf(text, sizeof text, "%f", static_cast<double>(i.least + share * (i.most - i.least)));
  set_value(i.setting, text);
}

// A button pressed on something that goes on while it is held.
void MenuStage::grab(MenuSpot s) {
  const MenuItem& i = item_of(s);
  Part part = Part::none;
  if (i.type == kMenuList) {
    part = part_at(s);
    if (part == Part::page_back || part == Part::page_on) return;
  } else if (i.type == kMenuSlider && i.most > i.least) {
    const float now = std::clamp(read_float(value_of(i.setting)), i.least, i.most);
    const float thumb = slider_left(menu_of(s), i, frame_) +
                        (now - i.least) / (i.most - i.least) * kMenuSliderWidth;
    const float top = rect_of(s).y - kThumbUp;
    if (std::fabs(x_ - thumb) < kThumbHalfW && y_ > top && y_ < top + kThumbH) part = Part::thumb;
  }
  if (part == Part::none) return;
  hold_ = {true,          s, part, frame_.time_ms + kFirstRepeatMs, frame_.time_ms + kFasterEveryMs,
           kFirstRepeatMs};
}

void MenuStage::let_go() {
  if (!hold_.on) return;
  hold_.on = false;
  place_of(hold_.at).thumb = -1;
}

void MenuStage::hold_on() {
  const MenuSpot s = hold_.at;
  if (item_of(s).type == kMenuSlider) return slide(s);
  MenuPlace& at = place_of(s);
  if (hold_.part == Part::thumb) {
    const Along a = along(item_of(s), rect_of(s), x_, y_);
    const float way = thumb_way(a);
    const float from = 1 + kMenuScrollSize;
    const float to = std::clamp(a.pointer - kMenuScrollSize / 2, from, from + std::max(way, 0.0F));
    at.thumb = a.at + to;
    if (way > 0)
      scroll_to(s, static_cast<int32_t>((to - from) / way * static_cast<float>(last_first(s))));
    return;
  }
  const int32_t now = frame_.time_ms;
  if (now > hold_.next_ms) {
    if (under(s)) scroll_to(s, at.first_row + (hold_.part == Part::back ? -1 : 1));
    hold_.next_ms = now + hold_.every_ms;
  }
  if (now > hold_.faster_ms) {
    hold_.faster_ms = now + kFasterEveryMs;
    if (hold_.every_ms > kFastestMs) hold_.every_ms -= kFasterByMs;
  }
}

void MenuStage::choose(float feeder, int32_t row, std::string_view menu) {
  const int32_t m = menu.empty() ? focused_index() : named(menu);
  if (m < 0) return;
  const auto& items = set_.menus[size_t(m)].items;
  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].type != kMenuList || items[i].special != feeder) continue;
    const MenuSpot s{size_t(m), static_cast<int32_t>(i)};
    if (row == 0) place_of(s).first_row = 0;
    place_of(s).chosen_row = run_of(s).row = row;
    if (host_.chosen) host_.chosen(feeder, row);
    return;
  }
}

void MenuStage::scroll(float feeder, bool down, std::string_view menu) {
  const int32_t m = menu.empty() ? focused_index() : named(menu);
  if (m < 0) return;
  const auto& items = set_.menus[size_t(m)].items;
  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].type != kMenuList || items[i].special != feeder) continue;
    const MenuSpot s{size_t(m), static_cast<int32_t>(i)};
    if (items[i].not_selectable)
      scroll_to(s, place_of(s).first_row + (down ? 1 : -1));
    else
      go_to_row(s, run_of(s).row + (down ? 1 : -1));
    return;
  }
}

}  // namespace ge::gen3
