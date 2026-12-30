// A GAME'S OWN LOOK ON THE HUB'S PAGES (docs/hub.md § A look per game): its letters for names,
// headings and buttons, its console's picture as the page's banner, a tile behind the page and its
// colours, all read from the game's content when the hub is given it (`--content`) and served from
// memory. Nothing of a game's is in the repository; a hub without the content, or a game that
// gives no skin, has the plain pages.
//
// Every page is worn whole (`wear_page`): a match's page in its game's look, any other in the one
// `page_game` picks. A card or a row of another game wears its own game's skin on it. Both are the
// class `skin s-<game>` on the root or the card, and the colours and pictures behind the class are
// the game's stylesheet (`/skin/<game>.css`).
//
// LETTERS (`letters_html`): a glyph sheet of 16 x 16 cells, each byte of a name an element showing
// its cell, so a name in the game's coloured letters reads on the page as it does in the game. The
// text is still there (see-through, and the whole name said to a screen reader), so it can be
// found and copied. A sheet that is only a shape (`tint`) is drawn in the colour a `^digit` in the
// name picks.
//
// ge:summary A game's own look on the hub's pages: its letters, banner, tile and colours
// ge:keywords hub skin look per-game letters charset glyph-sheet console-background tile banner
// ge:keywords page_game dress_page names coloured-names caret-colours stylesheet wear_page
// ge:keywords letters_html game-tabs
// ge:skill net ui
// ge:test tests/hub_skin_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "hub/card.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

struct Answer;
class Stills;

// What a game gives (`HubStills::skin`). Every picture may be empty: the page goes without it.
struct GameSkin {
  std::string name;     // the game as its players say it ("Quake II"), on its tab
  CardPicture letters;  // 16 x 16 cells, glyph c at column c % 16, row c / 16, see-through between
  CardPicture banner;   // the console's picture, across the top of the page
  CardPicture tile;     // repeated behind the page
  bool banner_tiles =
      false;            // the banner repeats (a texture) rather than standing once (an emblem)
  bool smooth = false;  // the pictures are filtered; false: a texel is a crisp square
  float pitch = 1;      // from one glyph's cell to the next in the sheet, in cells (fine: a rim)
  int fine = 0;         // the letters and the pictures are the game's fine ones: which hand-over
  bool tint = false;    // the letters are a shape: drawn in the page's ink or a ^digit's colour
  uint8_t spacing = 0;  // how much each letter closes up on the last, hundredths of a cell
  // The pictures a board may name (board.hpp), by a name of lower-case letters, digits, `_` and
  // `-`.
  std::map<std::string, CardPicture, std::less<>> pictures;
  // The fine sheets as PNG files, by the name a page asks for ("letters.png", "p/rank.png"):
  // packing one takes longer than a page may wait.
  std::map<std::string, std::vector<uint8_t>, std::less<>> files;
  // Colours, 0xRRGGBB.
  uint32_t ground = 0x141414, panel = 0x0c0c0c, ink = 0xe0e0e0, dim = 0x9a9a9a, line = 0x3a3a3a,
           accent = 0x8a3a14;
};

// The game a record's match is of, for the page's look: the record's own word, else the first of
// the hub's games whose content holds the map (a community server names its mod, not its game).
std::string skin_game(const HubSpec& spec, const Stills* stills, const net::Status& s);

// `raw`, a name as the wire has it, in `skin`'s letters; escaped plain text when `skin` is null.
// `alt`: in the sheet's second set (its bytes over 127), when its letters are painted in two.
std::string letters_html(const GameSkin* skin, std::string_view raw, bool alt = false);

// `raw` as it is said: without the colours a tinted sheet's `^digit` picks (a page's title).
std::string said_name(const GameSkin* skin, std::string_view raw);

// The class for the root or a card (" class=\"skin s-q1\"" without the attribute): "skin s-q1".
std::string skin_class(std::string_view game);

// What a fine sheet's address ends in, so that no browser shows the one before it.
std::string fine_tag(const GameSkin& skin);

// The stylesheet of one game's skin.
std::string skin_css(std::string_view game, const GameSkin& skin);

// THE GAME A PAGE WEARS, one rule for every page, with matches on it or none: `picked` (`?game=` in
// its address), else the only game of `on` (the games the page shows), else the first of the hub's
// games that has a look, those on the page before the others. "" when no game has one.
std::string page_game(const HubSpec& spec, const Stills* stills, std::string_view picked,
                      const std::set<std::string>& on);
// An HTML page not worn yet (one of a match wears its own game's look already) put in that look:
// the one step every answer goes through (http.cpp), so no page is left plain. A page without the
// nav bar (a streamer's overlay) stays as it is.
void dress_page(Answer& page, const Poller& p, const HubSpec& spec, const Stills* stills,
                std::string_view target);

// `page` (from head() on) worn whole: the class on its root, the game's stylesheet, its banner.
void wear_page(std::string& page, std::string_view game);
// The link to a game's stylesheet, for a page whose cards wear it.
std::string skin_link(std::string_view game);

// Whether `name` can be a board picture's: what an address and a style hold without escaping.
bool skin_picture_name(std::string_view name);

// `/skin/<game>.css`, `/skin/<game>/letters.png`, `banner.jpg`, `tile.jpg`, `p/<picture>.png`:
// false when `path` is none of them or the game has no skin.
bool skin_answer(const Stills* stills, std::string_view path, Answer& out);

}  // namespace ge::hub
