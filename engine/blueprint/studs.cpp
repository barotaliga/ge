// Studs found and stamped (studs.hpp).
//
// ge:summary The painter's rivet as a template: normalised correlation, a least squares fit, a
// ge:summary stamp
// ge:keywords stud rivet dome template correlation inpaint stamp blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/studs.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ge::blueprint {
namespace {

constexpr std::array<float, 4> kRadii = {1.5f, 1.9f, 2.4f, 3.0f};
constexpr std::array<Point, 3> kLamps = {{{0.0f, 1.0f}, {0.6f, 0.8f}, {-0.6f, 0.8f}}};
constexpr float kSure = 0.80f;   // likeness enough by itself
constexpr float kAmong = 0.66f;  // enough among others of its size
constexpr float kLeastLight = 0.05f;
constexpr float kShadow = 3.0f;  // how far the shadow runs, radii

// The light on the painter's rivet at u, v (radii from its middle): 0 is a flat face. A cap lit
// on the side to the lamp, dark all around and under it, and a narrower shadow running off.
float painted(float u, float v, Point lamp) {
  const float down = u * lamp.x + v * lamp.y, side = std::fabs(v * lamp.x - u * lamp.y);
  if (u * u + v * v < 1) {
    const float off = down + 0.42f;
    return mix(0.7f, -1.0f, ramp(0.30f, 0.95f, std::sqrt(off * off + side * side)));
  }
  if (down < 0) return 0;
  return -0.65f * (1 - ramp(0.45f, 0.85f, side)) * (1 - ramp(0.8f, kShadow, down));
}

struct Window {
  int near = 0, far = 0;     // texels from the middle, against and along the lamp
  std::vector<float> want;   // the pattern, mean 0 and length 1
  std::vector<float> plain;  // as painted
};

Window window_of(float r, Point lamp, float ox, float oy) {
  Window w;
  w.near = static_cast<int>(std::ceil(r + 0.9f));
  w.far = static_cast<int>(std::ceil(r * 2.2f));
  float mean = 0;
  for (int y = -w.near; y <= w.far; ++y)
    for (int x = -w.near; x <= w.near; ++x) {
      float sum = 0;
      for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
          sum += painted((static_cast<float>(x) + 0.25f * static_cast<float>(i) - 0.375f - ox) / r,
                         (static_cast<float>(y) + 0.25f * static_cast<float>(j) - 0.375f - oy) / r,
                         lamp);
      w.plain.push_back(sum / 16);
      mean += sum / 16;
    }
  mean /= static_cast<float>(w.plain.size());
  float size = 0;
  for (const float p : w.plain) size += (p - mean) * (p - mean);
  size = 1.0f / std::sqrt(size);
  for (const float p : w.plain) w.want.push_back((p - mean) * size);
  return w;
}

float apart(float a, float b, int n) {
  const float d = std::fabs(a - b);
  return std::min(d, static_cast<float>(n) - d);
}

std::vector<Stud> search(const LabPlanes& p, Point lamp) {
  std::vector<Stud> found;
  const int w = p.l.w, h = p.l.h;
  for (const float r : kRadii)
    for (int half = 0; half < 4; ++half) {
      const float ox = 0.5f * static_cast<float>(half & 1),
                  oy = 0.5f * static_cast<float>(half >> 1);
      const Window win = window_of(r, lamp, ox, oy);
      const float count = static_cast<float>(win.want.size());
      for (int cy = 0; cy < h; ++cy)
        for (int cx = 0; cx < w; ++cx) {
          float sum = 0, square = 0, match = 0;
          size_t k = 0;
          for (int y = -win.near; y <= win.far; ++y)
            for (int x = -win.near; x <= win.near; ++x, ++k) {
              const float l = p.l.wrapped(cx + x, cy + y);
              sum += l, square += l * l, match += l * win.want[k];
            }
          const float spread = std::sqrt(std::max(1e-9f, square - sum * sum / count));
          const float likeness = match / spread;
          if (likeness < kAmong) continue;
          // The pattern's strength and the flat face under it, by least squares.
          float pm = 0, pp = 0;
          for (const float v : win.plain) pm += v, pp += v * v;
          pp -= pm * pm / count;
          const float light = match / std::sqrt(pp);
          if (light < kLeastLight) continue;
          found.push_back({static_cast<float>(cx) + 0.5f + ox,
                           static_cast<float>(cy) + 0.5f + oy,
                           r,
                           {(sum - light * pm) / count, 0, 0},
                           light,
                           likeness});
        }
    }
  std::sort(found.begin(), found.end(), [](const Stud& a, const Stud& b) {
    if (a.likeness != b.likeness) return a.likeness > b.likeness;
    return a.y != b.y ? a.y < b.y : a.x != b.x ? a.x < b.x : a.r < b.r;
  });
  std::vector<Stud> kept;
  for (const Stud& s : found) {
    const bool clear = std::none_of(kept.begin(), kept.end(), [&](const Stud& o) {
      const float dx = apart(s.x, o.x, w), dy = apart(s.y, o.y, h);
      return dx * dx + dy * dy < 1.2f * (s.r + o.r) * (s.r + o.r);
    });
    if (clear) kept.push_back(s);
  }
  // A faint one counts when others like it are about: rivets come in rows.
  std::vector<Stud> sure;
  for (const Stud& s : kept) {
    const auto alike = std::count_if(kept.begin(), kept.end(), [&](const Stud& o) {
      return o.likeness > kSure - 0.06f && std::fabs(o.r - s.r) < 0.6f &&
             o.light > 0.5f * s.light && o.light < 2 * s.light;
    });
    if (s.likeness > kSure || alike >= 2) sure.push_back(s);
  }
  return sure;
}

}  // namespace

