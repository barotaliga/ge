// The flow and the redrawing (flow.hpp).
//
// ge:summary The structure tensor's minor axis, streamlines averaged, and min/max steps across them
// ge:keywords flow structure-tensor eigenvector streamline shock-filter laplacian blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/flow.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {
size_t n_of(int i) { return static_cast<size_t>(i); }

// Bilinear, wrapped, in pixel-centre coordinates.
struct Spot {
  size_t i[4];
  float k[4];
};
Spot spot(float x, float y, int w, int h) {
  const float fx = std::floor(x), fy = std::floor(y);
  const float u = x - fx, v = y - fy;
  const int x0 = wrap(static_cast<int>(fx), w), y0 = wrap(static_cast<int>(fy), h);
  const int x1 = x0 + 1 == w ? 0 : x0 + 1, y1 = y0 + 1 == h ? 0 : y0 + 1;
  return {{n_of(y0) * n_of(w) + n_of(x0), n_of(y0) * n_of(w) + n_of(x1),
           n_of(y1) * n_of(w) + n_of(x0), n_of(y1) * n_of(w) + n_of(x1)},
          {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v}};
}
float read(const Plane& p, const Spot& s) {
  return p.v[s.i[0]] * s.k[0] + p.v[s.i[1]] * s.k[1] + p.v[s.i[2]] * s.k[2] + p.v[s.i[3]] * s.k[3];
}

template <class F>
void each_row(int h, F&& f) {
  core::parallel_bands(n_of(h), [&](size_t lo, size_t hi) {
    for (size_t y = lo; y < hi; ++y) f(static_cast<int>(y));
  });
}

// Made things stand upright: a line that leans less than `lean` (a slope) is upright or level and
// only read a little wrong, as beside a corner or a glow. Between that and half as much again it
// is turned part of the way.
void settle_upright(Flow& f, float lean) {
  for (size_t i = 0; i < f.x.v.size(); ++i) {
    float& x = f.x.v[i];
    float& y = f.y.v[i];
    float& less = std::fabs(x) < std::fabs(y) ? x : y;
    const float more = std::fabs(x) < std::fabs(y) ? y : x;
    less *= ramp(lean, 1.5f * lean, std::fabs(less / more));
    const float n = std::sqrt(x * x + y * y);
    x /= n, y /= n;
  }
}

// Smoothing hardly moves the mean of a texel that lies on a line. Where the means do move, the line
// was none: a bar's end, a corner or a lamp is being pulled into what lies beside it, and `now`
// goes back to what was there `before`. A slanted line has stairs to lose, so its texels may move
// more.
void keep_true(const LabPlanes& before, LabPlanes& now, const Flow& f, int scale,
               const Redraw& how) {
  const Plane* was[] = {&before.l, &before.a, &before.b};
  Plane* is[] = {&now.l, &now.a, &now.b};
  Plane slant(f.x.w, f.x.h);
  for (size_t i = 0; i < slant.v.size(); ++i) slant.v[i] = 2 * std::fabs(f.x.v[i] * f.y.v[i]);
  slant = shrunk(slant, scale);
  Plane far(slant.w, slant.h);
  for (int c = 0; c < 3; ++c) {
    Plane d = *is[c];
    for (size_t i = 0; i < d.v.size(); ++i) d.v[i] -= was[c]->v[i];
    // A little wider than a texel: a dither smoothed away moves neighbours opposite ways.
    d = blurred(shrunk(d, scale), 0.45f);
    const float weight = c == 0 ? 1.0f : 4.0f;
    for (size_t i = 0; i < d.v.size(); ++i) far.v[i] += weight * d.v[i] * d.v[i];
  }
  for (size_t i = 0; i < far.v.size(); ++i) {
    const float off = how.off * mix(1.0f, how.stairs, ramp(0.3f, 0.8f, slant.v[i]));
    far.v[i] = ramp(off, 3 * off, std::sqrt(far.v[i]));
  }
  const Plane back = grown(far, scale);
  for (int c = 0; c < 3; ++c)
    for (size_t i = 0; i < back.v.size(); ++i)
      is[c]->v[i] = mix(is[c]->v[i], was[c]->v[i], back.v[i]);
}
}  // namespace

