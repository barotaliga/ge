// What the list page's two files share: the margin, the keys at the foot, and the columns laid out.
//
// ge:summary The list page's shared parts: margin, keys wrapped at the foot, a table's columns
// ge:keywords ui list-page table-columns keys-wrap
// ge:skill ui
// ge:test tests/ui_list_page_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ui/list_page.hpp"

namespace ge::ui {

float page_margin(const PagePen& pen);
// The keys on as many lines as they need at the box's foot, clear of the corners the letters ask
// for. The line over them, for the news.
Rect draw_page_keys(PagePen& pen, const Rect& box, const std::vector<std::string>& keys);

void draw_page_rule(PagePen& pen, const Rect& line);
LetterRole row_role(const PageRow& row, bool picked);

// Columns as wide as what they hold in `width`, those with no room left out.
class PageTable {
 public:
  struct Slot {
    size_t column = 0;
    float x = 0, wide = 0;
  };
  PageTable(const PagePen& pen, const std::vector<PageColumn>& columns,
            const std::vector<PageRow>& rows, float width);
  void draw(PagePen& pen, const std::vector<PageColumn>& columns, Vec2 at, const PageRow& row,
            LetterRole role) const;
  void draw_heads(PagePen& pen, const std::vector<PageColumn>& columns, Vec2 at) const;
  const std::vector<Slot>& slots() const { return slots_; }
  const std::vector<std::string>& no_room() const { return no_room_; }
  float width() const { return slots_.empty() ? 0 : slots_.back().x + slots_.back().wide; }

 private:
  std::vector<Slot> slots_;
  std::vector<std::string> no_room_;
};

}  // namespace ge::ui
