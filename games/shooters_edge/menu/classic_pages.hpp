// THE LIST PAGES IN THE CLASSIC LOOK: what DEMOS, JOIN A GAME and SELECT GAME share when the
// loaded game's menu is drawn in its own pictures (classic_view.hpp): the darkened view, the plaque
// down the left, a title (the page's picture, its word cut from the strips' letters, or the
// glyph sheet's darker set at twice its size), and rows of the glyph sheet 8 px apart in the
// column right of the plaque, cut to whole glyphs; the selected row marked by the blinking cursor,
// the keys written in the darker set at the foot. Nothing here reads the pages' models: each page
// lays out its own rows with these (demos_page.hpp, servers_page.hpp, games_page.hpp).
//
// ge:summary The classic look's list pages: plaque, title, glyph rows, cursor, footer, cutting
// ge:keywords menu classic list-page glyph-rows cursor footer fit-chars plaque title demos
// ge:keywords server-browser select-game
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/menu/classic_view.hpp"

namespace shooters_edge::menu {

// The classic screen's columns for a list page, classic px.
inline constexpr float kListLeft = 64;  // the cursor's column; the text starts 8 px right of it
inline constexpr float kListRight = 312;
inline constexpr float kListTop = 32;
inline constexpr int kListChars = 30;  // glyphs from kListLeft + 8 to kListRight
inline constexpr float kFootLeft = 16;
inline constexpr int kFootChars = 37;  // glyphs from kFootLeft to kListRight, under the plaque

// `s` with every byte the glyph sheet's ASCII half cannot show written `?`.
std::string glyph_safe(std::string_view s);
// `s` cut to `n` glyphs, its end `..` when cut; `left`: its start cut instead (a path's tail).
std::string fit_chars(std::string_view s, size_t n, bool left = false);

// A note of up to two rows of `n` glyphs, cut at a word, its first row at (x, y).
void two_rows(const ClassicPen& pen, std::string_view note, float x, float y, size_t n, bool alt);

// The darkened view, the look's dressing of the page (`ClassicArt::decor`), and the page's
// plaque and title (`classic_title`, classic_view.hpp): the game's own picture for it, the strip
// word `carved`, or `words`.
void classic_list_frame(const ClassicPen& pen, std::string_view page, std::string_view carved,
                        std::string_view words);

// The blinking cursor before a row at classic y `y`.
void classic_cursor(const ClassicPen& pen, float y, double t);

}  // namespace shooters_edge::menu
