// The moving casters' lights and capsules (casters.hpp).
//
// ge:summary The moving casters' lights ranked for their cubes, and their capsules
// ge:keywords bsp brush model-shadows caster_lights shadow_capsules caster_cones
// ge:skill brush render
// ge:test tests/brush_bsp_casters_test.cpp
#include "brush/app/casters.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <utility>

namespace ge::brush::app {

namespace {

// The square of the distance from `p` to the middle of `b`.
double middle_d2(const CasterBox& b, const double p[3]) {
  double d2 = 0;
  for (int k = 0; k < 3; ++k) {
    const double m = (double(b.lo[k]) + b.hi[k]) / 2 - p[k];
    d2 += m * m;
  }
  return d2;
}

}  // namespace

void mark_lamps(std::span<CasterBox> boxes, std::span<const float> points) {
  for (CasterBox& b : boxes) {
    b.lamp = false;
    for (size_t i = 0; i + 2 < points.size() && !b.lamp; i += 3) {
      bool near = true;
      for (size_t k = 0; k < 3; ++k)
        near = near && points[i + k] >= b.lo[k] - kLampMarginM &&
               points[i + k] <= b.hi[k] + kLampMarginM;
      b.lamp = near;
    }
  }
}

bool box_holds(const CasterBox& b, const float pos[3]) {
  for (int k = 0; k < 3; ++k)
    if (pos[k] < b.lo[k] || pos[k] > b.hi[k]) return false;
  return true;
}

std::vector<size_t> caster_lights(std::span<const GpuLight> lights,
                                  std::span<const size_t> shadowed,
                                  std::span<const CasterBox> boxes, const double eye[3]) {
  std::vector<std::pair<double, size_t>> lit_by;
  for (const size_t c : shadowed) {
    const GpuLight& g = lights[c];
    // No cube of the world this frame: unshadowed, unless it is one of the moment's lights over
    // the lightmaps (info.z), which light through the walls as the classic's did and so throw the
    // figures' shadows from their casters' cube alone.
    if (g.info[0] < 0 && g.info[2] < 0.5f) continue;
    double best = -1;
    for (const CasterBox& b : boxes) {
      if (b.lamp) continue;
      double d2 = 0;
      for (int k = 0; k < 3; ++k) {
        const double e = std::max({double(b.lo[k]) - g.pos[k], 0.0, g.pos[k] - double(b.hi[k])});
        d2 += e * e;
      }
      if (d2 >= double(g.pos[3]) * g.pos[3] || box_holds(b, g.pos)) continue;
      const double seen = 1 / (1 + middle_d2(b, eye) / (kCasterSeenM * kCasterSeenM));
      best = std::max(
          best, (double(g.colour[0]) + g.colour[1] + g.colour[2]) / (d2 + g.info[1] + 0.25) * seen);
    }
    if (best > 0) lit_by.push_back({-best, c});
  }
  std::sort(lit_by.begin(), lit_by.end());  // ties: the lower index first
  std::vector<size_t> out;
  for (const auto& [rank, c] : lit_by) {
    if (out.size() >= size_t(kCasterLights)) break;
    out.push_back(c);
  }
  return out;
}

std::vector<size_t> caster_order(std::span<const GpuLight> lights,
                                 std::span<const size_t> map_lights, size_t moment_from,
                                 std::span<const CasterBox> boxes, const double eye[3],
                                 size_t moment_most) {
  const auto figure = [&](size_t c) { return lights[c].more[2] > 0.5f; };
  std::vector<size_t> moment, map;
  for (size_t c = moment_from; c < lights.size(); ++c)
    if (figure(c)) moment.push_back(c);
  for (const size_t c : map_lights)
    if (figure(c)) map.push_back(c);
  // The moment's take at most half the cubes ahead of the map's, the rest after them: a fight's
  // flashes and blasts never leave the room's lamps without the figures' shadows.
  const std::vector<size_t> first = caster_lights(lights, moment, boxes, eye);
  const size_t ahead = std::min(first.size(), moment_most);
  std::vector<size_t> out(first.begin(), first.begin() + std::ptrdiff_t(ahead));
  for (const size_t c : caster_lights(lights, map, boxes, eye)) out.push_back(c);
  out.insert(out.end(), first.begin() + std::ptrdiff_t(ahead), first.end());
  return out;
}

std::vector<HeldCaster> hold_casters(std::vector<CasterHold>& held,
                                     std::span<const GpuLight> lights,
                                     std::span<const uint8_t> steady,
                                     std::span<const size_t> ranked, int most, double step) {
  const size_t rows = size_t(std::max(most, 0));
  const size_t wants = std::min(rows, ranked.size());
  const auto wanted = [&](size_t c) {
    return std::find(ranked.begin(), ranked.begin() + std::ptrdiff_t(wants), c) !=
           ranked.begin() + std::ptrdiff_t(wants);
  };
  // A light that can throw the figures' shadows: one with a walls' cube, or one of the moment's
  // over the lightmaps (caster_lights' rule).
  const auto usable = [&](size_t c) {
    const GpuLight& g = lights[c];
    return g.more[2] > 0.5f && (g.info[0] >= 0 || g.info[2] >= 0.5f);
  };
  const auto is_steady = [&](size_t c) { return c < steady.size() && steady[c] != 0; };
  std::vector<uint8_t> taken(lights.size(), 0);
  const auto find_light = [&](const float at[3]) {
    for (size_t c = 0; c < lights.size(); ++c)
      if (!taken[c] && is_steady(c) && std::fabs(lights[c].pos[0] - at[0]) < 1e-3f &&
          std::fabs(lights[c].pos[1] - at[1]) < 1e-3f &&
          std::fabs(lights[c].pos[2] - at[2]) < 1e-3f)
        return c;
    return lights.size();
  };
  const auto f = float(std::max(step, 0.0));
  std::vector<HeldCaster> out;
  std::vector<CasterHold> next;
  // Last frame's lights still drawn: toward whole while wanted, toward gone while not.
  for (const CasterHold& h : held) {
    if (out.size() >= rows) break;
    const size_t c = find_light(h.at);
    if (c >= lights.size() || !usable(c)) continue;
    const float w = std::clamp(h.weight + (wanted(c) ? f : -f), 0.0f, 1.0f);
    if (w <= 0) continue;
    taken[c] = 1;
    out.push_back({c, w});
    next.push_back({{h.at[0], h.at[1], h.at[2]}, w});
  }
  // The wanted ones not yet held, the first first, while rows are free.
  for (size_t k = 0; k < wants && out.size() < rows; ++k) {
    const size_t c = ranked[k];
    if (taken[c]) continue;
    taken[c] = 1;
    if (!is_steady(c)) {
      out.push_back({c, 1});
      continue;
    }
    const float w = std::min(f, 1.0f);
    if (w <= 0) continue;
    out.push_back({c, w});
    next.push_back({{lights[c].pos[0], lights[c].pos[1], lights[c].pos[2]}, w});
  }
  held = std::move(next);
  return out;
}

std::vector<Capsule> shadow_capsules(std::span<const CasterBox> boxes, const double eye[3]) {
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < boxes.size(); ++i)
    if (!boxes[i].lamp) near.push_back({middle_d2(boxes[i], eye), i});
  std::sort(near.begin(), near.end());
  std::vector<Capsule> out;
  for (size_t c = 0; c < near.size() && c < size_t(kShadowCapsules); ++c) {
    const CasterBox& b = boxes[near[c].second];
    Capsule cap;
    cap.r = 0.25 * ((double(b.hi[0]) - b.lo[0]) + (double(b.hi[2]) - b.lo[2])) * 0.5;
    const double x = (double(b.lo[0]) + b.hi[0]) / 2, z = (double(b.lo[2]) + b.hi[2]) / 2;
    const double bottom = b.lo[1] + cap.r, top = std::max(double(b.hi[1]) - cap.r, bottom);
    cap.a[0] = cap.b[0] = x;
    cap.a[2] = cap.b[2] = z;
    cap.a[1] = bottom;
    cap.b[1] = top;
    out.push_back(cap);
  }
  return out;
}

