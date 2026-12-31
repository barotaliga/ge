// THE MENU'S CARVED LETTERS, ONE PICTURE EACH: the classic menu's strips (`mainmenu`, `sp_menu`)
// set their rows' words in carved capitals and small capitals. A row or a name the strips have no
// words for (SELECT GAME, DEMOS) is written in those letters by code: when the pack loads, every
// letter the table knows is cut out of the strips into its own picture, each piece of it holding
// only the letter's own pixels (a speck a piece's box caught of a neighbour, a part under `kSpeck`
// pixels, is left out) and a rim all round it, and set on the strips' common line; a letter the
// strips hold in one size only is made in the other by doubling or dropping its straightest rows
// and columns (the A from the a, the h from the H), the f from the e and the i; and the four in
// neither size (b, k, x, z) are our own drawings in the strips' manner, in the strips' colours.
// `carved_layout` lays a word out from them, spaced as the strips space theirs.
//
// ON AN ENHANCED SET every letter is drawn large in relief (classic/letters_relief.hpp) from
// the pack's own pixels, its patina rubbed off, never cut out of the enhanced strips: a row doubled
// there is a stripe of finer drawing twice over, and a piece's edge a stair. A letter made in the
// other size is the same outline drawn larger or smaller, its rim as wide.
//
// The table was measured on one set of strips, named by their print (`ClassicArt::strip_print`);
// on any other set no letter is cut and the caller writes the word in the glyph sheet instead.
//
// ge:summary The menu's carved letters cut one by one from the pack's strips, and words set in them
// ge:keywords menu classic carved-letters letter-pictures strips word layout baseline select-game
// ge:keywords demos strip-print speck
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/menu/classic_art.hpp"

namespace shooters_edge::menu {

// A carved word's line: 24 classic px, measured on the strips: the small capitals on rows 3 to 15,
// a capital on rows 1 to 16, and below the line the t's stem (to 18), the G's tail (to 22) and the
// Q's (to 23). A row is 20 px; the tails hang into the next row's empty top.
inline constexpr float kCarvedLine = 24;

// Cuts every letter the table knows from `pack`'s strips (`mainmenu`, `sp_menu`, `mp_menu` at the
// pack's own size) into `art->letters`, at `art`'s `letter_density`, and makes the rest of A to Z
// and a to z from them, when the strips are the ones it was measured on; clears them otherwise.
void cut_letters(ClassicArt* art, const ClassicArt& pack);
inline void cut_letters(ClassicArt* art) { cut_letters(art, *art); }

// `text` set in the carved letters: each letter's left edge (classic px from the word's) into
// `xs` when it is given, by the strips' measured spacing (a pixel between letters, a space 5 px
// before a round capital and 10 before a stem); the word's width, 0 when a letter is not cut.
float carved_layout(const ClassicArt& art, std::string_view text, std::vector<float>* xs);
float carved_text_width(const ClassicArt& art, std::string_view text);

}  // namespace shooters_edge::menu