Flow flow_of(const LabPlanes& p, float near, float scale) {
  const int w = p.l.w, h = p.l.h;
  Plane xx(w, h), xy(w, h), yy(w, h);
  const Plane* planes[] = {&p.l, &p.a, &p.b};
  each_row(h, [&](int y) {
    for (int x = 0; x < w; ++x) {
      const size_t i = p.l.index(x, y);
      for (const Plane* q : planes) {
        const float a = q->wrapped(x - 1, y - 1), b = q->wrapped(x, y - 1),
                    c = q->wrapped(x + 1, y - 1), d = q->wrapped(x - 1, y),
                    e = q->wrapped(x + 1, y), f = q->wrapped(x - 1, y + 1),
                    g = q->wrapped(x, y + 1), k = q->wrapped(x + 1, y + 1);
        const float gx = 0.1875f * (c + k - a - f) * 0.5f + 0.3125f * (e - d);
        const float gy = 0.1875f * (f + k - a - c) * 0.5f + 0.3125f * (g - b);
        xx.v[i] += gx * gx;
        xy.v[i] += gx * gy;
        yy.v[i] += gy * gy;
      }
    }
  });
  xx = blurred(xx, near);
  xy = blurred(xy, near);
  yy = blurred(yy, near);
  Flow f{Plane(w, h), Plane(w, h), Plane(w, h), Plane(w, h)};
  each_row(h, [&](int y) {
    for (int x = 0; x < w; ++x) {
      const size_t i = p.l.index(x, y);
      const float a = xx.v[i], b = xy.v[i], c = yy.v[i];
      const float root = std::sqrt((a - c) * (a - c) + 4 * b * b);
      const float big = 0.5f * (a + c + root);
      // Across is the greater eigenvector; along is square to it.
      float ax = big - c, ay = b;
      if (a < c) ax = b, ay = big - a;
      const float n = std::sqrt(ax * ax + ay * ay);
      if (n > 1e-12f)
        f.x.v[i] = -ay / n, f.y.v[i] = ax / n;
      else
        f.x.v[i] = 1, f.y.v[i] = 0;
      f.sure.v[i] = root / (a + c + 1e-9f);
      f.slope.v[i] = std::sqrt(big) * scale;
    }
  });
  return f;
}

Plane lines_of(const LabPlanes& p, int scale) {
  const float k = static_cast<float>(scale);
  Plane line = flow_of(p, 1.4f * k, k).sure;
  for (float& v : line.v) v = ramp(0.3f, 0.65f, v);
  return line;
}

