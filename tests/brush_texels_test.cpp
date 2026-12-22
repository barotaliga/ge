// An atlas level's bytes (brush/app/texels.hpp): every byte of every level filled, whatever the
// memory held, over lengths on both sides of a piece.
//
// ge:summary Tests fill_texels: each level's length and every texel, reused memory included
// ge:keywords test texels atlas level fill unwritten
// ge:skill brush testing
#include "brush/app/texels.hpp"

#include "check.hpp"

using ge::brush::app::fill_texels;
using ge::brush::app::Texels;

TEST(texels_fill_every_level) {
  const size_t piece = size_t{2} << 20;
  const size_t sizes[] = {0, 4, piece - 4, piece, piece + 4, piece * 3 + 64};
  for (int round = 0; round < 2; ++round) {
    std::vector<Texels> levels(std::size(sizes) * 2);
    std::vector<ge::brush::app::TexelFill> fills;
    for (size_t i = 0; i < levels.size(); ++i) {
      levels[i].assign(64, uint8_t{0xab});  // what is there is written over
      if (i % 2 == 0)
        fills.push_back({&levels[i], sizes[i / 2]});
      else
        fills.push_back({&levels[i], sizes[i / 2], {1, 2, 3, uint8_t(i)}});
    }
    fill_texels(fills);
    for (size_t i = 0; i < levels.size(); ++i) {
      CHECK(levels[i].size() == sizes[i / 2]);
      size_t wrong = 0;
      for (size_t at = 0; at < levels[i].size(); ++at)
        wrong += levels[i][at] != fills[i].texel[at % 4] ? 1 : 0;
      CHECK(wrong == 0);
    }
  }
}

TEST(texels_given_a_value_hold_it) {
  const Texels t(100, uint8_t{7});
  size_t wrong = 0;
  for (const uint8_t b : t) wrong += b != 7 ? 1 : 0;
  CHECK(wrong == 0);
}
