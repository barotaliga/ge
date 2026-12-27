// The pointer's maker: the kept cells as a mask, the turned box they fill, the picture sampled in
// each of its sizes, the rim grown round it, and the hot spot.
//
// ge:summary The mouse pointer's maker: mask, turn, supersampled cells, rim, hot spot
// ge:keywords pointer cursor make_pointer supersample coverage dilate rim hot-spot tilt
// ge:skill ui platform
// ge:test tests/ui_pointer_test.cpp
#include "ui/pointer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include "core/libm/libm.hpp"

namespace ge::ui {

namespace {

constexpr int kSamples = 8;  // a pixel is this many samples square
constexpr double kDegrees = 3.14159265358979323846 / 180.0;

size_t cell_at(const Image& img, int x, int y) {
  return static_cast<size_t>(y) * static_cast<size_t>(img.width) + static_cast<size_t>(x);
}

// 1 for each pixel of the picture that is part of the pointer.
std::vector<uint8_t> kept_cells(const PointerArt& art) {
  const Image& img = art.picture;
  const size_t count = static_cast<size_t>(img.width) * static_cast<size_t>(img.height);
  std::vector<uint8_t> kept(count, art.keep.empty() ? 1 : 0);
  for (const CellSpan& s : art.keep) {
    if (s.row < 0 || s.row >= img.height) continue;
    for (int x = std::max(0, s.from); x < std::min(img.width, s.to); ++x)
      kept[cell_at(img, x, s.row)] = 1;
  }
  for (size_t i = 0; i < count; ++i) {
    if (img.rgba[i * 4 + 3] == 0) kept[i] = 0;
  }
  return kept;
}

// Where the picture lands: a cell (x, y) is at ((x, y) turned) * cell + (ox, oy), logical px.
struct Placing {
  double cos = 1, sin = 0;
  double cell = 1;  // a cell's side in logical px
  double ox = 0, oy = 0;
  int width = 0, height = 0;

  CellPoint place(double x, double y) const {
    return {(x * cos - y * sin) * cell + ox, (x * sin + y * cos) * cell + oy};
  }
  CellPoint cell_under(double px, double py) const {
    const double u = (px - ox) / cell, v = (py - oy) / cell;
    return {u * cos + v * sin, v * cos - u * sin};
  }
};

bool place_cells(const PointerArt& art, const std::vector<uint8_t>& kept, Placing& out) {
  out.cos = core::libm::cos(art.tilt * kDegrees);
  out.sin = core::libm::sin(art.tilt * kDegrees);
  double x0 = std::numeric_limits<double>::max(), y0 = x0, x1 = -x0, y1 = -x0;
  for (int y = 0; y < art.picture.height; ++y) {
    for (int x = 0; x < art.picture.width; ++x) {
      if (kept[cell_at(art.picture, x, y)] == 0) continue;
      for (int corner = 0; corner < 4; ++corner) {
        const CellPoint p = out.place(x + (corner & 1), y + (corner >> 1));
        x0 = std::min(x0, p.x);
        x1 = std::max(x1, p.x);
        y0 = std::min(y0, p.y);
        y1 = std::max(y1, p.y);
      }
    }
  }
  if (x1 <= x0) return false;
  const double rim = std::max(0.0, art.rim);
  const int size = std::clamp(art.size, kMinPointerSize, kMaxPointerSize);
  // A rim that would leave no room for the picture leaves it a cell's width.
  const double room = std::max(1.0, size - 2 * rim);
  out.cell = room / std::max(x1 - x0, y1 - y0);
  out.width = std::min(size, static_cast<int>(std::ceil((x1 - x0) * out.cell + 2 * rim - 1e-6)));
  out.height = std::min(size, static_cast<int>(std::ceil((y1 - y0) * out.cell + 2 * rim - 1e-6)));
  out.ox = (out.width - (x1 - x0) * out.cell) / 2 - x0 * out.cell;
  out.oy = (out.height - (y1 - y0) * out.cell) / 2 - y0 * out.cell;
  return true;
}

// A size of the pointer in pixels.
struct Canvas {
  double scale = 1;
  int width = 0, height = 0;
  size_t at(int x, int y) const {
    return static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
  }
  size_t count() const { return static_cast<size_t>(width) * static_cast<size_t>(height); }
};

// The picture alone at the canvas's scale: each pixel's colour (0..255, not yet
// divided by its cover) and how much of it is covered (0..1).
struct Layer {
  std::vector<double> rgb;
  std::vector<double> cover;
};

Layer sample_cells(const PointerArt& art, const std::vector<uint8_t>& kept, const Placing& at,
                   const Canvas& canvas) {
  const Image& img = art.picture;
  Layer out{std::vector<double>(canvas.count() * 3), std::vector<double>(canvas.count())};
  const double step = 1.0 / (kSamples * canvas.scale);
  constexpr double kShare = 1.0 / (kSamples * kSamples);
  for (int y = 0; y < canvas.height; ++y) {
    for (int x = 0; x < canvas.width; ++x) {
      const size_t i = canvas.at(x, y);
      for (int s = 0; s < kSamples * kSamples; ++s) {
        const double sx = x * kSamples + s % kSamples + 0.5;
        const double sy = y * kSamples + s / kSamples + 0.5;  // NOLINT: whole sample rows
        const CellPoint c = at.cell_under(sx * step, sy * step);
        if (c.x < 0 || c.y < 0 || c.x >= img.width || c.y >= img.height) continue;
        const size_t cell = cell_at(img, static_cast<int>(c.x), static_cast<int>(c.y));
        if (kept[cell] == 0) continue;
        const double a = img.rgba[cell * 4 + 3] / 255.0 * kShare;
        out.cover[i] += a;
        for (size_t k = 0; k < 3; ++k)
          out.rgb[i * 3 + k] += a * std::min(255.0, img.rgba[cell * 4 + k] * art.brightness);
      }
    }
  }
  return out;
}

// How much of the pixel the rim covers: the most covered pixel within its width, its last pixel
// fading out by how much of it the width reaches.
double rim_cover(const Layer& layer, const Canvas& canvas, int x, int y, double width) {
  const int reach = static_cast<int>(std::ceil(width));
  double most = 0;
  for (int dy = -reach; dy <= reach; ++dy) {
    for (int dx = -reach; dx <= reach; ++dx) {
      const int px = x + dx, py = y + dy;
      if (px < 0 || py < 0 || px >= canvas.width || py >= canvas.height) continue;
      const double c = layer.cover[canvas.at(px, py)];
      if (c <= most) continue;
      const double far = std::sqrt(static_cast<double>(dx * dx + dy * dy));
      most = std::max(most, c * std::clamp(width + 0.5 - far, 0.0, 1.0));
    }
  }
  return most;
}

uint8_t to_byte(double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 255.0))); }

