// THE PACKS OF THE OTHER PROGRAM: the campaign and the match each read packs of their own from one
// folder. A window plays one of them, and a recording, a language or a film may ask for the
// other's.
//
// ge:summary Opens the match's or the campaign's packs in the folder a search path came from
// ge:keywords rtcw program packs campaign match open_rtcw_program search-path
// ge:skill classic vfs
// ge:test tests/rtcw_game_screen_test.cpp
#pragma once

#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::client {

// The packs of the match (`match`) or of the campaign in the folder `played` was opened from;
// false: there are none.
bool open_rtcw_program(const ge::classic::content::SearchPath& played, bool match,
                       ge::classic::content::SearchPath& out);

}  // namespace shooters_edge::client
