// Quake's carved capitals as outlines of our own (q1_carved_letters.hpp draws them large): the
// strips' manner, broad stems and falling strokes, thin rising ones, serifs a row thick, stems
// parted from their bowls. The pack's letters are a dozen pixels high, too few to tell a curve from
// a stair, so a large letter is drawn from here and only its room and its copper are the pack's.
//
// ge:summary Quake's carved capitals as outlines (lines and curves), filled at any size
// ge:keywords menu q1 carved-letters copper outline path vector capital alphabet stencil serif
// ge:skill ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/classic/letters_relief.hpp"

namespace shooters_edge::menu {

// The capital `c`, its own box filled edge to edge; empty for a character that is none.
ge::classic::ReliefLetter copper_letter(char c);

// How much of each pixel the outlines of `path` cover, 0 to 1, over `w` x `h` pixels, `d` a unit of
// the path's: `M L H V Q Z` with absolute numbers, as the capitals are written.
std::vector<float> outline_cover(std::string_view path, int w, int h, float d);

}  // namespace shooters_edge::menu
