// One painted texture (painter.hpp): the scene, the lamp, the shrink, the palette.
//
// ge:summary Composes a scene, lights it as an artist would, shrinks and palettises it
// ge:keywords painter scene lamp shadow occlusion highlight shrink palette dither ordered diffusion
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include "blueprint/painter/painter.hpp"

#include <algorithm>
#include <cmath>

#include "blueprint/painter/motifs.hpp"
#include "core/libm/libm.hpp"

namespace ge::blueprint::painter {

namespace {

float cube_root(float x) { return static_cast<float>(core::libm::cbrt(static_cast<double>(x))); }

void any_floor(Scene& s) {
  const Kind k = any_hard_kind(s.d);
  s.e.dress(box_of(kTile, 0), k == Kind::metal && s.d.chance(0.3f) ? painted_metal(s.d, s.mood)
                                                                   : coat_of(s.d, k, s.mood));
}

Rect somewhere(Scene& s, float lo, float hi) {
  const float w = s.d.size(lo, hi), h = s.d.chance(0.5f) ? w : s.d.size(lo, hi);
  const float x = s.d.chance(0.5f) ? 0.5f * (kTexels - w) : s.d.in(0, kTexels - w),
              y = s.d.chance(0.5f) ? 0.5f * (kTexels - h) : s.d.in(0, kTexels - h);
  return s.snap(Rect{x, y, x + w, y + h});
}

void compose(Scene& s) {
  Dice& d = s.d;
  if (d.chance(0.13f)) {
    s.on_grid = s.on_grid || d.chance(0.9f);  // such walls are drawn a texel at a time
    electronics(s, kTile);
    if (d.chance(0.35f)) stains(s);
    return;
  }
  const float u = d.unit();
  if (u < 0.22f) {
    any_floor(s);
    panels(s, kTile, d.whole(1, 4));
  } else if (u < 0.40f) {
    masonry(s);
  } else if (u < 0.45f) {
    planks(s);
  } else if (u < 0.57f) {
    nuggets(s);
  } else if (u < 0.63f) {
    rock(s);
  } else if (u < 0.70f) {
    any_floor(s);
    if (d.chance(0.3f)) some_cables(s, 2, 14, 0.6f, 2.5f);
    clutter(s, kTile, d.whole(12, 60));
    if (d.chance(0.25f)) some_cables(s, 1, 8, 0.5f, 2.0f);
  } else if (u < 0.78f) {
    s.on_grid = s.on_grid || d.chance(0.6f);
    machine(s);
  } else if (u < 0.86f) {
    if (d.chance(0.4f))
      rock(s);
    else
      any_floor(s);
    const Coat c = coat_of(d, d.chance(0.35f) ? Kind::fluid : any_hard_kind(d), s.mood);
    const int n = d.chance(0.6f) ? 1 : d.whole(2, 4);  // one large, or a row of them
    const float w = static_cast<float>(kTexels) / static_cast<float>(n);
    const Dice before = d;
    for (int i = 0; i < n; ++i) {
      if (n > 1) d = before;
      carving(s,
              {static_cast<float>(i) * w, n > 1 ? 8.0f : 0.0f, static_cast<float>(i + 1) * w,
               n > 1 ? 8 + w : static_cast<float>(kTexels)},
              c);
    }
  } else if (u < 0.90f) {
    any_floor(s);
    pipes(s, kTile);
  } else if (u < 0.93f) {
    scales(s);
  } else {
    any_floor(s);
    if (d.chance(0.4f)) crosshatch(s);
    if (d.chance(0.4f)) dents(s, d.whole(4, 90));
    if (d.chance(0.5f)) {  // a field of rivets
      const int n = d.whole(1, 9), m = d.whole(1, 9);
      const float nx = kTexels / static_cast<float>(n), ny = kTexels / static_cast<float>(m),
                  r = std::min(std::min(nx, ny) * 0.4f, d.size(0.6f, 6.0f));
      const Coat c = coat_of(d, Kind::metal, s.mood);
      const bool own = d.chance(0.5f);
      for (int j = 0; j < m; ++j)
        for (int i = 0; i < n; ++i)
          rivet(s, s.snap((static_cast<float>(i) + 0.5f) * nx),
                s.snap((static_cast<float>(j) + 0.5f) * ny), r, own ? &c : nullptr);
    }
  }
  // Something set into it.
  if (d.chance(0.3f)) {
    const Rect r = somewhere(s, 8, 48);
    const float v = d.unit();
    if (v < 0.2f)
      emblem(s, r, d.chance(0.6f));
    else if (v < 0.4f)
      some_letters(s, r, 14, 0.6f);
    else if (v < 0.52f)
      lamp(s, r);
    else if (v < 0.62f)
      screen(s, r);
    else if (v < 0.72f)
      grille(s, r);
    else if (v < 0.82f)
      disc(s, r);
    else if (v < 0.92f)
      panels(s, r, 1);
    else
      some_cables(s, 1, 4, 0.6f, 2.0f);
  }
  if (d.chance(0.15f)) rivet_frame(s, kTile);
  if (d.chance(0.08f)) cracks(s);
  if (d.chance(0.15f)) dents(s, d.whole(2, 20));
  if (d.chance(0.35f)) stains(s);
}

// The cube root of the light on every point, 1 on a flat face in the open.
Plane lamp_on(Scene& s) {
  Dice& d = s.d;
  const Easel& e = s.e;
  const int n = kSide;
  const float lx = d.chance(0.6f) ? d.in(-0.75f, 0.0f) : d.in(-0.75f, 0.75f),
              ly = -d.in(0.35f, 0.95f), lz = d.in(0.45f, 1.1f);
  const float len = std::sqrt(lx * lx + ly * ly + lz * lz), nx = lx / len, ny = ly / len,
              nz = lz / len;
  const float ambient = d.in(0.2f, 0.6f), hollow = d.chance(0.8f) ? d.in(0.15f, 1.3f) : 0,
              cast = d.chance(0.6f) ? d.in(0.3f, 1.0f) : 0;
  const float crest = d.chance(0.5f) ? d.in(0.1f, 0.9f) : 0, gleam = d.in(0.0f, 1.2f),
              relief = d.in(0.6f, 1.5f);
  const float reach = d.size(0.6f, 3.0f);
  const Plane wide = grown(blurred(shrunk(e.z, 4), reach * kFine / 4), 4);
  // Shadows, marched towards the lamp on every second point.
  const int half = n / 2;
  Plane shade(half, half, 0.0f);
  if (cast > 0) {
    const float flat = std::sqrt(nx * nx + ny * ny), sx = nx / flat, sy = ny / flat,
                rise = nz / flat / relief;
    const int steps = 14;
    for (int y = 0; y < half; ++y)
      for (int x = 0; x < half; ++x) {
        const float z0 = e.z.at(2 * x, 2 * y);
        float most = 0;
        for (int k = 1; k <= steps; ++k) {
          const float t = static_cast<float>(k) * 0.4f;  // texels
          const int px = (2 * x + static_cast<int>(std::floor(sx * t * kFine))) & (n - 1),
                    py = (2 * y + static_cast<int>(std::floor(sy * t * kFine))) & (n - 1);
          most = std::max(most, e.z.at(px, py) - z0 - t * rise);
        }
        shade.at(x, y) = clamp01(most * 3);
      }
    shade = blurred(shade, 1.0f);
  }
  Plane out(n, n);
  const float hx = nx, hy = ny, hz = nz + 1, hl = std::sqrt(hx * hx + hy * hy + hz * hz);
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) {
      const size_t i = static_cast<size_t>(y) * kSide + static_cast<size_t>(x);
      const float gx =
          (e.z.at((x + 1) & (n - 1), y) - e.z.at((x - 1) & (n - 1), y)) * 0.5f * kFine * relief;
      const float gy =
          (e.z.at(x, (y + 1) & (n - 1)) - e.z.at(x, (y - 1) & (n - 1))) * 0.5f * kFine * relief;
      const float inv = 1 / std::sqrt(gx * gx + gy * gy + 1);
      const float dark = cast * shade.at(x / 2, y / 2);
      const float lam = std::max(0.0f, (-gx * nx - gy * ny + nz) * inv) / nz * (1 - dark);
      const float sunk = wide.v[i] - e.z.v[i];
      const float open = 1 / (1 + hollow * std::max(0.0f, sunk) * 1.5f);
      float k = (ambient + (1 - ambient) * lam) * open *
                (1 + crest * std::min(1.0f, std::max(0.0f, -sunk)));
      const float h = std::max(0.0f, (-gx * hx - gy * hy + hz) * inv / hl), flat = hz / hl;
      const float gloss = 1 - e.rough.v[i];
      const auto lobe = [&](float c) {
        const float c2 = c * c, c4 = c2 * c2;
        return c4 * c4 * c4 * c4;
      };
      k += gleam * gloss * (0.4f + 1.6f * e.metal.v[i]) * std::max(0.0f, lobe(h) - lobe(flat)) *
           (1 - dark);
      k = mix(std::clamp(k, 0.03f, 4.5f), 1.0f, clamp01(e.shine.v[i]));
      out.v[i] = cube_root(k);
    }
  return out;
}

struct Palette {
  std::vector<Lab> colours;
  size_t nearest(Lab c) const {
    size_t best = 0;
    float least = 1e9f;
    for (size_t i = 0; i < colours.size(); ++i) {
      const Lab e = colours[i] - c;
      const float far = e.l * e.l + 2 * (e.a * e.a + e.b * e.b);
      if (far < least) least = far, best = i;
    }
    return best;
  }
};

// Sixteen ramps from black. A palette is made for its art, so most are led by the colours this
// picture has, the one served worst first; the rest are of anything.
Palette make_palette(Dice& d, const LabPlanes& small) {
  Palette p;
  const int own = d.whole(5, 12);
  std::vector<Lab> seen(200);
  std::vector<float> missed(seen.size(), 1e9f);
  for (Lab& c : seen) c = small.get(static_cast<size_t>(d.whole(0, kTexels * kTexels - 1)));
  // Two colours lie on one ramp when they differ by lightness alone.
  const auto apart = [](Lab x, Lab y) {
    const float k = (x.l + 0.05f) / (y.l + 0.05f), a = x.a - y.a * k, b = x.b - y.b * k;
    return a * a + b * b;
  };
  for (int r = 0; r < 16; ++r) {
    Lab top;
    if (r < own) {
      const size_t at =
          static_cast<size_t>(std::max_element(missed.begin(), missed.end()) - missed.begin());
      const Lab c = seen[at];
      const float k = d.in(0.75f, 1.0f) / std::max(0.1f, c.l), keep = d.in(0.8f, 1.1f);
      top = Lab{c.l * k, c.a * k * keep, c.b * k * keep};
      for (size_t i = 0; i < seen.size(); ++i) missed[i] = std::min(missed[i], apart(seen[i], c));
    } else {
      top = paint({d.in(0.55f, 1.0f), d.chance(0.25f) ? 0 : d.in(0.0f, 0.2f), d.in(0, 360)});
    }
    const float bend = d.in(-0.03f, 0.03f);
    for (int i = 0; i < 16; ++i) {
      const float t = static_cast<float>(i + (r == 0 ? 0 : 1)) / 16.0f;
      p.colours.push_back(
          Lab{top.l * (0.08f + 0.92f * t), top.a * t, top.b * t + bend * t * (1 - t)});
    }
  }
  return p;
}

void palettise(Dice& d, LabPlanes& small) {
  const Palette p = make_palette(d, small);
  const int mode = d.whole(0, 7);  // 0..4 plain, 5 ordered, 6..7 diffused
  const float how = d.in(0.4f, 1.0f);
  static constexpr int kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  LabPlanes owed(kTexels, kTexels);
  for (int y = 0; y < kTexels; ++y)
    for (int x = 0; x < kTexels; ++x) {
      const size_t i = small.l.index(x, y);
      Lab c = small.get(i);
      if (mode == 5)
        c.l += how * 0.045f * (static_cast<float>(kBayer[(y & 3) * 4 + (x & 3)]) / 15.0f - 0.5f);
      if (mode >= 6) c = c + owed.get(i);
      const Lab q = p.colours[p.nearest(c)];
      small.set(i, q);
      if (mode < 6) continue;
      Lab e = (c - q) * how;
      e.a *= 0.4f, e.b *= 0.4f;  // hue owed in full comes out as confetti
      const auto owe = [&](int dx, int dy, float w) {
        const int u = (x + dx) & (kTexels - 1);
        if (y + dy >= kTexels) return;
        const size_t k = owed.l.index(u, y + dy);
        owed.set(k, owed.get(k) + e * w);
      };
      owe(1, 0, 7 / 16.0f), owe(-1, 1, 3 / 16.0f), owe(0, 1, 5 / 16.0f), owe(1, 1, 1 / 16.0f);
    }
}

LabPlanes made_small(Dice& d, const LabPlanes& lit) {
  LabPlanes out(kTexels, kTexels);
  // A full average, or a sharper one of the middle of each texel.
  const int skip = d.chance(0.6f) ? 0 : d.whole(1, 3), n = kFine - 2 * skip;
  const float share = 1.0f / static_cast<float>(n * n);
  for (int y = 0; y < kTexels; ++y)
    for (int x = 0; x < kTexels; ++x) {
      Lab sum;
      for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
          sum = sum + lit.get(lit.l.index(x * kFine + skip + i, y * kFine + skip + j));
      out.set(out.l.index(x, y), sum * share);
    }
  if (d.chance(0.45f)) {  // sharpened
    const float how = d.in(0.2f, 1.0f);
    for (Plane* p : {&out.l, &out.a, &out.b}) {
      const Plane soft = blurred(*p, 0.8f);
      for (size_t i = 0; i < p->v.size(); ++i) p->v[i] += how * (p->v[i] - soft.v[i]);
    }
  }
  // The speckle painters lay over everything: a texel's own, and no part of the surface.
  const float speck = d.chance(0.6f) ? d.size(0.004f, 0.045f) : 0.0f,
              tint = speck * d.in(0.0f, 0.4f);
  for (size_t i = 0; i < out.l.v.size(); ++i) {
    const auto odd = [&] {
      const float a = d.unit(), b = d.unit(), e = d.unit();
      return a + b + e - 1.5f;
    };
    Lab c = out.get(i);
    c.l += 2 * speck * odd(), c.a += 2 * tint * odd(), c.b += 2 * tint * odd();
    c.l = std::clamp(c.l, 0.0f, 1.0f);
    out.set(i, c);
  }
  return out;
}

}  // namespace

