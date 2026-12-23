// A picture's sides, its clear parts and its glow (picture.hpp).
//
// ge:summary The rim round what does not tile, colour carried under what is clear, masks grown
// ge:keywords picture rim pad clamp alpha dilate bleed mask glow emissive blueprint
// ge:skill textures
// ge:test tests/blueprint_picture_test.cpp
#include "blueprint/picture.hpp"

#include <algorithm>
#include <cmath>

#include "blueprint/flow.hpp"

namespace ge::blueprint {
namespace {
constexpr int kRim = 8;     // texels: further than the reader's finer layers and every blur reach
constexpr int kStep = 16;   // a side the reader takes as it is, without laying it out twice
constexpr int kSmall = 64;  // and no smaller than what it learnt on

struct Side {
  int from = 0, size = 0;  // where the picture starts on the sheet, and the sheet's size
};
Side side_of(int n, bool tiles) {
  if (tiles) return {0, n};
  const int size = std::max(kSmall, (n + 2 * kRim + kStep - 1) / kStep * kStep);
  return {(size - n) / 2, size};
}

// A texel of the picture for a place on its sheet: its last one beyond a side that ends.
int texel_at(int at, Side s, int n) { return std::clamp(at - s.from, 0, n - 1); }

// The colour of the seen texels carried outward, a ring at a time, until every clear one has one.
void carry_colour(LabPlanes& p, const Plane& seen) {
  const int w = seen.w, h = seen.h;
  std::vector<uint8_t> has(seen.v.size());
  std::vector<size_t> left;
  for (size_t i = 0; i < has.size(); ++i) {
    has[i] = seen.v[i] > 0;
    if (has[i] == 0) left.push_back(i);
  }
  std::vector<std::pair<size_t, Lab>> ring;
  while (!left.empty()) {
    ring.clear();
    std::vector<size_t> rest;
    for (const size_t i : left) {
      const int x = static_cast<int>(i) % w, y = static_cast<int>(i) / w;
      Lab sum;
      int n = 0;
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
          const size_t j = seen.index(wrap(x + dx, w), wrap(y + dy, h));
          if (has[j] != 0) sum = sum + p.get(j), ++n;
        }
      if (n > 0)
        ring.emplace_back(i, sum * (1.0f / static_cast<float>(n)));
      else
        rest.push_back(i);
    }
    if (ring.empty()) return;  // nothing of it is seen
    for (const auto& [i, colour] : ring) p.set(i, colour), has[i] = 1;
    left.swap(rest);
  }
}

Plane cropped(const Plane& p, int x0, int y0, int w, int h) {
  Plane out(w, h);
  for (int y = 0; y < h; ++y) std::copy_n(&p.v[p.index(x0, y0 + y)], w, &out.v[out.index(0, y)]);
  return out;
}
}  // namespace

Plane grown_mask(const Plane& mask, int scale) {
  const bool hard =
      std::all_of(mask.v.begin(), mask.v.end(), [](float v) { return v <= 0 || v >= 1; });
  if (std::all_of(mask.v.begin(), mask.v.end(), [&](float v) { return v == mask.v[0]; }))
    return Plane(mask.w * scale, mask.h * scale, mask.v[0]);
  LabPlanes drawn;
  drawn.l = grown(mask, scale);
  drawn.a = drawn.b = Plane(drawn.l.w, drawn.l.h);
  redraw_lines(drawn, scale);
  for (float& v : drawn.l.v) v = hard ? ramp(0.35f, 0.65f, v) : clamp01(v);
  return std::move(drawn.l);
}

MapSet grow_picture(const std::vector<uint8_t>& rgba, int w, int h, const PictureOptions& o,
                    const std::vector<uint8_t>& glow) {
  const Side across = side_of(w, o.tiles_x), down = side_of(h, o.tiles_y);
  const LabPlanes given = planes_of(rgba, w, h);
  LabPlanes sheet(across.size, down.size);
  Plane seen(across.size, down.size, 1), shines(across.size, down.size);
  for (int y = 0; y < down.size; ++y)
    for (int x = 0; x < across.size; ++x) {
      const size_t to = seen.index(x, y),
                   from = given.l.index(texel_at(x, across, w), texel_at(y, down, h));
      sheet.set(to, given.get(from));
      if (o.cut) seen.v[to] = static_cast<float>(rgba[4 * from + 3]) / 255.0f;
      if (!glow.empty()) shines.v[to] = static_cast<float>(glow[from]) / 255.0f;
    }
  if (o.cut) carry_colour(sheet, seen);

  Grown g = grow(sheet, o.grow);
  const int k = o.grow.scale, x0 = across.from * k, y0 = down.from * k;
  const auto crop = [&](const Plane& p) { return cropped(p, x0, y0, w * k, h * k); };
  if (g.w != w * k || g.h != h * k) {
    std::vector<float> normal(3 * static_cast<size_t>(w * k) * static_cast<size_t>(h * k));
    for (int y = 0; y < h * k; ++y)
      std::copy_n(&g.normal[3 * g.height.index(x0, y0 + y)], 3 * w * k,
                  &normal[3 * static_cast<size_t>(y) * static_cast<size_t>(w * k)]);
    g.normal = std::move(normal);
    for (Plane* p :
         {&g.colour.l, &g.colour.a, &g.colour.b, &g.height, &g.rough, &g.metal, &g.occlusion})
      *p = crop(*p);
    g.w = w * k, g.h = h * k;
  }
  MapSet m = pack(g);
  if (o.cut) {
    const Plane alpha = crop(grown_mask(seen, k));
    for (size_t i = 0; i < alpha.v.size(); ++i)
      m.colour[4 * i + 3] = static_cast<uint8_t>(std::lround(255.0f * alpha.v[i]));
  }
  if (!glow.empty()) {
    const Plane share = crop(grown_mask(shines, k));
    m.glow.resize(m.colour.size());
    for (size_t i = 0; i < share.v.size(); ++i) {
      const Rgb c = rgb_of(g.colour.get(i));
      uint8_t* q = &m.glow[4 * i];
      q[0] = to_srgb(c.r * share.v[i]), q[1] = to_srgb(c.g * share.v[i]),
      q[2] = to_srgb(c.b * share.v[i]), q[3] = 255;
    }
  }
  return m;
}

}  // namespace ge::blueprint