void redraw_lines(LabPlanes& p, int scale, const Redraw& how) {
  const int w = p.l.w, h = p.l.h;
  const float k = static_cast<float>(scale);
  const float low = how.least, high = 2.6f * low;
  Plane* planes[] = {&p.l, &p.a, &p.b};
  const LabPlanes first = p;
  for (int pass = 0; pass < how.passes; ++pass) {
    Flow f = flow_of(p, how.near * k, k);
    settle_upright(f, how.lean);
    const Plane line = lines_of(p, scale);
    LabPlanes out = p;
    Plane* to[] = {&out.l, &out.a, &out.b};
    // Half a texel a step: finer finds nothing new.
    const float stride = std::max(1.0f, 0.5f * k);
    const int steps = std::max(1, static_cast<int>(how.along * k / stride));
    each_row(h, [&](int y) {
      for (int x = 0; x < w; ++x) {
        const size_t i = p.l.index(x, y);
        const float amount = line.v[i] * ramp(low * 0.35f, high * 0.4f, f.slope.v[i]) *
                             ramp(0.25f, 0.7f, f.sure.v[i]);
        if (amount <= 0) continue;
        float sum[3] = {p.l.v[i], p.a.v[i], p.b.v[i]}, n = 1;
        float ahead[2] = {};  // the lightness each way along the line
        for (int side = -1; side <= 1; side += 2) {
          float px = static_cast<float>(x), py = static_cast<float>(y);
          const float sx = f.x.v[i] * static_cast<float>(side),
                      sy = f.y.v[i] * static_cast<float>(side);
          float tx = sx, ty = sy;
          const float sum_before = sum[0], n_before = n;
          for (int s = 1; s <= steps; ++s) {
            px += stride * tx;
            py += stride * ty;
            const Spot at = spot(px, py, w, h);
            const float g = 1.0f - static_cast<float>(s) / static_cast<float>(steps + 1);
            for (int c = 0; c < 3; ++c) sum[c] += g * read(*planes[c], at);
            n += g;
            // The next step's way, turned to go on forwards; a line that turns hard stops there,
            // and so does one that has bent too far from where it set out: a straight line is
            // followed far, a ring only a little.
            const size_t j = at.k[0] > 0.25f   ? at.i[0]
                             : at.k[1] > 0.25f ? at.i[1]
                             : at.k[2] > 0.25f ? at.i[2]
                                               : at.i[3];
            float nx = f.x.v[j], ny = f.y.v[j];
            const float dot = nx * tx + ny * ty;
            if (std::fabs(dot) < 0.85f || std::fabs(nx * sx + ny * sy) < how.straight) break;
            tx = dot < 0 ? -nx : nx;
            ty = dot < 0 ? -ny : ny;
          }
          ahead[side > 0] = (sum[0] - sum_before) / (n - n_before);
        }
        // A stair on an edge lies between what is ahead and what is behind; a nail or a joint
        // across the line lies outside both, and stays.
        const float out_of = std::max(p.l.v[i] - std::max(ahead[0], ahead[1]),
                                      std::min(ahead[0], ahead[1]) - p.l.v[i]);
        const float taken = amount * (1 - ramp(how.mark, 3 * how.mark, out_of));
        for (int c = 0; c < 3; ++c) to[c]->v[i] = mix(planes[c]->v[i], sum[c] / n, taken);
      }
    });
    keep_true(first, out, f, scale, how);
    p = std::move(out);
    // The shock: every pixel goes to the brighter or the darker side of its edge, a pixel a step.
    const Plane soft = blurred(p.l, how.edge * k);
    const int reach = std::max(1, scale / 4);
    for (int s = 0; s < reach; ++s) {
      const LabPlanes from = p;
      const Plane* src[] = {&from.l, &from.a, &from.b};
      each_row(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
          const size_t i = p.l.index(x, y);
          const float amount =
              line.v[i] * ramp(low, high, f.slope.v[i]) * ramp(0.35f, 0.75f, f.sure.v[i]);
          if (amount <= 0) continue;
          const float ax = -f.y.v[i], ay = f.x.v[i];
          const float fx = static_cast<float>(x), fy = static_cast<float>(y);
          const float d = 0.4f * k;
          const float curve = read(soft, spot(fx + d * ax, fy + d * ay, w, h)) +
                              read(soft, spot(fx - d * ax, fy - d * ay, w, h)) - 2 * soft.v[i];
          const Spot up = spot(fx + ax, fy + ay, w, h), down = spot(fx - ax, fy - ay, w, h);
          const float lu = read(from.l, up), ld = read(from.l, down), l = from.l.v[i];
          // On the dark side of an edge the lightness curves up: take the darker neighbour.
          const Spot* pick = nullptr;
          if (curve > 0) {
            if (std::min(lu, ld) < l) pick = lu < ld ? &up : &down;
          } else if (std::max(lu, ld) > l) {
            pick = lu > ld ? &up : &down;
          }
          if (pick == nullptr) continue;
          // An edge blurred over a texel bends sharply for its slope; shading hardly bends.
          const float q =
              amount * ramp(0.06f, 0.30f, std::fabs(curve) / (0.4f * f.slope.v[i] + 1e-6f));
          for (int c = 0; c < 3; ++c) planes[c]->v[i] = mix(src[c]->v[i], read(*src[c], *pick), q);
        }
      });
    }
  }
}

}  // namespace ge::blueprint
