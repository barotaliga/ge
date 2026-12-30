// A GAME'S LETTERS ALONE, DRAWN LARGE AS IT OPENS: where no cache is kept (a hub's page in a
// browser, whose disk is gone with the page), the console's letters and the status bar's outlined
// numbers are traced (letters.hpp) into a folder laid out as the cache's pictures are, and the
// search path is told of it (`SearchPath::made_cache`), so every game's HUD, console and bar find
// them where they already look. Nothing else is enhanced: tracing needs none of the grower's data,
// which is larger than the page's whole program.
//
// ge:summary A game's letters traced into a small cache of their own as its files open (web pages)
// ge:keywords letters_cache write_letters made_cache conchars bigchars num_ web viewer hub page
// ge:keywords upscaled console letters status-bar numbers
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_letters_cache_test.cpp
#pragma once

#include <filesystem>
#include <string>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classicenhance {

// `game`'s letters in `files` drawn `scale` times larger into `dir`/pictures/enhanced/. How many
// pictures were written: 0 when the files hold none that read, or with `error` set when `dir` does
// not take them.
int write_letters(const classic::content::SearchPath& files, const classic::content::Profile& game,
                  const std::filesystem::path& dir, std::string* error, int scale = 4);

}  // namespace ge::classicenhance
