// The blades' drawing (strokes.hpp).
//
// ge:summary Blades hashed off each texel, the topmost found a sample, two by two samples a pixel
// ge:keywords strokes blade hash taper bend supersample grass blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/strokes.hpp"

#include <cmath>
#include <vector>

#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {
constexpr int kBlades = 3;  // a texel
constexpr int kReach = 3;   // texels a blade can lie from its root

struct Blade {
  float rx = 0, ry = 0;  // the root in its texel
  float dx = 0, dy = 1;  // its way, unit
  float inv_length = 0, bend = 0, width = 0, lift = 0;
  Lab colour;
};
}  // namespace

void grow_blades(Marks& marks, const Structure& s, const Plane& where, int scale, uint32_t seed) {
  const int tw = s.grain.l.w, th = s.grain.l.h, w = tw * scale, h = th * scale;
  const Plane l = shrunk(s.drawing.l, scale), a = shrunk(s.drawing.a, scale),
              b = shrunk(s.drawing.b, scale);
  std::vector<Blade> blades(l.v.size() * kBlades);
  for (size_t t = 0; t < l.v.size(); ++t) {
    const Lab own = Lab{l.v[t], a.v[t], b.v[t]} + s.grain.get(t);
    for (size_t k = 0; k < kBlades; ++k) {
      const auto roll = [&](int what) {
        return hashed(static_cast<int>(t * kBlades + k), what, seed + 90);
      };
      Blade& q = blades[t * kBlades + k];
      q.rx = roll(0), q.ry = roll(1);
      if (roll(9) >= 1.5f * where.v[t] - 0.3f) {
        q.width = 0;
        continue;
      }
      // A point in the unit disc is a way without a transcendental; most lean up the picture.
      float x = 2 * roll(2) - 1, y = 2 * roll(3) - 1.35f;
      const float n = std::sqrt(x * x + y * y) + 1e-4f;
      q.dx = x / n, q.dy = y / n;
      q.inv_length = 1.0f / (1.3f + 1.5f * roll(4));
      q.bend = 1.1f * (roll(5) - 0.5f);
      q.width = 0.15f + 0.13f * roll(6);
      q.lift = 0.45f * roll(7) + 2.2f * own.l;
      q.colour = own;
      q.colour.l += 0.05f * (roll(8) - 0.5f);
    }
  }
  core::parallel_bands(static_cast<size_t>(h), [&](size_t lo, size_t hi) {
    for (int y = static_cast<int>(lo); y < static_cast<int>(hi); ++y)
      for (int x = 0; x < w; ++x) {
        const size_t at = marks.height.index(x, y);
        Lab sum{0, 0, 0};
        float rise = 0, ridge = 0, share = 0;
        for (int sample = 0; sample < 4; ++sample) {
          const float px = (static_cast<float>(x) + 0.25f + 0.5f * static_cast<float>(sample & 1)) /
                           static_cast<float>(scale);
          const float py =
              (static_cast<float>(y) + 0.25f + 0.5f * static_cast<float>(sample >> 1)) /
              static_cast<float>(scale);
          const int cx = static_cast<int>(px), cy = static_cast<int>(py);
          float top = -1e9f, along = 0, side = 0;
          const Blade* over = nullptr;
          for (int j = -kReach; j <= kReach; ++j)
            for (int i = -kReach; i <= kReach; ++i) {
              const Blade* q = &blades[l.index(wrap(cx + i, tw), wrap(cy + j, th)) * kBlades];
              for (int k = 0; k < kBlades; ++k, ++q) {
                const float ox = px - static_cast<float>(cx + i) - q->rx,
                            oy = py - static_cast<float>(cy + j) - q->ry;
                const float t = (ox * q->dx + oy * q->dy) * q->inv_length;
                if (t < 0 || t > 1) continue;
                const float lift = q->lift + 0.35f * t;
                if (lift <= top) continue;
                const float off = oy * q->dx - ox * q->dy - q->bend * t * t;
                const float half = q->width * (1 - t * t);
                if (std::fabs(off) >= half) continue;
                top = lift, over = q, along = t, side = off / q->width;
              }
            }
          if (over == nullptr) continue;
          Lab c = over->colour;
          // Dark at the root, a crease down the middle, one side to the light.
          c.l += -0.11f * (1 - along) * (1 - along) + 0.045f * along - 0.05f * side;
          sum = sum + c;
          rise += 0.5f * (over->lift + 0.35f * along) - 0.22f * side * side;
          ridge += side;
          share += 0.25f;
        }
        if (share <= 0) continue;
        const Lab under = s.drawing.get(at) + marks.colour.get(at);
        const Lab mixed = sum * 0.25f + under * (1 - share);
        marks.colour.set(at, mixed - s.drawing.get(at));
        marks.height.v[at] = rise * 0.25f + marks.height.v[at] * (1 - share) * 0.3f;
        marks.fine.v[at] = 0.25f * ridge;
        marks.lamp.v[at] *= 0.35f;
      }
  });
}

}  // namespace ge::blueprint
