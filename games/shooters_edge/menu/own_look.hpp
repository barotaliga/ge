// A GAME'S OWN MENU LOOK: the hooks a game module hands the menu (`MenuTable::look`) when its
// packs carry menu pictures that are neither of the classic sets classic_art.hpp reads. The menu
// loads the look's pictures once from the game's files and, while `cr_menu` is not `se`,
// hands every page of the main menu to the look's `draw`, which answers with the rows' boxes for
// the pointer. The list pages (servers, recordings, SELECT GAME) are written in the look's
// letters when it hands a glyph sheet over (`lists`), on black out of a level, the server browser
// and SELECT GAME by the look itself when it has a hook for them (`servers`, `games`); the gallery
// keeps the engine's view.
//
// Under classic remix another game's look may be worn over the pages (`WornLook` below).
//
// ge:summary The hooks of a game module's own menu look: load its pictures, draw a page
// ge:keywords menu own-look hooks load draw game-module pictures pointer hit
// ge:keywords worn-look worn_page cr_menu remix
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#pragma once

#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/pointers.hpp"
#include "ui/draw.hpp"
#include "ui/list_page.hpp"
#include "ui/menu.hpp"
#include "ui/menu_size.hpp"

namespace shooters_edge::menu {

class GamesPage;
class ServersPage;
struct ClassicPages;

// The two buttons a look may draw in the foot's corners of a page it lends its letters to: where
// each stands in the window (no size: not drawn), and whether there is anything to play.
struct LentCorners {
  bool plays = false;
  ge::ui::Rect back, play;
};

struct OwnLookFrame {
  int width = 0, height = 0;       // the window, px
  double t = 0;                    // seconds, for what blinks and pulses
  bool in_level = false;           // a level shows behind the menu
  bool level_page = false;         // ... and the page up is the one ESCAPE opens in a level
  LentCorners* corners = nullptr;  // for `letters` to fill; null: the page has no room for them
  ge::ui::MenuSize size{};         // the player's `menu_scale` and `menu_fill`
};

struct OwnLook {
  // The look's pictures read through `find`; null when the files do not carry them (the menu
  // keeps the engine's look). A null hook: the look draws in the classic set's own pictures
  // (`classic` below), the menu's classic look with the game's own places.
  std::shared_ptr<const void> (*load)(const FindFile& find);
  // The page up drawn from what `load` returned; `hits` filled index for index with the page's
  // items (an empty box: a row not drawn).
  void (*draw)(const void* art, ge::ui::DrawList& list, const ge::ui::Menu& menu,
               const OwnLookFrame& frame, std::vector<ge::ui::Rect>* hits);
  // Where the player page's figure stands in the window (the menu draws it there, over the page).
  ge::ui::Rect (*figure)(const OwnLookFrame& frame);
  // The look's letters as a glyph sheet the list pages are written in (classic_pages.hpp), or
  // null when it has none; the hook itself may be null.
  const ClassicArt* (*lists)(const void* art) = nullptr;
  // The server browser drawn whole by the look in place of the list pages' layout: the rows'
  // and its buttons' boxes handed back to the page (`ServersPage::take_layout`). May be null.
  void (*servers)(const void* art, ge::ui::DrawList& list, ServersPage& page,
                  const OwnLookFrame& frame) = nullptr;
  // A server's preview (server_preview.hpp) in the look's letters; null: the modern ones.
  void (*server_preview)(const void* art, ge::ui::DrawList& list, ServersPage& page,
                         const OwnLookFrame& frame) = nullptr;
  // SELECT GAME drawn whole by the look in place of the list pages' layout, the rows' boxes
  // handed back to the page (`GamesPage::set_cells`). May be null.
  void (*games)(const void* art, ge::ui::DrawList& list, GamesPage& page,
                const OwnLookFrame& frame) = nullptr;
  // The pages the engine lays out over the whole window (DEMOS, replay/recordings_page.hpp): the
  // look's backdrop drawn into `list` and its letters lent (`lend_letters`, page_letters.hpp). The
  // letters are used while `art` and `list` stand. Null: the glyph sheet of `lists`, else the
  // engine's own letters.
  ge::ui::PageLetters (*letters)(const void* art, ge::ui::DrawList& list,
                                 const OwnLookFrame& frame) = nullptr;
  // A look in the classic set's pictures (classic_art.hpp, read by the menu): the game's pages in
  // their own places (classic_view.hpp's `ClassicPages`), a page it does not place in the shared
  // classic layout. Null for a look with pictures of its own.
  const ClassicPages* classic = nullptr;
  // The look's own mouse pointer drawn over every page at (x, y), window px, last of all, while
  // `m_pointer` is 0 or `pointers` offers none; the window hides the system's pointer while it is
  // drawn. Null: the system's pointer shows.
  void (*pointer)(const void* art, ge::ui::DrawList& list, float x, float y,
                  const OwnLookFrame& frame) = nullptr;
  // The pointers the game offers in the place of the one it was made with (`m_pointer`,
  // pointers.hpp). Empty: it keeps that one.
  std::span<const PointerRow> pointers = {};
  // `load` with classic-enhance's copies in the place of the pictures `upgrade` has. Null: the
  // look always wears the pack's own pictures. Called through `load_look`.
  std::shared_ptr<const void> (*load_enhanced)(const FindFile& find,
                                               const PictureUpgrade& upgrade) = nullptr;
};

// The look's pictures, enhanced where it can wear them; null when it has none of its own.
inline std::shared_ptr<const void> load_look(const OwnLook& look, const FindFile& find,
                                             const PictureUpgrade& upgrade) {
  if (look.load_enhanced != nullptr && upgrade) return look.load_enhanced(find, upgrade);
  return look.load != nullptr ? look.load(find) : nullptr;
}

// ANOTHER GAME'S LOOK WORN OVER THE PLAYED GAME'S PAGES (classic remix's `cr_menu`,
// client/remix/remix_pictures.hpp): the look and what its `load` read from its own game's files. A
// look has places of its own for its own game's pages, which it knows by their ids; a worn look is
// handed each page past the root under the id `kWornPage`, so it lays them all out by their rows
// alone.
struct WornLook {
  const OwnLook* look = nullptr;
  std::shared_ptr<const void> art;
  explicit operator bool() const { return look != nullptr && art != nullptr; }
};
inline constexpr std::string_view kWornPage = "worn";

// The page up in `menu` as a worn look is handed it: the root as it is, any other page over the
// root as `kWornPage`, its title, its rows and its focus kept.
ge::ui::Menu worn_page(const ge::ui::Menu& menu);

}  // namespace shooters_edge::menu
