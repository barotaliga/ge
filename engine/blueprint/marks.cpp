// The marks' drawing (marks.hpp).
//
// ge:summary A soft Voronoi of the grain's texels, warped and stretched, and shaped fine noise
// ge:keywords marks voronoi flakes warp anisotropic value-noise pits scratches blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/marks.hpp"

#include <algorithm>
#include <cmath>

#include "blueprint/strokes.hpp"
#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {
size_t n_of(int i) { return static_cast<size_t>(i); }

struct Two {
  float x, y;
};
}  // namespace

float hashed(int x, int y, uint32_t seed) {
  uint32_t h = static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(y) * 0x85EBCA77u ^
               seed * 0xC2B2AE3Du;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  h *= 0x297A2D39u;
  h ^= h >> 15;
  return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

float lattice_noise(float x, float y, int w, int h, uint32_t seed) {
  const float fx = std::floor(x), fy = std::floor(y);
  float u = x - fx, v = y - fy;
  u = u * u * (3 - 2 * u);
  v = v * v * (3 - 2 * v);
  const int x0 = wrap(static_cast<int>(fx), w), y0 = wrap(static_cast<int>(fy), h);
  const int x1 = x0 + 1 == w ? 0 : x0 + 1, y1 = y0 + 1 == h ? 0 : y0 + 1;
  const float a = mix(hashed(x0, y0, seed), hashed(x1, y0, seed), u);
  const float b = mix(hashed(x0, y1, seed), hashed(x1, y1, seed), u);
  return 2.0f * mix(a, b, v) - 1.0f;
}

Marks grow_marks(const Structure& s, const Makeup& m, int scale, uint32_t seed) {
  const int tw = s.grain.l.w, th = s.grain.l.h, w = tw * scale, h = th * scale;
  const Habit& kind = habit_of(m.kind == Kind::grass ? Kind::dirt : m.kind);  // what blades lie on
  static constexpr Habit kRust{.ragged = 0.8f,
                               .crisp = 11,
                               .fine = 1.0f,
                               .pits = 0.5f,
                               .facet = 0.3f,
                               .lamp = 0.08f,
                               .flake_relief = 2.4f,
                               .fine_relief = 2.4f,
                               .rough = 0.92f,
                               .rough_swing = 0.1f};
  static constexpr Habit kGrowth{.ragged = 0.5f,
                                 .crisp = 9,
                                 .fine = 1.0f,
                                 .pits = -0.8f,
                                 .facet = 0.2f,
                                 .lamp = 0.07f,
                                 .flake_relief = 1.6f,
                                 .fine_relief = 2.2f,
                                 .rough = 0.95f,
                                 .rough_swing = 0};
  Marks out{LabPlanes(w, h), Plane(w, h), Plane(w, h), Plane(w, h), Plane(w, h)};
  const Plane rust = grown(m.rust, scale), growth = grown(m.growth, scale),
              noise = grown(s.noise, scale);
  // Where each texel's flake sits.
  std::vector<Two> seat(n_of(tw) * n_of(th));
  for (int y = 0; y < th; ++y)
    for (int x = 0; x < tw; ++x)
      seat[n_of(y * tw + x)] = {0.5f + 0.62f * (hashed(x, y, seed + 11) - 0.5f),
                                0.5f + 0.62f * (hashed(x, y, seed + 12) - 0.5f)};
  const float inv = 1.0f / static_cast<float>(scale);
  core::parallel_bands(n_of(h), [&](size_t lo, size_t hi) {
    for (size_t yy = lo; yy < hi; ++yy)
      for (int x = 0; x < w; ++x) {
        const size_t at = yy * n_of(w) + n_of(x);
        const float px = (static_cast<float>(x) + 0.5f) * inv,
                    py = (static_cast<float>(yy) + 0.5f) * inv;
        const int cx0 = static_cast<int>(px), cy0 = static_cast<int>(py);
        const size_t texel = n_of(cy0 * tw + cx0);
        // The habit here: the kind's, going over to the crust's and the growth's.
        const float r = rust.v[at], g = growth.v[at] * (1 - r);
        const auto of = [&](float Habit::*f) {
          return kind.*f * (1 - r - g) + kRust.*f * r + kGrowth.*f * g;
        };
        const float ragged = of(&Habit::ragged), crisp = of(&Habit::crisp),
                    stretch = of(&Habit::stretch);
        const float pits = of(&Habit::pits), fibre = of(&Habit::fibre);
        // The way strays by two octaves, so outlines are ragged at every size.
        const auto n = [&](float f, uint32_t k) {
          return lattice_noise(px * f, py * f, static_cast<int>(static_cast<float>(tw) * f),
                               static_cast<int>(static_cast<float>(th) * f), seed + k);
        };
        const float wx = ragged * (0.8f * n(1, 1) + 0.7f * n(3, 2)),
                    wy = ragged * (0.8f * n(1, 3) + 0.7f * n(3, 4));
        const float qx = px + wx, qy = py + wy;
        const float ax = m.fibre_x.v[texel], ay = m.fibre_y.v[texel];
        const int cx = static_cast<int>(std::floor(qx)), cy = static_cast<int>(std::floor(qy));
        const int reach = stretch > 1.5f ? 2 : 1;
        float best = 1e9f, next = 1e9f, d2[25];
        size_t id[25];
        Two away[25];
        int count = 0;
        for (int j = -reach; j <= reach; ++j)
          for (int i = -reach; i <= reach; ++i) {
            const size_t t = n_of(wrap(cy + j, th) * tw + wrap(cx + i, tw));
            const float dx = static_cast<float>(cx + i) + seat[t].x - qx,
                        dy = static_cast<float>(cy + j) + seat[t].y - qy;
            const float along = dx * ax + dy * ay, side = dy * ax - dx * ay;
            const float d = along * along / stretch + side * side * stretch;
            d2[count] = d;
            away[count] = {-dx, -dy};
            id[count++] = t;
            if (d < best)
              next = best, best = d;
            else if (d < next)
              next = d;
          }
        float sum = 0, lean = 0;
        Lab c{0, 0, 0};
        for (int k = 0; k < count; ++k) {
          const float e = crisp * (d2[k] - best);
          if (e > 7) continue;
          // exp(-e), near enough and the same everywhere.
          const float q0 = 1.0f / (1.0f + e * (1.0f + e * (0.5f + e * 0.25f)));
          sum += q0;
          const Lab v = s.grain.get(id[k]);
          // Each flake a plane tilted its own way about its seat.
          const int ix = static_cast<int>(id[k]);
          lean += q0 * ((hashed(ix, 5, seed) - 0.5f) * away[k].x +
                        (hashed(ix, 6, seed) - 0.5f) * away[k].y);
          c.l += q0 * v.l, c.a += q0 * v.a, c.b += q0 * v.b;
        }
        c = {c.l / sum, c.a / sum, c.b / sum};
        lean /= sum;
        const float rim = std::sqrt(next) - std::sqrt(best);  // 0 on a flake's edge
        // The fine grain: octaves above a texel, turned along the fibres where there are any.
        float f = 0;
        {
          float fx = px, fy = py;
          float amp = 0.62f;
          float even = 0, run = 0;
          static constexpr float kOct[3] = {2, 3, 4};
          for (int o = 0; o < 3; ++o) {
            if (kOct[o] * 2.0f > static_cast<float>(scale)) break;
            float v = n(kOct[o], 20 + static_cast<uint32_t>(o));
            // Pits and grit: one side of the noise sharpened to a point.
            const float peak = 1.0f - 2.2f * std::fabs(n(std::max(1.0f, kOct[o] - 1),
                                                         30 + static_cast<uint32_t>(o)));
            v = mix(v,
                    pits > 0 ? -std::max(0.0f, peak) * 1.6f + 0.35f
                             : std::max(0.0f, peak) * 1.6f - 0.35f,
                    std::fabs(pits) * 0.7f);
            even += amp * v;
            amp *= 0.7f;
          }
          if (fibre > 0.02f) {
            // Averaged a short way along the fibres: noise becomes strands.
            constexpr int kSteps = 6;
            for (int k = -kSteps; k <= kSteps; ++k) {
              const float t = static_cast<float>(k) * 0.33f;
              const float sx = fx + ax * t, sy = fy + ay * t;
              run += lattice_noise(sx * 4 + 40, sy * 4, tw * 4, th * 4, seed + 41) +
                     0.7f * lattice_noise(sx * 8, sy * 8, tw * 8, th * 8, seed + 42);
            }
            run *= 1.9f / static_cast<float>(2 * kSteps + 1);
          }
          f = mix(even, run, fibre);
        }
        const float size = noise.v[at];
        const float fine = of(&Habit::fine) * size * f * 2.3f;
        out.lamp.v[at] = of(&Habit::lamp);
        out.colour.set(at, {c.l + fine, c.a, c.b});
        out.fine.v[at] = f;
        // Scratches: the thin zero lines of long slanted noise, where another noise lets them run.
        float cut = 0;
        const float want = of(&Habit::scratches);
        if (want > 0.02f) {
          for (int k = 0; k < 2; ++k) {
            // Whole-number shears keep the tile's wrap.
            const float sx = k == 0 ? px * 0.25f : px * 2 + py,
                        sy = k == 0 ? py * 2 - px : py * 0.25f;
            const float line = lattice_noise(sx, sy, k == 0 ? std::max(1, tw / 4) : tw * 2,
                                             k == 0 ? th * 2 : std::max(1, th / 4),
                                             seed + 60 + static_cast<uint32_t>(k));
            const float here = n(0.25f, 62 + static_cast<uint32_t>(k));
            cut += (1.0f - ramp(0.0f, 0.10f, std::fabs(line))) * ramp(0.1f, 0.5f, here);
          }
          cut *= want;
        }
        out.cut.v[at] = cut;
        out.height.v[at] = of(&Habit::flake_relief) * c.l + of(&Habit::fine_relief) * fine +
                           of(&Habit::facet) * lean * ramp(0.004f, 0.03f, size) * 1.6f -
                           0.05f * cut +
                           0.25f * of(&Habit::flake_relief) * size * std::min(rim, 0.7f) *
                               std::max(0.0f, -pits) * 4.0f;
      }
  });
  if (m.kind == Kind::grass) grow_blades(out, s, m.blades, scale, seed);
  return out;
}

}  // namespace ge::blueprint