Studs find_studs(const LabPlanes& source) {
  Studs best;
  float most = 0;
  for (const Point lamp : kLamps) {
    std::vector<Stud> found = search(source, lamp);
    float sum = 0;
    for (const Stud& s : found) sum += s.likeness - 0.5f;
    if (sum > most) most = sum, best = {std::move(found), lamp};
  }
  // Its paint: the hue of its own texels.
  for (Stud& s : best.all) {
    float a = 0, b = 0, n = 0;
    const int reach = static_cast<int>(std::ceil(s.r));
    const int cx = static_cast<int>(s.x), cy = static_cast<int>(s.y);
    for (int y = -reach; y <= reach; ++y)
      for (int x = -reach; x <= reach; ++x) {
        const float dx = static_cast<float>(cx + x) + 0.5f - s.x,
                    dy = static_cast<float>(cy + y) + 0.5f - s.y;
        if (dx * dx + dy * dy > s.r * s.r) continue;
        a += source.a.wrapped(cx + x, cy + y), b += source.b.wrapped(cx + x, cy + y), n += 1;
      }
    if (n > 0) s.paint.a = a / n, s.paint.b = b / n;
  }
  return best;
}

LabPlanes without_studs(const LabPlanes& source, const Studs& studs) {
  if (studs.all.empty()) return source;
  const int w = source.l.w, h = source.l.h;
  Plane keep(w, h, 1.0f);
  for (const Stud& s : studs.all)
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        float dx = static_cast<float>(x) + 0.5f - s.x, dy = static_cast<float>(y) + 0.5f - s.y;
        dx -= static_cast<float>(w) * std::floor(dx / static_cast<float>(w) + 0.5f);
        dy -= static_cast<float>(h) * std::floor(dy / static_cast<float>(h) + 0.5f);
        const float down = dx * studs.lamp.x + dy * studs.lamp.y,
                    side = std::fabs(dy * studs.lamp.x - dx * studs.lamp.y);
        if (dx * dx + dy * dy < (s.r + 0.6f) * (s.r + 0.6f) ||
            (down > 0 && down < kShadow * s.r && side < s.r))
          keep.v[keep.index(x, y)] = 0;
      }
  LabPlanes out = source;
  // What lies around a hole, near first: each pass looks wider for the texels still missing.
  Plane done = keep;
  for (const float reach : {1.0f, 2.0f, 4.0f, 9.0f}) {
    const Plane weight = blurred(keep, reach);
    Plane part[3] = {source.l, source.a, source.b};
    for (Plane& q : part) {
      for (size_t i = 0; i < q.v.size(); ++i) q.v[i] *= keep.v[i];
      q = blurred(q, reach);
    }
    for (size_t i = 0; i < done.v.size(); ++i)
      if (done.v[i] < 0.5f && weight.v[i] > 0.08f) {
        out.set(i, {part[0].v[i] / weight.v[i], part[1].v[i] / weight.v[i],
                    part[2].v[i] / weight.v[i]});
        done.v[i] = 1;
      }
  }
  return out;
}

void stamp_studs(LabPlanes& colour, Plane& dome, Plane& cover, const Studs& studs, int scale) {
  const int w = colour.l.w, h = colour.l.h;
  const float k = static_cast<float>(scale);
  for (const Stud& s : studs.all) {
    const float edge = 1.0f / (s.r * k);  // a pixel, radii
    const int reach = static_cast<int>(std::ceil(s.r * k * (kShadow + 0.2f)));
    const int cx = static_cast<int>(s.x * k), cy = static_cast<int>(s.y * k);
    for (int y = -reach; y <= reach; ++y)
      for (int x = -reach; x <= reach; ++x) {
        const float u = (static_cast<float>(cx + x) + 0.5f - s.x * k) * edge,
                    v = (static_cast<float>(cy + y) + 0.5f - s.y * k) * edge;
        const float far = std::sqrt(u * u + v * v);
        const size_t i = colour.l.index(wrap(cx + x, w), wrap(cy + y, h));
        const float in = 1 - ramp(1 - edge, 1 + edge, far);
        // The shadow, and the seam where the head meets the plate.
        const float seam = (1 - ramp(0.0f, 0.22f, std::fabs(far - 1.02f))) * 0.45f;
        const float fall = far < 1 ? 0.0f : painted(u, v, studs.lamp);
        Lab c = colour.get(i);
        const float ground = c.l;
        c.l += s.light * std::min(fall, -seam);
        if (in > 0) {
          const float light = painted(std::min(1.0f, 0.99f / std::max(far, 0.99f)) * u,
                                      std::min(1.0f, 0.99f / std::max(far, 0.99f)) * v, studs.lamp);
          const Lab head{mix(ground, s.paint.l, 0.6f) + s.light * light, mix(c.a, s.paint.a, 0.6f),
                         mix(c.b, s.paint.b, 0.6f)};
          c = c * (1 - in) + head * in;
          const float flat = far * far;
          dome.v[i] =
              std::max(dome.v[i], 0.55f * s.r * std::max(0.0f, 1 - flat * flat) + 0.12f * s.r * in);
          cover.v[i] = std::max(cover.v[i], in);
        }
        colour.set(i, c);
      }
  }
}

}  // namespace ge::blueprint
