// engine/render/relight_ways: a way inside a cone always finds its cell marked, and a cone marks
// few cells more than it must.
//
// ge:summary Tests for the figures' ways from a lamp: no way in a cone unmarked, few marked beside
// ge:keywords test render relight figure shadow octahedral direction-map cell cone
// ge:skill render
// ge:test tests/render_relight_ways_test.cpp
#include "render/relight_ways.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "check.hpp"
#include "core/prng.hpp"

namespace r = ge::render;

namespace {

void any_way(ge::core::Rng& rng, double out[3]) {
  double sum = 0;
  do {
    sum = 0;
    for (int k = 0; k < 3; k++) {
      out[k] = ge::core::next(rng) * 2 - 1;
      sum += out[k] * out[k];
    }
  } while (sum > 1 || sum < 1e-4);
  for (int k = 0; k < 3; k++) out[k] /= std::sqrt(sum);
}

}  // namespace

TEST(a_way_in_a_cone_finds_its_cell_marked) {
  ge::core::Rng rng = ge::core::make_rng(7);
  size_t inside = 0, marked = 0, asked = 0;
  for (int c = 0; c < 200; c++) {
    double axis[3];
    any_way(rng, axis);
    if (c < 6)  // the square's middle, corners and rims, where it is folded
      for (int k = 0; k < 3; k++) axis[k] = k == c % 3 ? (c < 3 ? 1.0 : -1.0) : 0.0;
    const double tangent = 0.05 + ge::core::next(rng) * 0.9;
    std::array<uint32_t, r::kRelightWays> cells{};
    r::mark_relight_ways(cells, axis, tangent, 4);
    for (int i = 0; i < 2000; i++) {
      double way[3];
      any_way(rng, way);
      const float far[3] = {static_cast<float>(way[0] * 9), static_cast<float>(way[1] * 9),
                            static_cast<float>(way[2] * 9)};
      const uint32_t cell = cells[r::relight_way(far)];
      CHECK(cell == 0u || cell == 4u);
      const double along = way[0] * axis[0] + way[1] * axis[1] + way[2] * axis[2];
      const bool in = along > 0 && 1 - along * along <= tangent * tangent * along * along;
      if (in) CHECK(cell == 4u);
      inside += in;
      marked += cell != 0;
      asked++;
    }
  }
  CHECK(inside > 0);
  CHECK_MSG(marked < inside * 3, std::to_string(marked) + " of " + std::to_string(asked) +
                                     " ways marked, " + std::to_string(inside) + " in the cone");
}