Painted paint_one(uint32_t seed) {
  Scene s(seed);
  compose(s);
  Painted out;
  out.light = lamp_on(s);
  Easel& e = s.e;
  out.lit = LabPlanes(kSide, kSide);
  for (size_t i = 0; i < out.light.v.size(); ++i) {
    Lab c = e.colour.get(i) * out.light.v[i];
    if (c.l > 1) c = Lab{1, c.a / c.l, c.b / c.l};
    c.l = std::max(c.l, 0.0f);
    out.lit.set(i, c);
  }
  out.small = made_small(s.d, out.lit);
  if (s.d.chance(0.75f)) palettise(s.d, out.small);
  out.kind.assign(static_cast<size_t>(kTexels) * kTexels, 0);
  for (int y = 0; y < kTexels; ++y)
    for (int x = 0; x < kTexels; ++x) {
      int votes[static_cast<size_t>(Kind::count)] = {};
      for (int j = 1; j < kFine; j += 2)
        for (int i = 1; i < kFine; i += 2)
          ++votes[e.kind[static_cast<size_t>(y * kFine + j) * kSide +
                         static_cast<size_t>(x * kFine + i)]];
      out.kind[static_cast<size_t>(y) * kTexels + static_cast<size_t>(x)] = static_cast<uint8_t>(
          std::max_element(std::begin(votes), std::end(votes)) - std::begin(votes));
    }
  out.height = std::move(e.z), out.rough = std::move(e.rough), out.metal = std::move(e.metal);
  return out;
}

}  // namespace ge::blueprint::painter