Image draw_at(const PointerArt& art, const std::vector<uint8_t>& kept, const Placing& at,
              const Canvas& canvas) {
  const Layer layer = sample_cells(art, kept, at, canvas);
  const double rim = std::max(0.0, art.rim) * canvas.scale;
  const double dark[3] = {art.rim_color.r * 255.0, art.rim_color.g * 255.0,
                          art.rim_color.b * 255.0};
  Image out = make_image(canvas.width, canvas.height, {0, 0, 0, 0});
  for (int y = 0; y < canvas.height; ++y) {
    for (int x = 0; x < canvas.width; ++x) {
      const size_t i = canvas.at(x, y);
      const double cover = layer.cover[i];
      const double under =
          rim > 0 ? rim_cover(layer, canvas, x, y, rim) * art.rim_color.a * (1 - cover) : 0.0;
      const double alpha = cover + under;
      if (alpha <= 0) continue;
      for (size_t k = 0; k < 3; ++k)
        out.rgba[i * 4 + k] = to_byte((layer.rgb[i * 3 + k] + dark[k] * under) / alpha);
      out.rgba[i * 4 + 3] = to_byte(alpha * 255);
    }
  }
  return out;
}

// The pixel of the made picture nearest the top left that is mostly there.
CellPoint found_tip(const Image& img) {
  CellPoint best;
  int least = std::numeric_limits<int>::max();
  for (int y = 0; y < img.height; ++y) {
    for (int x = 0; x < img.width; ++x) {
      if (img.rgba[cell_at(img, x, y) * 4 + 3] < 128 || x + y >= least) continue;
      least = x + y;
      best = {static_cast<double>(x), static_cast<double>(y)};
    }
  }
  return best;
}

}  // namespace

size_t PointerPicture::nearest(double scale) const {
  size_t best = 0;
  for (size_t i = 1; i < sizes.size(); ++i) {
    if (std::abs(sizes[i].scale - scale) < std::abs(sizes[best].scale - scale)) best = i;
  }
  return best;
}

PointerPicture make_pointer(const PointerArt& art) {
  PointerPicture out;
  const Image& img = art.picture;
  if (img.empty() ||
      img.rgba.size() < static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 4)
    return out;
  const std::vector<uint8_t> kept = kept_cells(art);
  Placing at;
  if (!place_cells(art, kept, at)) return out;
  for (const double scale : kPointerScales) {
    const Canvas canvas{scale, static_cast<int>(std::lround(at.width * scale)),
                        static_cast<int>(std::lround(at.height * scale))};
    out.sizes.push_back({.scale = scale, .image = draw_at(art, kept, at, canvas)});
  }
  const CellPoint tip = art.tip ? at.place(art.tip->x, art.tip->y) : found_tip(out.sizes[0].image);
  for (PointerSize& s : out.sizes) {
    s.hot_x = std::clamp(static_cast<int>(std::floor(tip.x * s.scale)), 0, s.image.width - 1);
    s.hot_y = std::clamp(static_cast<int>(std::floor(tip.y * s.scale)), 0, s.image.height - 1);
  }
  return out;
}

const PointerArt* choose_pointer(std::span<const PointerArt> offered, int value) {
  if (value < 1 || static_cast<size_t>(value) > offered.size()) return nullptr;
  return &offered[static_cast<size_t>(value) - 1];
}

}  // namespace ge::ui
