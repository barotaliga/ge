// RETURN TO CASTLE WOLFENSTEIN'S LETTERS FOR THE PAGES OVER THE WHOLE WINDOW
// (menu/letter_sheet.hpp): the shared layout writes in cells of one width, these letters are each
// as wide as they are drawn. So every run of words starts at its cell, a column's figures end at
// their last one, and a run wider than its cells is written a little smaller. The window's size in
// units is DEMOS' (rtcw_look_demos.cpp), so both pages' words are one size.
//
// ge:summary Return to Castle Wolfenstein's menu letters as a whole-window list page's kit
// ge:keywords rtcw menu full-screen letters kit sheet cells proportional backdrop rtcw_letters
// ge:skill ui gen3
// ge:test tests/rtcw_look_servers_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_font.hpp"
#include "shooters_edge/menu/letter_sheet.hpp"
#include "shooters_edge/menu/own_look.hpp"

namespace shooters_edge::menu {

// Takes a piece, laid out in units.
using RtcwPut = std::function<void(ge::gen3::MenuPiece)>;

// Px to a unit in this window.
float rtcw_sheet_scale(const OwnLookFrame& frame);
// The game's menu wall over the whole window, its shape kept; in a level the game, darkened.
void rtcw_backdrop(const RtcwPut& put, const OwnLookFrame& frame);
// The letters, in window px. The foot keeps room for two words at each side (`rtcw_foot_word`).
// `fonts` must outlive them.
LetterKit rtcw_letters(const ge::gen3::MenuFonts& fonts, const OwnLookFrame& frame,
                       const RtcwPut& put);
// A word of the original's along the window's foot, in one of its four places; its box in px.
enum class RtcwFoot : uint8_t { left, left_inner, right_inner, right };
ge::ui::Rect rtcw_foot_word(const ge::gen3::MenuFonts& fonts, const OwnLookFrame& frame,
                            const RtcwPut& put, std::string_view word, RtcwFoot place, bool lit);

}  // namespace shooters_edge::menu
