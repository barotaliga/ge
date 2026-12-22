// The whole way (draw.hpp).
//
// ge:summary The steps in order, the colour held to its source, the maps written off one height
// ge:keywords grow back-projection occlusion normal roughness metal delight blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/draw.hpp"

#include <algorithm>
#include <cmath>

#include "blueprint/marks.hpp"
#include "blueprint/relief.hpp"
#include "blueprint/studs.hpp"

namespace ge::blueprint {
namespace {
constexpr float kMerge = 0.002f;  // the least contrast times length a border is kept for
constexpr int kLeastTexels = 6;
constexpr float kBevel = 0.35f;  // the least slope that is an edge and not a face
constexpr float kFace = 1.2f;    // how far a face levels out, texels
}  // namespace

Grown grow(const LabPlanes& given, const GrowOptions& o) {
  const Studs studs = find_studs(given);
  const LabPlanes source = undithered(without_studs(given, studs));
  const LabPlanes lines = combed(source);
  Shapes shapes = merge_regions(lines, kMerge, kLeastTexels);
  LabPlanes between(source.l.w, source.l.h);
  for (size_t i = 0; i < source.l.v.size(); ++i)
    between.set(i, (source.get(i) + lines.get(i)) * 0.5f);
  trace_borders(shapes, between);
  find_shading(shapes, between);
  const Structure s = build_structure(source, shapes, o.scale);
  const Makeup m = read_makeup(source, s, o.kind);
  Relief r = read_relief(s.drawing, s.noise, o.scale);
  if (const float square = habit_of(m.kind).square; square > 0) {
    const Plane flat = squared_off(r.height, kBevel, kFace, o.scale);
    for (size_t i = 0; i < flat.v.size(); ++i)
      r.height.v[i] = mix(r.height.v[i], flat.v[i], square);
  }
  const Marks marks = grow_marks(s, m, o.scale, o.seed);
  Grown g;
  g.kind = m.kind;
  g.w = s.drawing.l.w;
  g.h = s.drawing.l.h;
  const size_t count = s.drawing.l.v.size();
  g.colour = s.drawing;
  Plane* planes[] = {&g.colour.l, &g.colour.a, &g.colour.b};
  // The marks lit as the painter lit the rest: bright on the side to the lamp, dark away and in
  // the pits. Proud edges are rubbed bright.
  const float px = static_cast<float>(o.scale);
  Plane lit = marks.colour.l;
  const Plane level = blurred(marks.height, 0.35f * px);
  const Plane shape = blurred(r.height, 0.18f * px), around = blurred(r.height, 0.9f * px);
  const Habit& habit = habit_of(m.kind);
  Plane wear(g.w, g.h);
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      const size_t i = lit.index(x, y);
      const float gx =
          0.5f * px * (marks.height.wrapped(x + 1, y) - marks.height.wrapped(x - 1, y));
      const float gy =
          0.5f * px * (marks.height.wrapped(x, y + 1) - marks.height.wrapped(x, y - 1));
      const float slope = 1.6f * (gx * r.lamp.x + gy * r.lamp.y);
      const float pit = std::min(0.0f, marks.height.v[i] - level.v[i]) * 5.0f;
      const float light = slope / (1 + std::fabs(slope)) + pit / (1 - pit);
      wear.v[i] =
          habit.wear * ramp(0.02f, 0.22f, shape.v[i] - around.v[i] + 0.5f * marks.colour.l.v[i]);
      const float nook = ramp(0.02f, 0.25f, around.v[i] - shape.v[i]);
      const float tone = std::min(1.0f, 0.35f + 1.3f * s.drawing.l.v[i]);
      lit.v[i] += tone * (1.5f * marks.lamp.v[i] * light + 0.07f * wear.v[i] - 0.06f * nook +
                          0.05f * marks.cut.v[i]);
    }
  // The studs lie on the rest: the finished ground first, then they and their shadows.
  Plane dome(g.w, g.h), studded(g.w, g.h);
  LabPlanes target = source;
  if (!studs.all.empty()) {
    const LabPlanes bare = without_studs(given, studs);
    for (size_t i = 0; i < target.l.v.size(); ++i)
      if (dot(given.get(i) - bare.get(i), given.get(i) - bare.get(i)) > 0)
        target.set(i, given.get(i));
  }
  const Plane* add[] = {&lit, &marks.colour.a, &marks.colour.b};
  const Plane* from[] = {&target.l, &target.a, &target.b};
  for (int c = 0; c < 3; ++c)
    for (size_t i = 0; i < count; ++i) planes[c]->v[i] += add[c]->v[i];
  stamp_studs(g.colour, dome, studded, studs, o.scale);
  for (size_t i = 0; i < count; ++i)
    g.colour.l.v[i] += studded.v[i] * (0.8f * marks.colour.l.v[i] + 0.02f * marks.fine.v[i]);
  for (int c = 0; c < 3; ++c) {
    // Held to the source: what is missing in a texel is given back smoothly.
    for (int pass = 0; pass < 2; ++pass) {
      Plane miss = shrunk(*planes[c], o.scale);
      for (size_t i = 0; i < miss.v.size(); ++i) miss.v[i] = from[c]->v[i] - miss.v[i];
      if (pass == 1)
        for (const float x : miss.v) g.proof += std::fabs(x) / static_cast<float>(miss.v.size());
      const Plane back = grown(miss, o.scale);
      for (size_t i = 0; i < count; ++i) planes[c]->v[i] += back.v[i];
    }
  }
  g.height = r.height;
  for (size_t i = 0; i < count; ++i)
    g.height.v[i] =
        o.relief * (r.height.v[i] + marks.height.v[i] * (1 - 0.7f * studded.v[i]) + dome.v[i]);
  if (o.delight > 0)
    for (size_t i = 0; i < count; ++i) g.colour.l.v[i] -= o.delight * r.shade.v[i];
  // Occlusion: how far below its surroundings, near and wide.
  const float k = static_cast<float>(o.scale);
  const Plane near = blurred(g.height, 0.7f * k), wide = blurred(g.height, 2.5f * k);
  g.occlusion = Plane(g.w, g.h);
  for (size_t i = 0; i < count; ++i) {
    const float deep = 1.1f * std::max(0.0f, near.v[i] - g.height.v[i]) +
                       0.8f * std::max(0.0f, wide.v[i] - g.height.v[i]);
    g.occlusion.v[i] = 1.0f / (1.0f + deep);
  }
  g.normal.resize(3 * count);
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      const float gx = 0.5f * k * (g.height.wrapped(x + 1, y) - g.height.wrapped(x - 1, y));
      const float gy = 0.5f * k * (g.height.wrapped(x, y + 1) - g.height.wrapped(x, y - 1));
      const float n = 1.0f / std::sqrt(1 + gx * gx + gy * gy);
      float* q = &g.normal[3 * g.height.index(x, y)];
      q[0] = -gx * n, q[1] = -gy * n, q[2] = n;
    }
  const Plane rust = grown(m.rust, o.scale), growth = grown(m.growth, o.scale),
              coat = grown(m.coat, o.scale);
  g.rough = Plane(g.w, g.h);
  g.metal = Plane(g.w, g.h);
  for (size_t i = 0; i < count; ++i) {
    const float crust = std::max(rust.v[i], growth.v[i]);
    const float grime = clamp01(3.0f * (1.0f - g.occlusion.v[i]));
    const float swing = -habit.rough_swing * marks.colour.l.v[i] + 0.06f * marks.fine.v[i];
    const float bare = habit.rough + swing + (0.95f - habit.rough) * 0.6f * grime -
                       0.12f * wear.v[i] - 0.1f * marks.cut.v[i];
    // Paint hides the metal but where an edge or a scratch has gone through it.
    const float paint = coat.v[i] * (1 - 0.8f * clamp01(wear.v[i] + marks.cut.v[i]));
    g.rough.v[i] = std::clamp(mix(mix(bare, bare + 0.12f, paint), 0.93f, crust), 0.04f, 1.0f);
    g.metal.v[i] = habit.metal * (1 - 0.9f * crust) * (1 - 0.6f * grime) * (1 - paint);
  }
  return g;
}

}  // namespace ge::blueprint
