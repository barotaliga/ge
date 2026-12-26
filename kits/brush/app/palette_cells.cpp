// The palette's cells made and read (palette_cells.hpp states them).
//
// ge:summary Each colour-cube cell's palette candidates, by distance bounds then pair by pair
// ge:keywords palette nearest-colour palette-cells candidates distance bound
// ge:skill brush render
// ge:test tests/brush_palette_cells_test.cpp
#include "brush/app/palette_cells.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "brush/srgb.hpp"

namespace ge::brush::app {

namespace {

constexpr int kSide = kPaletteCells;
constexpr size_t kCellCount = size_t(kSide) * kSide * kSide;
// How far a cell reaches past its sides, in the square root: what the shader's own rounding moves.
constexpr double kPad = 1e-3;
// What a rival must win by, a share of how far apart the two are, to rule a colour out: more than
// a GPU's sRGB decoding is off.
constexpr double kMargin = 1e-3;
constexpr double kSlack = 1e-5;  // the same, of a squared distance near nothing

using Colour = std::array<double, 3>;

struct Box {
  Colour lo, hi;
};

double root_step() { return std::sqrt(double(kPaletteCellsTop)) / kSide; }

double low_edge(int k) {
  const double r = std::max(k * root_step() - kPad, 0.0);
  return k == 0 ? -1e-3 : r * r;  // a colour rounded below black
}
double high_edge(int k) {
  const double r = (k + 1) * root_step() + kPad;
  return r * r;
}

double least_square(const Box& b, const Colour& p) {
  double sum = 0;
  for (size_t k = 0; k < 3; k++) {
    const double d = std::max({b.lo[k] - p[k], p[k] - b.hi[k], 0.0});
    sum += d * d;
  }
  return sum;
}
double most_square(const Box& b, const Colour& p) {
  double sum = 0;
  for (size_t k = 0; k < 3; k++) {
    const double d = std::max(std::abs(p[k] - b.lo[k]), std::abs(p[k] - b.hi[k]));
    sum += d * d;
  }
  return sum;
}

// Whether `q` is nearer than `p` to every colour in the box: |c - q|^2 - |c - p|^2 is linear in c,
// so its most over the box is a sum of each axis's worse end.
bool beaten(const Box& b, const Colour& p, const Colour& q) {
  double most = 0, apart = 0;
  for (size_t k = 0; k < 3; k++) {
    const double slope = 2 * (p[k] - q[k]);
    most += std::max(slope * b.lo[k], slope * b.hi[k]) + q[k] * q[k] - p[k] * p[k];
    apart += (p[k] - q[k]) * (p[k] - q[k]);
  }
  return most < -kMargin * std::sqrt(apart);
}

// The cells from `at` on, `side` of them each way.
Box box_of(const int (&at)[3], int side) {
  Box b{};
  for (size_t k = 0; k < 3; k++) b.lo[k] = low_edge(at[k]), b.hi[k] = high_edge(at[k] + side - 1);
  return b;
}

// Those of `from` that can be nearest to a colour in the box, by their distance to it.
void near_ones(const Box& b, std::span<const Colour> colours, std::span<const int> from,
               std::vector<int>* out) {
  double reach = 1e30;
  for (const int i : from) reach = std::min(reach, most_square(b, colours[size_t(i)]));
  out->clear();
  for (const int i : from)
    if (least_square(b, colours[size_t(i)]) <= reach * (1 + kMargin) + kSlack) out->push_back(i);
}

}  // namespace

std::vector<uint8_t> palette_cells(std::span<const uint8_t> palette) {
  std::array<Colour, 256> colours{};
  std::vector<int> firsts;  // the indices a tie can end at: a colour's first
  for (int i = 0; i < 256; i++) {
    const auto at = palette.subspan(size_t(i) * 3, 3);
    for (size_t k = 0; k < 3; k++) colours[size_t(i)][k] = srgb_decode(at[k] / 255.0);
    bool seen = false;
    for (const int f : firsts)
      seen = seen || std::equal(at.begin(), at.end(), palette.begin() + std::ptrdiff_t(f) * 3);
    if (!seen) firsts.push_back(i);
  }
  std::vector<uint8_t> heads(kCellCount * 2 * 4, uint8_t{0}), lists;
  const auto texel = [&](int colour, size_t alpha) {
    for (size_t k = 0; k < 3; k++)
      lists.push_back(colour < 0 ? uint8_t{0} : palette[size_t(colour) * 3 + k]);
    lists.push_back(uint8_t(alpha));
  };
  for (int i = 0; i < 256; i++) texel(i, size_t(i));  // the whole palette, for one past the cube
  // Each block of cells first, so a cell asks the few its block keeps.
  constexpr int kBlock = 4, kBlocks = kSide / kBlock;
  std::array<std::vector<int>, size_t(kBlocks) * kBlocks * kBlocks> blocks;
  for (int n = 0; n < int(blocks.size()); n++) {
    const int at[3] = {n % kBlocks * kBlock, n / kBlocks % kBlocks * kBlock,
                       n / (kBlocks * kBlocks) * kBlock};
    near_ones(box_of(at, kBlock), colours, firsts, &blocks[size_t(n)]);
  }
  std::vector<int> near, kept;
  for (size_t cell = 0; cell < kCellCount; cell++) {
    const int at[3] = {int(cell) % kSide, int(cell) / kSide % kSide, int(cell) / (kSide * kSide)};
    const Box b = box_of(at, 1);
    const int block = at[0] / kBlock + kBlocks * (at[1] / kBlock + kBlocks * (at[2] / kBlock));
    near_ones(b, colours, blocks[size_t(block)], &near);
    kept.clear();
    for (const int i : near)
      if (std::none_of(near.begin(), near.end(), [&](int q) {
            return q != i && beaten(b, colours[size_t(i)], colours[size_t(q)]);
          }))
        kept.push_back(i);
    const size_t start = lists.size() / 4;
    heads[cell * 8 + 3] = uint8_t(start & 255);
    heads[cell * 8 + 7] = uint8_t(start >> 8);
    texel(-1, kept.size());
    for (const int i : kept) texel(i, size_t(i));
  }
  heads.insert(heads.end(), lists.begin(), lists.end());
  heads.resize((heads.size() + 1023) / 1024 * 1024);
  return heads;
}

int palette_cells_index(std::span<const uint8_t> cells, const float c[3]) {
  if (std::max({c[0], c[1], c[2]}) >= kPaletteCellsTop) return -1;
  size_t cell = 0;
  for (size_t k = 3; k-- > 0;) {
    const double r = std::sqrt(double(std::max(c[k], 0.0f))) / root_step();
    cell = cell * kSide + size_t(std::min(int(r), kSide - 1));
  }
  const size_t lists = kCellCount * 2;
  const size_t start = lists + cells[cell * 8 + 3] + size_t(cells[cell * 8 + 7]) * 256;
  int best = 0;
  double least = 1e30;
  for (size_t i = 1; i <= cells[start * 4 + 3]; i++) {
    const uint8_t* t = &cells[(start + i) * 4];
    double e = 0;
    for (int k = 0; k < 3; k++) {
      const double d = srgb_decode(t[k] / 255.0) - double(c[k]);
      e += d * d;
    }
    if (e < least) least = e, best = t[3];
  }
  return best;
}

}  // namespace ge::brush::app
