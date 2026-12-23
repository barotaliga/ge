// RETURN TO CASTLE WOLFENSTEIN'S MENU LOOK: the engine's own menu pages (main_menu.hpp) drawn with
// the pictures and letters of the packs' menus, on their field of 640 by 480. The pages, their rows
// and what a press does are the shell's; here is where each stands and what lies behind it.
//
//   RtcwLookPage p = rtcw_look_page(menu, fonts, frame);     // no GPU: pieces and the rows' boxes
//   ge::gen3::draw_menu_pieces(list, book, fonts, p.pieces, field);
//
// - **The root** stands on the wall picture between two sliding bands, its rows one line of words
//   low on the screen, half of them left of the emblem and half right of it.
// - **The page ESCAPE opens in a level** is a strip along the top over the game: the banner and one
//   line of words.
// - **Every other page** is a window under its title: the pages of its set on a strip along its top
//   (main_menu.hpp's tabs), then a row a line, its words ending where its value starts. A page with
//   more rows than fit shows those round the one in focus. The way back is a word in the screen's
//   lower left corner, the focused row's hint beside it. In a level it stands on the game.
//
// The two models that turn behind the original's root (a soldier and a burning emblem) are not
// drawn: their pictures behind them are.
//
// ge:summary Return to Castle Wolfenstein's menu look: the engine's pages in the packs' pictures
// ge:keywords rtcw menu own-look rtcw_look rtcw_look_page root strip window rows main-menu
// ge:keywords ingame-menu blackgrad gold-line flame-logo fontimage pointer
// ge:skill ui gen3
// ge:test tests/rtcw_look_test.cpp
#pragma once

#include <memory>
#include <vector>

#include "brush/material.hpp"
#include "gen3/menu_draw.hpp"
#include "gen3/menu_font.hpp"
#include "gen3/picture_book.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

struct RtcwLookArt {
  ge::gen3::MenuFonts fonts;
  ge::brush::MaterialBook materials;   // what moves or pulses behind the pages
  mutable ge::gen3::PictureBook book;  // finds each picture the first time it is drawn
  ClassicArt lists;                    // the list pages' letters (servers, recordings, games)
};

// The look read through `find`: null when the packs' menu letters are missing.
std::shared_ptr<const RtcwLookArt> load_rtcw_look(const FindFile& find);

// A page laid out: what is drawn in order, and each item's box on the field (empty: not shown).
struct RtcwLookPage {
  std::vector<ge::gen3::MenuPiece> pieces;
  std::vector<ge::ui::Rect> items;
  const ge::ui::Image* shot = nullptr;  // the picture of the save in focus, drawn last
  ge::ui::Rect shot_at;
};
RtcwLookPage rtcw_look_page(const ge::ui::Menu& menu, const ge::gen3::MenuFonts& fonts,
                            const OwnLookFrame& frame);

// The hooks the game's menu table carries (rtcw_menu.hpp).
const OwnLook& rtcw_look();

}  // namespace shooters_edge::menu
