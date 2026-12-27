// JOIN A GAME over the whole window in a classic game's glyph sheet (servers_letters.hpp).
//
// ge:summary Draws JOIN A GAME in the loaded classic game's own glyph sheet
// ge:keywords server-browser servers menu classic glyph-sheet draw_classic
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include <utility>

#include "shooters_edge/menu/classic_pages.hpp"
#include "shooters_edge/menu/servers_letters.hpp"

namespace shooters_edge::menu {

void ServersPage::draw_classic(ge::ui::DrawList& list, const ClassicArt& art, int width, int height,
                               double t) {
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)},
            ge::ui::hex(0x000000, 0.8f));
  ServersSheet sheet;
  sheet.letters = classic_letters(list, art, width, height, t);
  draw_servers_letters(list, *this, std::move(sheet), width, height);
}

}  // namespace shooters_edge::menu
