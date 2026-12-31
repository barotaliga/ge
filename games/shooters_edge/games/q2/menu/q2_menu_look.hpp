// QUAKE II'S PAGES IN THEIR OWN PLACES (its `OwnLook`, over `OwnLook::classic`): each page drawn
// where the game stood it, in the classic set's pictures (the glyph sheet, the banners, the quit
// picture), on the window's classic screen (classic_view.hpp) with every place measured from its
// middle:
//
// - the page's banner centred, its top 110 px above the middle;
// - a page's rows 10 px apart from its own top left: a row of the GAME and MULTIPLAYER pages and
//   a save slot written from 16 px left of the page's x in white, the blinking cursor (the sheet's
//   codes 12 and 13, four times a second) 24 px left of it; a setting's name written in the
//   sheet's second set ending 8 px left of the page's x, its value from 16 px right of it, the
//   cursor on the page's x; a gap row (an empty label) is a blank row; BACK is not drawn (ESCAPE);
// - GAME and MULTIPLAYER centred down the screen on their rows' height, LOAD and SAVE 58 px above
//   the middle;
// - CREDITS scrolling its lines up from the window's foot, 25 px a second, centred, over again
//   once the last has gone; QUIT the game's quit picture alone in the middle;
// - START SERVER centred on the game's rows (two picks, four typed boxes 18 px apart, the actions
//   from 24 px right of the middle), no banner; DEATHMATCH FLAGS centred, no banner, its number
//   ("dmflags = N") on the foot; the ADDRESS BOOK a 30-cell box a server, 18 px apart, from 142 px
//   left of the middle and 58 px above it;
// - PLAYER SETUP's skin icon at its own pixels left of the column level with the figure's view,
//   and in the software look the renderer's fill (palette colour 2) behind the figure; START
//   SERVER's map by its title with the file's name in capitals under it (q2_menu_fill.cpp);
// - the root a plate a row on its plates (q2_classic_root.cpp, below);
// - every page over the game faded, dithered in the software renderer's look (a pixel in four
//   left), and the window's foot an 8 px black band, the bar a status line would stand on.
//
// A page not listed here is left to the shared classic layout.
//
// ge:summary Quake II's menu pages drawn in their own places, banners, rows, credits and quit
// ge:keywords q2-menu quake-ii menu look layout banner rows cursor credits quit dither fade
// ge:keywords status-bar load save game multiplayer classic-pages start-server address-book dmflags
// ge:skill ui
// ge:test tests/shooters_edge_q2_menu_look_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "shooters_edge/games/q2/menu/q2_plate_letters.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/own_look.hpp"

namespace shooters_edge::menu {

// Quake II's menu look (`MenuTable::look`): no pictures of its own, its pages placed in the classic
// set's (`OwnLook::classic`).
const OwnLook& q2_look();
// The pages' own places in the classic look, the hook its look hands the menu.
const ClassicPages& q2_classic_pages();
// The root on Quake II's plates (q2_classic_root.cpp): a plate a row at x 84, 32 px apart (closer
// when they would not fit) and centred on the 240 px screen, the plaque and the logo down the left
// at x 16, the lit plate (`_sel`) on the focused row with the spinning cursor (fifteen frames, ten
// a second) left of it at x 58; a row with no plate of its own (SELECT GAME, DEMOS, HELP) built
// from the others' letters.
ClassicLayout q2_root_layout(const ge::ui::Menu& menu, const ClassicArt& art, int width,
                             int height);
void draw_q2_root(const ClassicPen& pen, const ge::ui::Page& page, double t);

// The pages' titles on Quake II's plates (q2_classic_titles.cpp, `ClassicPages::title`): the
// page's banner (`banner_of`: `m_banner_options`, or empty) centred above the 320 x 200 screen at
// classic y -16, else its title on a banner of tag letters (`banner_title`: in capitals, or in
// small letters after each word's capital when the capitals would not fit; false when the art has
// no tag letters or it fits neither way), else in glyphs. Art that is not Quake II's: the shell's.
std::string_view banner_of(std::string_view page);
bool banner_title(const ClassicPen& pen, std::string_view title, float y);
void q2_classic_title(const ClassicPen& pen, const ClassicTitle& title);
// A row's word on a tag built from the plates' letters (`ClassicPages::word`; SELECT GAME, DEMOS
// and HELP in its capitals), and its width; none on other art.
bool q2_classic_word(const ClassicPen& pen, std::string_view id, float x, float y, bool lit);
float q2_classic_word_width(const ClassicArt& art, std::string_view id);
// Tag or banner pieces (q2_plate_letters.hpp) drawn from classic (x, y).
void draw_pieces(const ClassicPen& pen, const std::vector<TagPiece>& pieces, float x, float y);

// What the pages show beside their rows, from the game's files and settings (q2_menu_fill.cpp,
// `MenuTable::fill`): START SERVER's map title (the map row's `hint`) and whole host name, PLAYER
// SETUP's skin icon (the skin row's `picture`).
void q2_fill(const Host& host, ge::ui::Page& page);

// The `dmflags` number the rows of DEATHMATCH FLAGS (page `gameflags`) make as they stand
// (q2_pages.cpp).
int q2_dmflags(const ge::ui::Page& page);

// The credits' lines in order, a heading's starting with `+` (q2_credits.cpp).
std::span<const std::string_view> q2_credits();

// The mouse pointers its menus offer (`OwnLook::pointers`, q2_pointers.cpp).
std::span<const PointerRow> q2_pointers();

}  // namespace shooters_edge::menu
