// A GAME'S LETTERS LENT TO THE ENGINE'S OWN PAGES (engine/ui/list_page.hpp: DEMOS): the kit a look
// writes its whole-window pages in (letter_sheet.hpp), its letters all of one width, as the
// `PageLetters` those pages measure and draw through.
//
//   own_look.hpp's `letters`:  auto sheet = std::make_shared<const Q3Sheet>(list, art, frame);
//                              return lend_letters(sheet->letters(), sheet);
//
// ge:summary A look's letter kit lent to the engine's list pages, DEMOS among them
// ge:keywords page-letters lend_letters letter-kit list-page demos full-screen own-look
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <memory>

#include "shooters_edge/menu/letter_sheet.hpp"
#include "ui/list_page.hpp"

namespace shooters_edge::menu {

// `keep`: what the kit's functions draw through, held as long as the letters are.
ge::ui::PageLetters lend_letters(LetterKit kit, const std::shared_ptr<const void>& keep = nullptr);

}  // namespace shooters_edge::menu
