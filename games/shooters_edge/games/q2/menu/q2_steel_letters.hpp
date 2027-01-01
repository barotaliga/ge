// QUAKE II'S TAG LETTERS DRAWN: a tag's letters are sixteen pixels tall, their edges lost in the
// tag's dirt, and nothing cut from them stays clean when the menu is large. So for an enhanced menu
// each capital is drawn here as strokes (slab serifs, stems, slants, bowls) in the same cell and at
// the same height as the pack's own, and set in the pack's steel (classic/letters_relief.hpp).
//
// ge:summary Quake II's menu capitals as strokes, for a menu drawn larger than the pack's tags
// ge:keywords menu q2 letters strokes slab-serif steel plates tag upscale outline capitals
// ge:skill ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#pragma once

#include "shooters_edge/classic/letters_relief.hpp"

namespace shooters_edge::menu {

// The capital `c` in a room `width` x `height` classic px, its cell's left at `left`; empty for a
// character that is none. Eight texels a classic px.
ge::classic::ReliefLetter steel_letter(char c, int left, int width, int height);

}  // namespace shooters_edge::menu
