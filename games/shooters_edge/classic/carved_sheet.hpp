// SHEETS AND COVERS for a painted carving drawn large (a menu's plaque, a sign cut in stone): a
// painting's texels read as one smooth sheet, a shape in them followed between the texels and given
// a sharp edge, its specks and pits rubbed out, how deep a pixel of a hollow lies under the
// hollow's edge (for light that falls from above), and even noise for stone.
//
// ge:summary Painted shapes drawn large with sharp edges: smooth sheets, covers, hollows, noise
// ge:keywords carved stone hollow cover spline level-set trace speck pit noise grain shade enlarge
// ge:skill classic ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ge::classic {

// A value a pixel, row by row; nothing (0) outside.
struct Sheet {
  int w = 0, h = 0;
  std::vector<float> v;

  Sheet() = default;
  Sheet(int width, int height);
  float& at(int x, int y) {
    return v[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
  }
  float get(int x, int y) const {
    if (x < 0 || y < 0 || x >= w || y >= h) return 0;
    return v[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
  }
};

// Even noise, -1 .. 1, over a lattice of `cell` units.
float stone_noise(float x, float y, float cell, uint32_t seed);

// What is at least one half in `field` and has fewer than `speck` texels together is rubbed out,
// and what is under it with fewer than `pit` is filled.
void rub_out(Sheet& field, size_t speck, size_t pit);

// `field` drawn `d` pixels a texel, no step left in it.
Sheet enlarge(const Sheet& field, int d);

// How much of each pixel of `sheet` is at least `level`: its edge a pixel wide.
Sheet edge_at(const Sheet& sheet, float level);

// How far a pixel of the hollow (a cover) lies under its upper edge, or over its lower one, in
// units of `d` pixels.
Sheet under_edge(const Sheet& hollow, int d, bool upper);

}  // namespace ge::classic
