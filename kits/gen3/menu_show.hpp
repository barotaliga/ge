// A MENU'S PIECES ON THE SCREEN: the list a menu or HUD is laid out as (menu_draw.hpp) put on the
// 2D layer, in its order: fills, pictures and texts through the screen's pictures and its field.
// The pieces only the game can draw (its own items, models, films) are handed to it in their turn,
// with where they go; with nobody to take them they draw nothing. A picture whose rectangle has a
// negative width or height covers as much from the same corner, turned left for right or upside
// down. On a page (`ScreenField::split_tall` off) a plain fill of the whole field covers the
// screen, and every other piece keeps its shape and ends at the page's edge.
//
// ge:summary A gen3 menu's or HUD's pieces drawn on the 2D layer: fills, pictures, letters
// ge:keywords gen3 menu-show draw_menu_pieces menupiece hud notebook letters owner-draw screen
// ge:skill gen3 ui
// ge:test tests/gen3_menu_show_test.cpp
#pragma once

#include <functional>
#include <span>

#include "gen3/menu_draw.hpp"
#include "gen3/picture_book.hpp"
#include "gen3/screen_field.hpp"

namespace ge::gen3 {

inline ui::Rect field_rect(const MenuRect& r) { return {r.x, r.y, r.w, r.h}; }
inline ui::Color screen_colour(const MenuColour& c) { return {c[0], c[1], c[2], c[3]}; }

// Draws a piece of kind owner, model or film; the fit puts its rectangle on the screen.
using MenuPieceHook = std::function<void(const MenuPiece&, const FieldFit&)>;

// `run`'s letters by `fit`.
void draw_menu_text(ui::DrawList& dl, PictureBook& art, const MenuFonts& fonts,
                    const MenuTextRun& run, const FieldFit& fit);

// `pieces` over `field`, all held to `side`.
void draw_menu_pieces(ui::DrawList& dl, PictureBook& art, const MenuFonts& fonts,
                      std::span<const MenuPiece> pieces, const ScreenField& field,
                      FieldSide side = FieldSide::middle, const MenuPieceHook& hook = {});

}  // namespace ge::gen3
