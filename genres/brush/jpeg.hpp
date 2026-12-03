// Copyright (C) 1991-1995 Thomas G. Lane, the Independent JPEG Group (the arithmetic of the
// inverse transform, the chroma filter and the colour conversion, kept so a picture decodes to
// the same bytes).
// Changed for gameengine2: written in C++ in this engine's structure, names and number rules.
//
// A JPEG PICTURE as RGBA8 (assets/image.hpp's `Image`, alpha 255, from the top row): the form
// Quake III's packs keep most wall textures, skies and skins in.
//
// - **What is read**: sequential Huffman pictures of 8-bit samples (the baseline and its extended
//   form), grey or of three components (luma and two chroma, or red, green and blue as the file's
//   markers say), each component at 1 to 4 samples a block group either way, in one scan or
//   several, with or without restart intervals, up to 8192 samples a side. A progressive, lossless,
//   arithmetic-coded or 12-bit picture is refused with the reason: the game the format is read for
//   refuses them too.
// - **The numbers are fixed**, so a texel is the same byte on every machine and the same byte the
//   game's own decoder made: each block's samples come from its coefficients through one 8-point
//   transform in 32-bit floats run down the columns and then along the rows (the multipliers are
//   the quantizer's steps times the transform's scales, rounded once to float), cut toward zero,
//   rounded to a sample by (v + 4) >> 3 and wrapped at 1024 as a 10-bit table would; chroma kept
//   at half width is spread by a triangle filter (3/4 the near sample, 1/4 the far, the two
//   output columns rounded 8 and 7 sixteenths apart so they dither) with the picture's own edge
//   repeated; colour is 16-bit fixed point.
// - **Damage**: a header that runs out, a table a scan names but the file never gave, sizes of
//   zero or a component count the reader does not take give nothing back, the reason in `why`.
//   Entropy data that ends early decodes as zeros from there: the picture's top is kept.
//
// Runs at load, never on a frame.
//
// ge:summary The JPEG reader: sequential Huffman pictures to RGBA with fixed, repeatable numbers
// ge:keywords jpeg jpg decode_jpeg picture texture huffman dct inverse-transform chroma upsample
// ge:keywords ycbcr baseline restart-interval quantizer zigzag
// ge:skill brush
// ge:test tests/brush_jpeg_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "assets/image.hpp"

namespace ge::brush {

// The picture a JPEG holds, or nothing (the reason in `*why` when given).
std::optional<assets::Image> decode_jpeg(std::span<const uint8_t> bytes,
                                         std::string* why = nullptr);

}  // namespace ge::brush
