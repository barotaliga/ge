// THE WINDOW'S KEYS AND POINTER as Return to Castle Wolfenstein's pages take them, in the campaign
// (rtcw_window_pages.hpp) and in a match (rtcw_match_window.hpp): keys by the pages' numbers, a
// place on their field of 640 x 480, and the pointer they draw.
//
//   if (rtcw_page_pointer(ask, x, y)) pages.pointer(x, y);
//   rtcw_page_keys(ask, [&](int32_t key, bool down, std::string_view name) { ... });
//   draw_rtcw_page_pointer(dl, art, rtcw_page_field(width, height), x, y);
//
// ge:summary The window's keys, typed letters and pointer for Return to Castle Wolfenstein's pages
// ge:keywords rtcw rtcw_page_keys rtcw_page_pointer rtcw_page_field page-pointer mouse-wheel cursor
// ge:skill ui shooter
// ge:test tests/rtcw_window_pages_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

#include "gen3/picture_book.hpp"
#include "gen3/screen_field.hpp"
#include "shooters_edge/client/module/game_screen.hpp"

namespace shooters_edge::client {

ge::gen3::ScreenField rtcw_page_field(int width, int height);

// Each key and letter of the frame in order: its number (-1: the pages have none for it), whether
// it went down, and a bind's name for it (empty: a letter, the mouse).
void rtcw_page_keys(const PageInput& ask,
                    const std::function<void(int32_t key, bool down, std::string_view name)>& take);

// Where the pointer stands on the field; false: not to be read this frame.
bool rtcw_page_pointer(const PageInput& ask, float& x, float& y);

void draw_rtcw_page_pointer(ge::ui::DrawList& dl, ge::gen3::PictureBook& art,
                            const ge::gen3::ScreenField& field, float x, float y);

}  // namespace shooters_edge::client