namespace {

constexpr double kPi = 3.14159265358979323846;

// A cone of ways from a light: its unit axis and half-angle, radians (pi or more: every way).
struct Cone {
  double axis[3];
  double half;
};

// The cosine of the angle between two cones' axes.
double axes_cos(const Cone& a, const Cone& b) {
  return std::clamp(a.axis[0] * b.axis[0] + a.axis[1] * b.axis[1] + a.axis[2] * b.axis[2], -1.0,
                    1.0);
}

// `merged`'s half-angle alone, the axis not worked out.
double merged_half(const Cone& a, const Cone& b) {
  const double between = std::acos(axes_cos(a, b));
  if (between + b.half <= a.half) return a.half;
  if (between + a.half <= b.half) return b.half;
  const double half = (between + a.half + b.half) / 2;
  return half >= kPi || between < 1e-9 ? std::max({a.half, b.half, half}) : half;
}

// Whether `merged_half` is surely over `most`, asked before its arc cosine: an arc is no shorter
// than its chord.
bool surely_wider(const Cone& a, const Cone& b, double most) {
  constexpr double kHair = 1e-6;  // radians: over the rounding of either way to the angle
  const double between = 2 * most - a.half - b.half + kHair;  // further apart than this: wider
  return between < 0 || 2 * (1 - axes_cos(a, b)) > between * between;
}

// The narrowest cone holding both `a` and `b`.
Cone merged(const Cone& a, const Cone& b) {
  const double c = axes_cos(a, b);
  const double between = std::acos(c);
  if (between + b.half <= a.half) return a;
  if (between + a.half <= b.half) return b;
  Cone out{};
  out.half = (between + a.half + b.half) / 2;
  if (out.half >= kPi || between < 1e-9) {
    out = a;
    out.half = std::max({a.half, b.half, out.half});
    return out;
  }
  // The axis turned from a's toward b's by (half - a.half) along the great circle between them.
  const double turn = out.half - a.half;
  double perp[3];
  for (int k = 0; k < 3; ++k) perp[k] = b.axis[k] - c * a.axis[k];
  const double pl = std::sqrt(perp[0] * perp[0] + perp[1] * perp[1] + perp[2] * perp[2]);
  for (int k = 0; k < 3; ++k)
    out.axis[k] = a.axis[k] * std::cos(turn) + perp[k] / pl * std::sin(turn);
  return out;
}

// `cones` merged two at a time, the pair whose union is narrowest first (of equal ones the first),
// until `most` are left. A room of bodies and their pieces is dozens of cones to each light, so
// each cone keeps the later one it would merge with best, and a merge asks again only where its
// two cones were the answer.
void merge_narrowest(std::vector<Cone>& cones, size_t most) {
  struct Partner {
    double half = std::numeric_limits<double>::max();  // their union's
    size_t with = 0;
  };
  std::vector<Partner> best(cones.size());
  std::vector<size_t> left(cones.size());  // the cones not merged into another, in order
  std::iota(left.begin(), left.end(), size_t{0});
  const auto ask = [&](size_t x) {  // of the cone at place `x` in `left`
    Partner& b = best[left[x]] = {};
    for (const size_t j : std::span(left).subspan(x + 1)) {
      if (surely_wider(cones[left[x]], cones[j], b.half)) continue;
      if (const double half = merged_half(cones[left[x]], cones[j]); half < b.half) b = {half, j};
    }
  };
  if (cones.size() > most)
    for (size_t x = 0; x < left.size(); ++x) ask(x);
  while (left.size() > most) {
    const size_t i = *std::ranges::min_element(left, {}, [&](size_t k) { return best[k].half; });
    const size_t gone = best[i].with;
    cones[i] = merged(cones[i], cones[gone]);
    std::erase(left, gone);
    for (size_t x = 0; x < left.size(); ++x) {
      const size_t k = left[x];
      Partner& b = best[k];
      if (k == i || b.with == i || b.with == gone) {
        ask(x);
      } else if (k < i && !surely_wider(cones[k], cones[i], b.half)) {
        const double half = merged_half(cones[k], cones[i]);
        if (half < b.half || (half == b.half && i < b.with)) b = {half, i};
      }
    }
  }
  for (size_t x = 0; x < left.size(); ++x) cones[x] = cones[left[x]];
  cones.resize(left.size());
}

}  // namespace

