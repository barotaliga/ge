// The reader's stuff: channels of planes that wrap, and what a layer does to them.
//
// A 3 x 3 kernel is run by Winograd's way (minimal filtering, four points from six): a tile of
// 6 x 6 points and the kernel are turned so that sliding becomes multiplying point by point, and
// the products are turned back into 4 x 4 results. That is 36 products where sliding takes 144.
// It is plain arithmetic in a fixed order, so the bits are the same everywhere.
//
// ge:summary The reader's volumes: channels of wrapping planes, convolved, folded and doubled
// ge:keywords volume convolution winograd pixel-shuffle unshuffle upsample wrap reader blueprint
// ge:skill textures
// ge:test tests/blueprint_reader_test.cpp
#pragma once

#include <cstddef>
#include <vector>

namespace ge::blueprint {

// One convolution: 1 x 1 or 3 x 3.
struct Layer {
  int in = 0, out = 0, k = 0;
  std::vector<float> weight;  // out, in, k, k
  std::vector<float> bias;
};

// Channels of planes, a row of every channel after the other, so what a point is made of lies close
// together.
struct Volume {
  int c = 0, w = 0, h = 0;
  std::vector<float> v;
  Volume() = default;
  Volume(int c_, int w_, int h_) : c(c_), w(w_), h(h_), v(place(c_ * h_, 0)) {}
  float* row(int k, int y) { return &v[place(k, y)]; }
  const float* row(int k, int y) const { return &v[place(k, y)]; }

 private:
  size_t place(int k, int y) const {
    return (static_cast<size_t>(y) * static_cast<size_t>(c) + static_cast<size_t>(k)) *
           static_cast<size_t>(w);
  }
};

// conv(in), or conv(bent(in)), where what is below zero is bent to an eighth of itself.
Volume convolved(const Layer& l, const Volume& in, bool bent);

// Each 2 x 2 texels into four channels, and back.
Volume folded(const Volume& in);
Volume unfolded(const Volume& in);

// Some rows of a volume, over the border too.
Volume rows_of(const Volume& in, int from, int count);

void add_to(Volume& to, const Volume& x);
void add_doubled(Volume& to, const Volume& half);

// Twice the size, straight lines between the points, over the border too.
Volume softly_doubled(const Volume& in);

}  // namespace ge::blueprint
