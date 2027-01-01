// LETTERS TRACED: a small bitmap glyph drawn anew larger by its outline, not read as a surface. At
// eight texels a side every texel of a letter was placed by hand, so its shape is all there is to
// know: a straight side stays straight and where it was, a square corner stays square, a stair of
// steps is the slope or the bend it stood for, and a stroke a texel wide keeps its width and its
// ends.
//
// A glyph is one or two INKS over what is seen through: the letter, and the dark shadow or outline
// it lies on when it has one (told apart by lightness, a wide gap between two groups of texels).
// Each ink's outline is followed along the texels' sides and its steps are cut:
//
//   - a side one texel long between a turn one way and a turn the other is a STEP; the outline
//     goes through its middle, so a stair becomes a straight slope;
//   - the sides a step joins give way, half their length at most and half a texel at a lone notch,
//     so a missing corner texel becomes a bend; a serif or a stub a texel thick keeps its corners;
//   - a stroke's end that stands out a texel or two (the stem of a p below its bowl, the bar of a 4
//     past its stem, the last texel under a T) is no step: it ends square, as it was placed;
//   - a slot between a stem and a slope runs on to the point the two meet in when the texel past
//     its end is a shade between the letter's and the shadow's (the armpit of an M);
//   - every other corner is a corner, its very tip taken off.
//
// LETTERS THAT FADE at their sides (the third family's fonts, drawn at a finer size and smoothed)
// have no steps to follow: how much a texel is seen says where in it the side runs. Such a glyph is
// drawn large smoothly and its side set where the fade is half through between the clear and the
// full on either side of it, one drawn pixel wide.
//
// A traced letter is drawn over its shadow, and the shades within an ink run smoothly into each
// other and never into the other ink. Nothing outside a glyph's cell is read or drawn: a glyph
// never has anything of its neighbour in it. A piece that goes on into the next cell (a line, a
// box's side, a slider's bar) is drawn as if it did, so pieces still meet without a notch.
//
// ge:summary Bitmap letters drawn large by tracing their outlines: straight sides, steps as slopes
// ge:keywords letter glyph font conchars bigchars trace outline contour vectorize pixel-art stair
// ge:keywords foot stem notch armpit
// ge:keywords ink shadow corner slope glyph-sheet upscale text charset sharpen soft-edge
// ge:keywords proportional
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_letters_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "assets/image.hpp"

namespace ge::classic {

// A font sheet of 16 x 16 cells drawn `scale` times larger, each cell by itself. `sheet` is sRGB,
// its alpha what is seen through; so is the result, what is seen through carrying the colour of the
// letter beside it, so a filtered letter has no fringe.
assets::Image trace_glyph_sheet(const assets::Image& sheet, int scale);

// One picture of lettering drawn the same way (a digit of the status bar).
assets::Image trace_glyph(const assets::Image& glyph, int scale);

// The outline alone: `in` says, a byte a texel (`w` x `h`), which are the letter's. How much of
// each pixel it covers, 0..1, drawn over `out_w` x `out_h`, as many times larger each way as they
// are.
std::vector<float> trace_shape(std::span<const uint8_t> in, int w, int h, int out_w, int out_h);

}  // namespace ge::classic
