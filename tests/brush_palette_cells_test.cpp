// Tests: the nearest palette colour out of a cell's few is the nearest of all 256.
//
// ge:summary Tests: the palette's cells name the same nearest colour as a search of the whole palette
// ge:keywords test palette nearest-colour palette-cells
// ge:skill brush testing
// ge:test tests/brush_palette_cells_test.cpp
#include "brush/app/palette_cells.hpp"

#include <cstdint>
#include <vector>

#include "brush/srgb.hpp"
#include "check.hpp"
#include "core/prng.hpp"

namespace ba = ge::brush::app;

namespace {

double off(const std::vector<uint8_t>& palette, int i, const float c[3]) {
  double e = 0;
  for (size_t k = 0; k < 3; k++) {
    const double d = ge::brush::srgb_decode(palette[size_t(i) * 3 + k] / 255.0) - double(c[k]);
    e += d * d;
  }
  return e;
}

int of_all(const std::vector<uint8_t>& palette, const float c[3]) {
  int best = 0;
  for (int i = 1; i < 256; i++)
    if (off(palette, i, c) < off(palette, best, c)) best = i;
  return best;
}

// Ramps from black, as the classic palettes are, some colours twice.
std::vector<uint8_t> ramps() {
  std::vector<uint8_t> p(768);
  for (int i = 0; i < 256; i++) {
    const int ramp = i / 16, step = i % 16;
    p[size_t(i) * 3] = uint8_t(step * (17 - (ramp & 3) * 5));
    p[size_t(i) * 3 + 1] = uint8_t(step * (17 - (ramp >> 2) * 4));
    p[size_t(i) * 3 + 2] = uint8_t(step * (3 + ramp % 5 * 3));
  }
  return p;
}

}  // namespace

TEST(a_cells_nearest_is_the_palettes_nearest) {
  const std::vector<uint8_t> palette = ramps();
  const std::vector<uint8_t> cells = ba::palette_cells(palette);
  CHECK(cells.size() % 1024 == 0);
  ge::core::Rng rng = ge::core::make_rng(7);
  int wrong = 0;
  for (int n = 0; n < 20000; n++) {
    float c[3];
    for (float& v : c) {
      const double u = ge::core::next(rng);
      v = static_cast<float>(u * u * 1.02);
    }
    if (ba::palette_cells_index(cells, c) != of_all(palette, c)) wrong++;
  }
  for (int i = 0; i < 256; i++) {  // the palette's own colours, a hair off as a frame holds them
    for (const float shift : {-1e-4f, 0.0f, 1e-4f}) {
      float c[3];
      for (size_t k = 0; k < 3; k++)
        c[k] = float(ge::brush::srgb_decode(palette[size_t(i) * 3 + k] / 255.0)) + shift;
      if (ba::palette_cells_index(cells, c) != of_all(palette, c)) wrong++;
    }
  }
  CHECK(wrong == 0);
}

TEST(a_cell_holds_few_and_a_colour_past_them_is_left_to_the_whole_palette) {
  const std::vector<uint8_t> cells = ba::palette_cells(ramps());
  CHECK(cells.size() / 4 < size_t(256) * 512);  // 4096 cells, some 30 a cell at the most
  const float bright[3] = {0.2f, 4.0f, 0.1f};
  CHECK(ba::palette_cells_index(cells, bright) == -1);
}
