// The convolutions and the foldings (volume.hpp).
//
// ge:summary The reader's convolutions, 3 x 3 ones by Winograd's way, and its folds
// ge:keywords convolution winograd pixel-shuffle upsample wrap reader blueprint
// ge:skill textures
// ge:test tests/blueprint_reader_test.cpp
#include "blueprint/volume.hpp"

#include <algorithm>

#include "core/parallel.hpp"

namespace ge::blueprint {

namespace {

size_t n_of(int i) { return static_cast<size_t>(i); }

constexpr int kGives = 4;   // points a side a tile gives
constexpr int kTakes = 6;   // and reads
constexpr int kTiles = 32;  // worked together, side by side
constexpr size_t kSpots = size_t{kTakes} * size_t{kTakes};
constexpr int kWide = kTiles * kGives + 2;

// A kernel turned: six points of three, both ways.
void turn_kernel(const float* k, float* to) {
  constexpr float kTurn[kTakes][3] = {{1.0f / 4, 0, 0},
                                      {-1.0f / 6, -1.0f / 6, -1.0f / 6},
                                      {-1.0f / 6, 1.0f / 6, -1.0f / 6},
                                      {1.0f / 24, 1.0f / 12, 1.0f / 6},
                                      {1.0f / 24, -1.0f / 12, 1.0f / 6},
                                      {0, 0, 1}};
  float half[kTakes][3];
  for (int i = 0; i < kTakes; ++i)
    for (int x = 0; x < 3; ++x)
      half[i][x] = kTurn[i][0] * k[x] + kTurn[i][1] * k[3 + x] + kTurn[i][2] * k[6 + x];
  for (int i = 0; i < kTakes; ++i)
    for (int j = 0; j < kTakes; ++j)
      to[i * kTakes + j] =
          kTurn[j][0] * half[i][0] + kTurn[j][1] * half[i][1] + kTurn[j][2] * half[i][2];
}

// Six values of a picture turned, and six products turned back into four.
struct Six {
  float v[kTakes];
};
struct Four {
  float v[kGives];
};
inline Six turned(float a, float b, float c, float d, float e, float f) {
  const float even = e - 4 * c, odd = d - 4 * b, near = e - c, far = 2 * (d - b);
  return {{4 * (a - c) + (e - c), even + odd, even - odd, near + far, near - far,
           4 * (b - d) + (f - d)}};
}
inline Four given_back(float a, float b, float c, float d, float e, float f) {
  const float s = b + c, t = b - c, u = d + e, w = d - e;
  return {{a + s + u, t + 2 * w, s + 4 * u, t + 8 * w + f}};
}

// What one thread works in.
struct Bench {
  std::vector<float> in, out;  // spots, channels, tiles
  float rows[kTakes][kWide]{}, half[kTakes][kWide]{};
  Bench(int c_in, int c_out)
      : in(kSpots * n_of(c_in) * kTiles), out(kSpots * n_of(c_out) * kTiles) {}
};

// What is below zero bent to an eighth of itself.
inline float bend(float x) { return std::max(x, 0.125f * x); }

// `n` tiles of one channel, the first at tile `x0` of tile row `y0`, turned into the bench.
void take(const Volume& in, bool bent, int c, int x0, int y0, int n, Bench& b) {
  const int from = x0 * kGives - 1, wide = n * kGives + 2;
  for (int j = 0; j < kTakes; ++j) {
    const float* r = in.row(c, (y0 * kGives - 1 + j + in.h) % in.h);
    float* to = b.rows[j];
    const int first = from < 0 ? 1 : 0, inside = std::min(wide, in.w - from);
    if (first == 1) to[0] = r[in.w - 1];
    std::copy(r + from + first, r + from + inside, to + first);
    for (int x = inside; x < wide; ++x) to[x] = r[(from + x) % in.w];
    if (bent)
      for (int x = 0; x < wide; ++x) to[x] = bend(to[x]);
  }
  for (int x = 0; x < wide; ++x) {
    const Six s =
        turned(b.rows[0][x], b.rows[1][x], b.rows[2][x], b.rows[3][x], b.rows[4][x], b.rows[5][x]);
    for (int j = 0; j < kTakes; ++j) b.half[j][x] = s.v[j];
  }
  const size_t apart = n_of(in.c) * kTiles;
  for (int j = 0; j < kTakes; ++j) {
    const float* r = b.half[j];
    float* to = &b.in[n_of(j * kTakes) * apart + n_of(c) * kTiles];
    for (int t = 0; t < n; ++t) {
      const float* p = r + n_of(t * kGives);
      const Six s = turned(p[0], p[1], p[2], p[3], p[4], p[5]);
      for (size_t i = 0; i < kTakes; ++i) to[i * apart + n_of(t)] = s.v[i];
    }
  }
}

// sum += a kernel's weights by the channels, at one spot: four channels at a time, so the sum is
// fetched and put back a quarter as often.
void weigh(const float* k, const float* channels, int count, float* sum) {
  int c = 0;
  for (; c + 3 < count; c += 4) {
    const float* p = channels + n_of(c) * kTiles;
    const float k0 = k[c], k1 = k[c + 1], k2 = k[c + 2], k3 = k[c + 3];
    for (int t = 0; t < kTiles; ++t)
      sum[t] +=
          (k0 * p[t] + k1 * p[t + kTiles]) + (k2 * p[t + 2 * kTiles] + k3 * p[t + 3 * kTiles]);
  }
  for (; c < count; ++c) {
    const float* p = channels + n_of(c) * kTiles;
    for (int t = 0; t < kTiles; ++t) sum[t] += k[c] * p[t];
  }
}

// The tiles of one channel turned back, and laid where they belong.
void give(Volume& out, int c, int x0, int y0, int n, float bias, Bench& b) {
  const size_t apart = n_of(out.c) * kTiles;
  for (int j = 0; j < kTakes; ++j) {
    const float* p = &b.out[n_of(j * kTakes) * apart + n_of(c) * kTiles];
    float* to = b.half[j];
    for (int t = 0; t < n; ++t) {
      const Four g =
          given_back(p[n_of(t)], p[apart + n_of(t)], p[2 * apart + n_of(t)], p[3 * apart + n_of(t)],
                     p[4 * apart + n_of(t)], p[5 * apart + n_of(t)]);
      for (int i = 0; i < kGives; ++i) to[t * kGives + i] = g.v[i];
    }
  }
  const int wide = n * kGives;
  for (int x = 0; x < wide; ++x) {
    const Four g = given_back(b.half[0][x], b.half[1][x], b.half[2][x], b.half[3][x], b.half[4][x],
                              b.half[5][x]);
    for (int j = 0; j < kGives; ++j) b.rows[j][x] = bias + g.v[j];
  }
  for (int j = 0; j < std::min(kGives, out.h - y0 * kGives); ++j)
    std::copy_n(b.rows[j], std::min(wide, out.w - x0 * kGives),
                out.row(c, y0 * kGives + j) + n_of(x0 * kGives));
}

void slide_3x3(const Layer& l, const Volume& in, bool bent, Volume& out) {
  // spot, out, in
  std::vector<float> kernels(kSpots * n_of(l.out) * n_of(l.in));
  const size_t each = n_of(l.out) * n_of(l.in);
  for (size_t i = 0; i < each; ++i) {
    float t[kSpots];
    turn_kernel(&l.weight[i * 9], t);
    for (size_t s = 0; s < kSpots; ++s) kernels[s * each + i] = t[s];
  }
  const int across = (in.w + kGives - 1) / kGives, down = (in.h + kGives - 1) / kGives;
  core::parallel_bands(n_of(down), [&](size_t lo, size_t hi) {
    Bench b(l.in, l.out);
    for (int y = static_cast<int>(lo); y < static_cast<int>(hi); ++y)
      for (int x = 0; x < across; x += kTiles) {
        const int n = std::min(kTiles, across - x);
        for (int c = 0; c < l.in; ++c) take(in, bent, c, x, y, n, b);
        std::fill(b.out.begin(), b.out.end(), 0.0f);
        for (size_t s = 0; s < kSpots; ++s)
          for (int o = 0; o < l.out; ++o)
            weigh(&kernels[s * each + n_of(o) * n_of(l.in)], &b.in[s * n_of(l.in) * kTiles], l.in,
                  &b.out[(s * n_of(l.out) + n_of(o)) * kTiles]);
        for (int o = 0; o < l.out; ++o) give(out, o, x, y, n, l.bias[n_of(o)], b);
      }
  });
}

void mix_1x1(const Layer& l, const Volume& in, bool bent, Volume& out) {
  core::parallel_bands(n_of(in.h), [&](size_t lo, size_t hi) {
    for (int y = static_cast<int>(lo); y < static_cast<int>(hi); ++y)
      for (int o = 0; o < l.out; ++o) {
        float* to = out.row(o, y);
        std::fill_n(to, in.w, l.bias[n_of(o)]);
        for (int c = 0; c < l.in; ++c) {
          const float* from = in.row(c, y);
          const float g = l.weight[n_of(o) * n_of(l.in) + n_of(c)];
          if (bent)
            for (int x = 0; x < in.w; ++x) to[x] += g * bend(from[x]);
          else
            for (int x = 0; x < in.w; ++x) to[x] += g * from[x];
        }
      }
  });
}
}  // namespace

Volume convolved(const Layer& l, const Volume& in, bool bent) {
  Volume out(l.out, in.w, in.h);
  if (l.k == 3)
    slide_3x3(l, in, bent, out);
  else
    mix_1x1(l, in, bent, out);
  return out;
}

Volume folded(const Volume& in) {
  Volume out(in.c * 4, in.w / 2, in.h / 2);
  for (int c = 0; c < in.c; ++c)
    for (int y = 0; y < in.h; ++y) {
      const float* from = in.row(c, y);
      float* to[2] = {out.row(4 * c + 2 * (y & 1), y / 2), out.row(4 * c + 2 * (y & 1) + 1, y / 2)};
      for (int x = 0; x < in.w; ++x) to[x & 1][x / 2] = from[x];
    }
  return out;
}
Volume unfolded(const Volume& in) {
  Volume out(in.c / 4, in.w * 2, in.h * 2);
  for (int c = 0; c < out.c; ++c)
    for (int y = 0; y < out.h; ++y) {
      const float* from[2] = {in.row(4 * c + 2 * (y & 1), y / 2),
                              in.row(4 * c + 2 * (y & 1) + 1, y / 2)};
      float* to = out.row(c, y);
      for (int x = 0; x < out.w; ++x) to[x] = from[x & 1][x / 2];
    }
  return out;
}

Volume rows_of(const Volume& in, int from, int count) {
  Volume out(in.c, in.w, count);
  for (int y = 0; y < count; ++y)
    std::copy_n(in.row(0, ((from + y) % in.h + in.h) % in.h), n_of(in.c) * n_of(in.w),
                out.row(0, y));
  return out;
}

void add_to(Volume& to, const Volume& x) {
  for (size_t i = 0; i < to.v.size(); ++i) to.v[i] += x.v[i];
}
void add_doubled(Volume& to, const Volume& half) {
  for (int c = 0; c < to.c; ++c)
    for (int y = 0; y < to.h; ++y) {
      const float* from = half.row(c, y / 2);
      float* r = to.row(c, y);
      for (int x = 0; x < to.w; ++x) r[x] += from[x / 2];
    }
}

Volume softly_doubled(const Volume& in) {
  Volume out(in.c, in.w * 2, in.h * 2);
  std::vector<float> between(n_of(in.w) + 2);  // the row between two, with a wrapped point each end
  float* m = &between[1];
  for (int y = 0; y < out.h; ++y) {
    const int near = y / 2, next = (near + (y & 1 ? 1 : in.h - 1)) % in.h;
    for (int c = 0; c < in.c; ++c) {
      const float* a = in.row(c, near);
      const float* b = in.row(c, next);
      float* to = out.row(c, y);
      for (int x = 0; x < in.w; ++x) m[x] = 0.75f * a[x] + 0.25f * b[x];
      m[-1] = m[in.w - 1], m[in.w] = m[0];
      for (int x = 0; x < in.w; ++x) {
        to[n_of(2 * x)] = 0.75f * m[x] + 0.25f * m[x - 1];
        to[n_of(2 * x + 1)] = 0.75f * m[x] + 0.25f * m[x + 1];
      }
    }
  }
  return out;
}

}  // namespace ge::blueprint
