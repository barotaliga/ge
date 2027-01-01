// The modern Crosshair page's rows (crosshair_page.hpp).
//
// ge:summary The Crosshair page's rows dimmed, and its code copied and pasted
// ge:keywords crosshair-page copy-code paste-code crosshair_code dress
// ge:skill ui
// ge:test tests/shooters_edge_menu_crosshair_test.cpp
#include "shooters_edge/menu/crosshair_page.hpp"

#include "hud/crosshair.hpp"
#include "hud/crosshair_code.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::string_view kShapeRows[] = {"crosshair_gap", "crosshair_thickness",
                                           "crosshair_outline", kCopyCode};

bool held(const Host& host, std::string_view name) {
  const ge::console::Cvar* c = host.console != nullptr ? host.console->cvars().find(name) : nullptr;
  return c != nullptr && c->lock != nullptr && c->lock->fixed;
}

}  // namespace

bool modern_crosshair_page(const ge::ui::Page& page) {
  return page.id == kCrosshairPage && page.find(kCopyCode) != nullptr;
}

void CrosshairPage::dress(ge::ui::Menu& menu, const Host& host) {
  ge::ui::Page* page = menu.page(kCrosshairPage);
  const bool up = page != nullptr && &menu.top() == page && host.crosshair != nullptr &&
                  modern_crosshair_page(*page);
  if (up && !up_) colours_ = host.colours ? host.colours() : std::vector<uint8_t>{};
  up_ = up;
  const ge::ui::Item* focused = menu.focused();
  if (!up || focused == nullptr || focused->id != row_) row_.clear();
  if (!up) return;
  const bool drawn = ge::hud::draws_crosshair_style(*host.crosshair);
  for (const std::string_view id : kShapeRows) {
    ge::ui::Item* row = page->find(id);
    if (row == nullptr || held(host, id)) continue;  // a held one says who holds it
    row->disabled = !drawn;
    row->why = drawn ? "" : "Drawn Only";
  }
  if (ge::ui::Item* outline = page->find("crosshair_outline")) outline->word = "Off";  // at 0
  for (const std::string_view id : {kCopyCode, kPasteCode}) {
    ge::ui::Item* row = page->find(id);
    const Entry* e = find_entry(kCrosshairPage, id, table_of(host));
    if (row == nullptr || e == nullptr) continue;
    const bool said = id == row_;
    row->text = said ? std::string_view(text_) : e->text;
    row->hint = said ? std::string_view(said_) : e->hint;
  }
}

bool CrosshairPage::event(const ge::ui::MenuEvent& e, const Host& host) {
  if (e.kind != ge::ui::EventKind::activated || e.page != kCrosshairPage ||
      (e.item != kCopyCode && e.item != kPasteCode))
    return false;
  const Entry* row = find_entry(e.page, e.item, table_of(host));
  if (row == nullptr || host.crosshair == nullptr || host.console == nullptr) return true;
  row_ = e.item;
  text_ = row->text;
  said_.clear();
  ge::hud::CrosshairLook look;
  if (e.item == kCopyCode) {
    if (!ge::hud::crosshair_look(*host.crosshair, colours_, &look, &said_)) return true;
    const std::string code = ge::hud::crosshair_code(look);
    const bool copied = host.copy && host.copy(code);
    if (copied) text_ = "Copied";
    said_ = copied ? code + " is copied. Paste it anywhere."
                   : code + " could not be copied. Write it down.";
    return true;
  }
  const std::string text = host.paste ? host.paste() : std::string();
  if (text.empty()) {
    said_ = "Nothing is copied. Copy a crosshair code first.";
  } else if (ge::hud::read_crosshair_code(text, &look, &said_) &&
             ge::hud::wear_crosshair(host.console->cvars(), *host.crosshair, look, &said_)) {
    text_ = "Pasted";
    said_ = "You have the crosshair of that code now.";
  }
  return true;
}

}  // namespace shooters_edge::menu
