// OUR OWN THINGS ON THE STATUS BAR (`cr_items se`): the pictures this game's HUD, its weapon wheel
// and its word of what was picked up name, opened as ours where there is one.
//
//   art.open = rtcw_own_pictures(std::move(art.open));   // before the first picture is asked for
//
// - **By the name alone** (classic/own_icons.hpp's rows of this game): a weapon chosen on the wheel
//   has a second picture, `..._select`, which is the same thing here.
// - **In the shape of the game's own**: the packs' picture is opened for its size, and ours drawn
//   twice as fine; one the packs lack is a square.
//
// ge:summary The HUD's weapon, box and health pictures opened as our own things
// ge:keywords rtcw rtcw_own_pictures own-icons weapon-wheel iconw_ _select cr_items pickup-icon
// ge:skill classic ui
// ge:test tests/rtcw_own_things_test.cpp
#pragma once

#include <string_view>

#include "gen3/picture_book.hpp"

namespace shooters_edge::client {

// The thing of ours the picture file `path` shows; "": none.
std::string_view rtcw_own_pictured(std::string_view path);
ge::gen3::OpenPicture rtcw_own_pictures(ge::gen3::OpenPicture own);

}  // namespace shooters_edge::client
