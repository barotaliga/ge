// THE MELT (docs/rendering.md § A low stage): one way from a screen to the next. The old picture
// runs down off the new one in upright strips, each setting off at a moment of its own. It is drawn
// by the 2D layer over whatever shows next, so a game's levels, a menu's pages and a film's scenes
// (movie/script.hpp, `with melt`) all have it, the GPU and the CPU alike.
//
// - THE NUMBERS are in the pixels of a grid `width` by `height` laid over the picture (a game's
// small
//   screen, or the default) and in ticks: a strip's width, how long each strip waits, and how far a
//   strip falls in each tick after it has set off. Both lists are handed in, and the last fall goes
//   on.
// - A PURE FUNCTION of the tick: `melt_drop` says how far a strip has come down. Between two ticks
// it
//   stands between their two places.
// - `uneven_waits` makes a melt's ragged edge from a seed: each strip's wait a step or none off its
//   neighbour's.
//
// ge:summary The melt: the old screen runs down in strips over the new one, by ticks
// ge:keywords melt screen-melt transition screen-change wipe strips columns run-down drip
// ge:keywords melt_drop melt_ticks draw_melt uneven_waits
// ge:skill ui
// ge:test tests/ui_melt_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "ui/draw.hpp"

namespace ge::ui {

struct Melt {
  uint32_t width = 320, height = 200;  // the grid
  uint32_t strip = 2;                  // a strip's width on it
  std::vector<uint16_t> waits;     // ticks before each strip sets off, from the left; then again
  std::vector<float> falls = {1};  // how far it falls in each tick from there; the last goes on
};

// `count` waits of 0..most ticks, walked from strip to strip by a tick or none.
std::vector<uint16_t> uneven_waits(uint32_t seed, uint32_t count, uint16_t most);

uint32_t melt_strips(const Melt& melt);
// How far strip `strip` has come down at `tick`, 0 .. the grid's height.
float melt_drop(const Melt& melt, uint32_t strip, double tick);
// The ticks until the last strip is gone.
uint32_t melt_ticks(const Melt& melt);

// What is left of `old` (a whole picture, laid over `over`) at `tick`, its nearest pixels.
void draw_melt(DrawList& list, const Image& old, const Melt& melt, double tick, const Rect& over);

}  // namespace ge::ui
