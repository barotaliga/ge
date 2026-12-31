// THE LETTERS OF A PAGE: a hub's page keeps no enhanced cache, so the game's letters and its bar's
// numbers are drawn large as the page opens the game's files (enhance/letters_cache.hpp),
// into the page's own memory, and every HUD, bar and console on it reads them as the window reads
// the cache's (`scr_upscale`). A build without classic enhance draws the packs' own letters.
//
// ge:summary A hub page's console letters and bar numbers drawn large as its files open
// ge:keywords page_letters web viewer hub page upscaled letters conchars made_cache enhance
// ge:skill net enhance ui
// ge:test tests/shooters_edge_watched_player_test.cpp
#pragma once

#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

// Whether `files` has `game`'s letters drawn large now: `load_classic_pictures`'s `enhance`.
bool page_letters(const SearchPath& files, const GameAdapter& game);

}  // namespace shooters_edge::client
