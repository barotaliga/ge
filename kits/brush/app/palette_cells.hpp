// THE NEAREST PALETTE COLOUR, FOUND IN A FEW READS: the software look's see-through faces mix two
// palette indices, so each of their pixels asks which index a colour is, twice. Asked of all 256
// that is 512 texture reads a pixel (4.8 ms of a pool filling a 2560x1440 view on an M3 Max).
//
// The colours are cut into a cube of kPaletteCells cells a side, even in the square root of the
// linear colour (a palette is dense in the dark), and each cell keeps the indices that are nearest
// to some colour in it, ascending. So the first nearest of a cell's few is the first nearest of all
// 256: the same answer for every colour up to kPaletteCellsTop; past it the shader asks them all.
//
// They lie in the colourmap after the blend table (draw_data.hpp), a byte in each texel's alpha
// (which sRGB leaves as it is): first two texels a cell, the low and the high byte of where its
// list starts; then the whole palette, for a colour past the cube; then the lists, each a texel
// holding its length and a texel an index, the index in the alpha and its colour beside it, so a
// candidate costs one read (bsp.wgsl's `soft_index`).
//
// ge:summary A palette's nearest colour in a few reads: the candidates of each cell of the colour cube
// ge:keywords palette nearest-colour palette-cells candidates blend-table software look see-through
// ge:skill brush render
// ge:test tests/brush_palette_cells_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::brush::app {

inline constexpr int kPaletteCells = 16;
inline constexpr float kPaletteCellsTop = 1.03f;  // the last cell's far side, linear

// The cells' texels, RGBA8 in whole rows of 256; `palette` 768 bytes, sRGB.
std::vector<uint8_t> palette_cells(std::span<const uint8_t> palette);
// The index nearest the linear colour `c` as the shader finds it in those texels; -1 for one past
// the cells (it asks all 256).
int palette_cells_index(std::span<const uint8_t> cells, const float c[3]);

}  // namespace ge::brush::app
