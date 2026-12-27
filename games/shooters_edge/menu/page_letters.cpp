// A look's letters lent to the engine's pages (page_letters.hpp).
//
// ge:summary A letter kit's cells, inks, title and marked row as the engine's page letters
// ge:keywords page-letters lend_letters letter-kit list-page roles inks
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/page_letters.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

LetterInk ink_of(ui::LetterRole role) {
  switch (role) {
    case ui::LetterRole::value:
    case ui::LetterRole::key:  // the quieter set tells what it does
      return LetterInk::value;
    case ui::LetterRole::lit:
      return LetterInk::lit;
    case ui::LetterRole::faded:
      return LetterInk::faded;
    default:
      return LetterInk::label;
  }
}

}  // namespace

ui::PageLetters lend_letters(LetterKit kit, const std::shared_ptr<const void>& keep) {
  const auto k = std::make_shared<const LetterKit>(std::move(kit));
  ui::PageLetters l;
  l.high = k->h;
  l.line = k->pitch;
  l.title = k->title_h;
  l.width = [k](std::string_view t) { return k->w * static_cast<float>(t.size()); };
  l.title_width = [k](std::string_view t) {
    return k->title_wide ? k->title_wide(t) : 2 * k->w * static_cast<float>(t.size());
  };
  l.words = [k, keep](ui::DrawList&, ui::Vec2 at, std::string_view t, ui::LetterRole role) {
    k->text(t, at.x, at.y, ink_of(role));
  };
  l.name = [k, keep](ui::DrawList&, ui::Vec2 at, std::string_view t) { k->title(t, at.x, at.y); };
  // The cursor stands in the room before the row's words.
  l.mark = [k, keep](ui::DrawList&, const ui::Rect& row) { k->mark(row, row.x + 0.6f * k->w); };
  l.shown = [k](std::string_view t) { return k->plain(t); };
  return l;
}

}  // namespace shooters_edge::menu