bool box_in_face(const CasterBox& b, const float pos[3], float reach, int face) {
  double near2 = 0, lo[3], hi[3];
  for (int k = 0; k < 3; ++k) {
    lo[k] = double(b.lo[k]) - pos[k];
    hi[k] = double(b.hi[k]) - pos[k];
    const double e = std::max({lo[k], 0.0, -hi[k]});
    near2 += e * e;
  }
  if (near2 >= double(reach) * reach) return false;
  const int i = face / 2;
  // The furthest the box goes along the face's way, and the least of each other axis's size.
  const double along = face % 2 == 0 ? hi[i] : -lo[i];
  if (along < 0) return false;
  for (int k = 0; k < 3; ++k) {
    if (k == i) continue;
    const double least = std::max({lo[k], 0.0, -hi[k]});
    if (least > along) return false;
  }
  return true;
}

void caster_ways(const GpuLight& light, std::span<const CasterBox> boxes,
                 std::vector<CasterWay>* out) {
  for (const CasterBox& b : boxes) {
    if (b.lamp) continue;
    std::array<double, 3> to;
    double r2 = 0, d2 = 0;
    for (size_t k = 0; k < 3; ++k) {
      to[k] = (double(b.lo[k]) + b.hi[k]) / 2 - light.pos[k];
      const double h = (double(b.hi[k]) - b.lo[k]) / 2;
      r2 += h * h;
      d2 += to[k] * to[k];
    }
    const double r = std::sqrt(r2), d = std::sqrt(d2);
    if (d - r >= double(light.pos[3])) continue;  // wholly past the reach: hides nothing in it
    CasterWay w;
    w.nearest = std::max(d - r, 0.0);
    w.half = kPi;
    if (d > r * 1.0001 + 1e-4) {
      w.axis = {to[0] / d, to[1] / d, to[2] / d};
      w.half = std::asin(r / d);
    }
    out->push_back(w);
  }
}

