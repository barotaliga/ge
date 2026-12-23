// The reader's layers (reader.hpp), in the order train/net.py lists them.
//
// ge:summary The reader's convolutions, its U-Net and the weights file it is read from
// ge:keywords reader convolution unet pixel-shuffle weights int8 wrap inference blueprint
// ge:skill textures
// ge:test tests/blueprint_reader_test.cpp
#include "blueprint/reader.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

#include "core/libm/libm.hpp"
#include "core/parallel.hpp"

extern const unsigned char kReaderWeights[];
extern const std::size_t kReaderWeights_size;

namespace ge::blueprint {

namespace {

constexpr int kLevels = 4;
constexpr int kStep = 1 << (kLevels - 1);  // texels: what a side must divide by
constexpr int kLeast = 64;  // the side it learnt on: smaller pictures are laid out again
constexpr int kOut = 7;     // lit L, a, b; light; height; rough; metal

size_t n_of(int i) { return static_cast<size_t>(i); }

// Channels of planes, a row of every channel after the other, so what a point is made of lies close
// together; each row has a wrapped column on both sides.
struct Volume {
  int c = 0, w = 0, h = 0;
  std::vector<float> v;
  Volume() = default;
  Volume(int c_, int w_, int h_) : c(c_), w(w_), h(h_), v(n_of(c_) * n_of(w_ + 2) * n_of(h_)) {}
  float* row(int k, int y) { return &v[(n_of(y) * n_of(c) + n_of(k)) * n_of(w + 2) + 1]; }
  const float* row(int k, int y) const {
    return &v[(n_of(y) * n_of(c) + n_of(k)) * n_of(w + 2) + 1];
  }
  void close() {
    for (int k = 0; k < c; ++k)
      for (int y = 0; y < h; ++y) {
        float* r = row(k, y);
        r[-1] = r[w - 1], r[w] = r[0];
      }
  }
};

// What a row adds through a 3 x 3 kernel: `a` the row above it, `b` its own, `c` the one below.
struct Rows {
  const float *a, *b, *c;
  float k0, k1, k2, k3, k4, k5, k6, k7, k8;
  Rows(const float* above, const float* own, const float* below, const float* k)
      : a(above),
        b(own),
        c(below),
        k0(k[0]),
        k1(k[1]),
        k2(k[2]),
        k3(k[3]),
        k4(k[4]),
        k5(k[5]),
        k6(k[6]),
        k7(k[7]),
        k8(k[8]) {}
  float at(int x) const {
    return ((k0 * a[x - 1] + k1 * a[x]) + (k2 * a[x + 1] + k3 * b[x - 1])) +
           ((k4 * b[x] + k5 * b[x + 1]) + (k6 * c[x - 1] + k7 * c[x])) + k8 * c[x + 1];
  }
};
void add_rows(float* sum, const Rows p, const Rows q, int n) {
  for (int x = 0; x < n; ++x) sum[x] += p.at(x) + q.at(x);
}
void add_rows(float* sum, const Rows p, int n) {
  for (int x = 0; x < n; ++x) sum[x] += p.at(x);
}

// out = conv(bent(in)) or conv(in), where what is below zero is bent to an eighth of itself. Rows
// are worked in short stretches, so that every channel of one stretch stays in the nearest cache.
constexpr int kStretchWide = 128;
Volume convolved(const Reader::Layer& l, const Volume& given, bool bent) {
  Volume in = given;
  if (bent)
    for (float& x : in.v) x = std::max(x, 0.125f * x);
  in.close();
  Volume out(l.out, in.w, in.h);
  const size_t each = n_of(l.in) * n_of(l.k * l.k);
  const auto stretch = [&](int y, int x0, int n) {
    const int up = y == 0 ? in.h - 1 : y - 1, down = y + 1 == in.h ? 0 : y + 1;
    for (int o = 0; o < l.out; ++o) {
      float sum[kStretchWide];
      for (int x = 0; x < n; ++x) sum[x] = l.bias[n_of(o)];
      const float* k = &l.weight[n_of(o) * each];
      if (l.k == 1) {
        for (int c = 0; c < l.in; ++c) {
          const float* from = in.row(c, y) + x0;
          const float g = k[c];
          for (int x = 0; x < n; ++x) sum[x] += g * from[x];
        }
      } else {
        const auto rows = [&](int c) {
          return Rows{in.row(c, up) + x0, in.row(c, y) + x0, in.row(c, down) + x0, k + 9 * n_of(c)};
        };
        int c = 0;
        for (; c + 1 < l.in; c += 2) {
          add_rows(sum, rows(c), rows(c + 1), n);
        }
        if (c < l.in) add_rows(sum, rows(c), n);
      }
      std::copy(sum, sum + n, out.row(o, y) + x0);
    }
  };
  core::parallel_bands(n_of(in.h), [&](size_t lo, size_t hi) {
    for (int y = static_cast<int>(lo); y < static_cast<int>(hi); ++y)
      for (int x = 0; x < in.w; x += kStretchWide) stretch(y, x, std::min(kStretchWide, in.w - x));
  });
  return out;
}

// Each 2 x 2 texels into four channels, and back.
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

// Some rows of a volume, over the border too.
Volume rows_of(const Volume& in, int from, int count) {
  Volume out(in.c, in.w, count);
  for (int y = 0; y < count; ++y)
    std::copy_n(in.row(0, ((from + y) % in.h + in.h) % in.h) - 1, n_of(in.c) * n_of(in.w + 2),
                out.row(0, y) - 1);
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

// Twice the size, straight lines between the points, over the border too.
Volume softly_doubled(const Volume& given) {
  Volume in = given;
  in.close();
  Volume out(in.c, in.w * 2, in.h * 2);
  for (int c = 0; c < in.c; ++c)
    for (int y = 0; y < out.h; ++y) {
      const int near = y / 2, next = near + (y & 1 ? 1 : -1);
      const float* a = in.row(c, near);
      const float* b = in.row(c, next < 0 ? in.h - 1 : next == in.h ? 0 : next);
      float* to = out.row(c, y);
      for (int x = 0; x < in.w; ++x) {
        const float mid = 0.75f * (0.75f * a[x] + 0.25f * b[x]);
        to[n_of(2 * x)] = mid + 0.25f * (0.75f * a[x - 1] + 0.25f * b[x - 1]);
        to[2 * x + 1] = mid + 0.25f * (0.75f * a[x + 1] + 0.25f * b[x + 1]);
      }
    }
  return out;
}

struct Bytes {
  std::span<const unsigned char> all;
  size_t at = 0;
  bool ok = true;
  const unsigned char* take(size_t n) {
    if (!ok || n > all.size() - at) {
      ok = false;
      return nullptr;
    }
    at += n;
    return &all[at - n];
  }
  int word() {
    const unsigned char* p = take(2);
    return p == nullptr ? 0 : p[0] | (p[1] << 8);
  }
  float real() {
    const unsigned char* p = take(4);
    if (p == nullptr) return 0;
    const uint32_t bits = static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
                          static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
  }
};

}  // namespace

const Reader& Reader::standard() {
  static const std::unique_ptr<Reader> one = [] {
    std::string error;
    return from({kReaderWeights, kReaderWeights_size}, &error);
  }();
  return *one;
}

std::unique_ptr<Reader> Reader::from(std::span<const unsigned char> bytes, std::string* error) {
  const auto refuse = [&](const std::string& why) {
    if (error != nullptr)
      *error = "blueprint reader weights: " + why +
               "; write them again with engine/blueprint/train/export.py";
    return nullptr;
  };
  Bytes b{bytes};
  const unsigned char* magic = b.take(4);
  if (magic == nullptr || std::memcmp(magic, "GEBR", 4) != 0)
    return refuse("not a weights file (it must begin with GEBR)");
  if (const int version = b.word(); version != 1)
    return refuse("version " + std::to_string(version) + ", this engine reads 1");
  auto r = std::make_unique<Reader>();
  for (int& w : r->wide_) w = b.word();
  for (int& w : r->up_) w = b.word();
  r->deep_ = b.word();
  const int count = b.word();
  const int need = 1 + 2 * r->deep_ * (2 * kLevels - 1) + 2 * (kLevels - 1) + 1 + 10;
  if (!b.ok || count != need)
    return refuse(std::to_string(count) + " layers where its shape needs " + std::to_string(need));
  for (int i = 0; i < count; ++i) {
    Layer l;
    l.in = b.word(), l.out = b.word(), l.k = b.word();
    if (!b.ok || l.in < 1 || l.out < 1 || l.in > 1024 || l.out > 1024 || (l.k != 1 && l.k != 3))
      return refuse("layer " + std::to_string(i) + " has no size");
    const size_t each = n_of(l.in) * n_of(l.k * l.k);
    l.weight.resize(n_of(l.out) * each);
    for (int o = 0; o < l.out; ++o) {
      l.bias.push_back(b.real());
      const float scale = b.real();
      const unsigned char* w = b.take(each);
      if (w == nullptr) return refuse("it ends inside layer " + std::to_string(i));
      for (size_t k = 0; k < each; ++k)
        l.weight[n_of(o) * each + k] = scale * static_cast<float>(static_cast<signed char>(w[k]));
    }
    r->layers_.push_back(std::move(l));
  }
  return r;
}

Reading Reader::read(const LabPlanes& source, Kind hint, int scale) const {
  const int sw = source.l.w, sh = source.l.h;
  // The picture laid out as often as it takes to divide by the net's step and to be no smaller than
  // what it learnt on. Every layout of it is averaged below, so it repeats exactly.
  const auto times = [](int n) {
    const int whole = kStep / std::gcd(n, kStep);
    return whole * std::max(1, (kLeast + n * whole - 1) / (n * whole));
  };
  const int tx = times(sw), ty = times(sh), w = sw * tx, h = sh * ty;
  constexpr float kMid[3] = {0.4f, 0, 0}, kGain[3] = {5, 16, 16};
  const Plane* planes[3] = {&source.l, &source.a, &source.b};
  Volume x(3 + static_cast<int>(kKinds), w, h);
  for (int c = 0; c < 3; ++c)
    for (int j = 0; j < h; ++j)
      for (int i = 0; i < w; ++i)
        x.row(c, j)[i] = (planes[c]->at(i % sw, j % sh) - kMid[c]) * kGain[c];
  if (hint != Kind::unknown && hint != Kind::count)
    for (int j = 0; j < h; ++j) std::fill_n(x.row(3 + static_cast<int>(hint), j), w, 1.0f);

  // The layers in the file's order: head, enc, down, rise, dec, kind, say1,
  // then to2, at2, say2, to4, at4, say4, and last.
  const Layer* head = layers_.data();
  const Layer* enc = head + 1;
  const Layer* down = enc + n_of(2 * deep_ * kLevels);
  const Layer* rise = down + (kLevels - 1);
  const Layer* dec = rise + (kLevels - 1);
  const Layer* kind = dec + n_of(2 * deep_ * (kLevels - 1));
  const auto blocks = [](const Layer* l, int n, Volume& v) {
    for (int i = 0; i < n; ++i, l += 2) add_to(v, convolved(l[1], convolved(l[0], v, true), true));
  };
  x = convolved(*head, x, false);
  std::vector<Volume> kept;
  for (int i = 0; i < kLevels; ++i) {
    blocks(enc + n_of(2 * deep_ * i), deep_, x);
    if (i + 1 == kLevels) break;
    kept.push_back(x);
    x = convolved(down[i], folded(x), false);
  }
  for (int i = kLevels - 2; i >= 0; --i) {
    add_doubled(kept[n_of(i)], convolved(rise[i], x, false));
    x = std::move(kept[n_of(i)]);
    blocks(dec + n_of(2 * deep_ * i), deep_, x);
  }
  const Volume odds = convolved(kind[0], x, false);
  // Drawn coarse to fine: each size says what the one before left out. The fine sizes are large, so
  // they are drawn a band of texels at a time, with the few rows above and below that reach into
  // it.
  const Layer* fine = kind + 1;
  const auto drawn = [&](const Volume& texels) {
    const Layer* at = fine;
    Volume v = texels;
    Volume said = convolved(at[0], v, true);
    for (int i = 0; i < 2; ++i, at += 4) {
      v = unfolded(convolved(at[1], v, true));
      blocks(at + 2, 1, v);
      said = softly_doubled(said);
      add_to(said, convolved(at[4], v, true));
    }
    said = softly_doubled(said);
    add_to(said, unfolded(convolved(at[1], v, true)));
    return said;
  };
  Volume base(3, w, h);
  for (int c = 0; c < 3; ++c)
    for (int j = 0; j < h; ++j)
      for (int i = 0; i < w; ++i) base.row(c, j)[i] = planes[c]->at(i % sw, j % sh);

  Reading r;
  r.scale = scale;
  r.colour = LabPlanes(sw * scale, sh * scale);
  Plane* out[kOut] = {&r.colour.l, &r.colour.a, &r.colour.b, &r.light,
                      &r.height,   &r.rough,    &r.metal};
  constexpr float kBase[kOut] = {0, 0, 0, 1, 0, 0.7f, 0.3f};
  constexpr float kStretch[kOut] = {1 / kGain[0], 1 / kGain[1], 1 / kGain[2], 0.25f, 1, 0.2f, 0.5f};
  for (int c = 0; c < kOut; ++c) *out[c] = Plane(sw * scale, sh * scale, kBase[c]);
  const float share = 1.0f / static_cast<float>(tx * ty);
  // What is asked for smaller than the reader draws is the mean of what it drew.
  const int less = kReaderScale / scale;
  const float part = share / static_cast<float>(less * less);
  constexpr int kBand = 64, kReach = 4;
  for (int y = 0; y < h; y += kBand) {
    const int rows = std::min(kBand, h - y);
    const Volume band = drawn(rows_of(x, y - kReach, rows + 2 * kReach));
    Volume under = rows_of(base, y - kReach, rows + 2 * kReach);
    for (int i = 0; i < 3; ++i) under = softly_doubled(under);
    for (int c = 0; c < kOut; ++c) {
      Plane& p = *out[c];
      for (int j = 0; j < rows * kReaderScale; ++j) {
        const int from = j + kReach * kReaderScale;
        const float* said = band.row(c, from);
        const float* flat = c < 3 ? under.row(c, from) : nullptr;
        float* to = &p.v[p.index(0, (y * kReaderScale + j) / less % p.h)];
        for (int i = 0; i < band.w; ++i)
          to[i / less % p.w] += part * (kStretch[c] * said[i] + (flat != nullptr ? flat[i] : 0));
      }
    }
  }
  for (float& v : r.rough.v) v = clamp01(v);
  for (float& v : r.metal.v) v = clamp01(v);
  for (Plane& p : r.kind) p = Plane(sw, sh);
  for (int j = 0; j < h; ++j)
    for (int i = 0; i < w; ++i) {
      float most = -1e9f, sum = 0, e[kKinds];
      for (size_t k = 0; k < kKinds; ++k)
        most = std::max(most, odds.row(static_cast<int>(k), j)[i]);
      for (size_t k = 0; k < kKinds; ++k)
        sum += e[k] = static_cast<float>(
            core::libm::exp(static_cast<double>(odds.row(static_cast<int>(k), j)[i] - most)));
      for (size_t k = 0; k < kKinds; ++k) r.kind[k].at(i % sw, j % sh) += share * e[k] / sum;
    }
  return r;
}

}  // namespace ge::blueprint