CasterCones caster_cones(const GpuLight& light, std::span<const CasterBox> boxes, double widen) {
  CasterCones out{};
  out.nearest = light.pos[3];
  std::vector<CasterWay> ways;
  caster_ways(light, boxes, &ways);
  std::vector<Cone> cones;
  bool everywhere = false;
  for (const CasterWay& w : ways) {
    out.nearest = std::min(out.nearest, float(w.nearest));
    if (w.half >= kPi)
      everywhere = true;
    else
      cones.push_back({{w.axis[0], w.axis[1], w.axis[2]}, w.half});
  }
  // Too many: merge the pair whose union is narrowest, until kCasterCones are left.
  merge_narrowest(cones, size_t(kCasterCones));
  for (int i = 0; i < kCasterCones; ++i) {
    float* w = out.cone[i];
    w[0] = w[1] = w[2] = 0;
    w[3] = 2;  // no way inside
    if (size_t(i) < cones.size()) {
      const Cone& c = cones[size_t(i)];
      for (int k = 0; k < 3; ++k) w[k] = float(c.axis[k]);
      // A little short of the cosine, so the float's rounding never leaves a way out.
      const double half = c.half + widen;
      w[3] = half >= kPi ? -2.0f : float(std::cos(half) - 1e-5);
    }
  }
  if (everywhere) out.cone[0][3] = -2;
  return out;
}

}  // namespace ge::brush::app
