// The whole way (draw.hpp).
//
// ge:summary The steps in order: read, hold the colour to its source, redraw its lines, grow the
// ge:summary grain, write the maps
// ge:keywords grow reader redraw back-projection occlusion normal roughness metal delight blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/draw.hpp"

#include <algorithm>
#include <cmath>

#include "blueprint/dither.hpp"
#include "blueprint/flow.hpp"
#include "blueprint/marks.hpp"
#include "blueprint/reader.hpp"
#include "core/libm/libm.hpp"

namespace ge::blueprint {
namespace {
constexpr float kHold = 0.9f;    // texels: colour is held to the source over about this much
constexpr float kFlake = 0.35f;  // how much of a texel's own grain comes back as a flake of it
constexpr float kFine = 2.0f;    // and how much as grain finer than it

LabPlanes less(const LabPlanes& source, const LabPlanes& drawing, int scale) {
  LabPlanes out(source.l.w, source.l.h);
  const Plane l = shrunk(drawing.l, scale), a = shrunk(drawing.a, scale),
              b = shrunk(drawing.b, scale);
  for (size_t i = 0; i < l.v.size(); ++i) out.set(i, source.get(i) - Lab{l.v[i], a.v[i], b.v[i]});
  return out;
}

// The reader draws at its own scale: a smaller output is that averaged, a larger one that grown.
Plane at_scale(const Plane& p, int scale) {
  return scale < kReaderScale   ? shrunk(p, kReaderScale / scale)
         : scale > kReaderScale ? grown(p, scale / kReaderScale)
                                : p;
}
}  // namespace

Grown grow(const LabPlanes& given, const GrowOptions& o) {
  const Reading r = Reader::standard().read(given, o.kind);
  const Makeup m = makeup_of(given, r, o.kind);
  Ground ground;
  ground.drawing = r.colour;
  Plane* drawn[] = {&ground.drawing.l, &ground.drawing.a, &ground.drawing.b};
  // Held to the source as a whole, not texel by texel: a texel's own miss is dither or grain, and
  // following it would bend the lines the reader has straightened.
  {
    const LabPlanes miss = less(given, ground.drawing, kReaderScale);
    const Plane* from[] = {&miss.l, &miss.a, &miss.b};
    for (int c = 0; c < 3; ++c) {
      const Plane back = grown(blurred(*from[c], kHold), kReaderScale);
      for (size_t i = 0; i < back.v.size(); ++i) drawn[c]->v[i] += back.v[i];
    }
  }
  ground.grain = less(undithered(given), ground.drawing, kReaderScale);
  ground.noise = grain_size(ground.grain);
  for (size_t i = 0; i < ground.noise.v.size(); ++i) {
    // A blade of grass is painted a texel wide: there the grain is the drawing.
    ground.grain.set(i, ground.grain.get(i) * mix(kFlake, 1.0f, m.blades.v[i]));
    ground.noise.v[i] *= kFine;
  }
  // The reader draws an edge as soft as it is unsure of its place: smoothed along its line and
  // pulled together across it. The bumps stay as they were read, which is nearer the truth.
  Redraw how;
  how.least = 0.01f;
  redraw_lines(ground.drawing, kReaderScale, how, 0.0f);
  Plane light = at_scale(r.light, o.scale);
  for (Plane* p : drawn) *p = at_scale(*p, o.scale);
  const Marks marks = grow_marks(ground, m, o.scale, o.seed);
  const Plane shape = at_scale(r.height, o.scale);
  Plane rough = at_scale(r.rough, o.scale), metal = at_scale(r.metal, o.scale);
  {
    const Plane rougher = grown(m.rougher, o.scale), metaller = grown(m.metaller, o.scale);
    for (size_t i = 0; i < rough.v.size(); ++i)
      rough.v[i] += rougher.v[i], metal.v[i] = clamp01(metal.v[i] + metaller.v[i]);
  }

  Grown g;
  g.kind = m.kind;
  g.w = shape.w;
  g.h = shape.h;
  const size_t count = shape.v.size();
  g.colour = std::move(ground.drawing);
  g.height = Plane(g.w, g.h);
  for (size_t i = 0; i < count; ++i) g.height.v[i] = o.relief * (shape.v[i] + marks.height.v[i]);
  // The painter's lamp out of the colour, as far as asked; the marks go on after it.
  if (o.delight > 0)
    for (size_t i = 0; i < count; ++i) {
      const float k = 1 / mix(1.0f, std::clamp(light.v[i], 0.45f, 1.6f), o.delight);
      g.colour.set(i, g.colour.get(i) * k);
    }
  for (size_t i = 0; i < count; ++i) g.colour.set(i, g.colour.get(i) + marks.colour.get(i));
  // Marks lit from above, as the painter lit the rest: bright on the side to the lamp.
  const float k = static_cast<float>(o.scale);
  for (int y = 0; y < g.h; ++y)
    for (int x = 0; x < g.w; ++x) {
      const size_t i = shape.index(x, y);
      const float slope =
          0.8f * k * (marks.height.wrapped(x, y + 1) - marks.height.wrapped(x, y - 1)) +
          0.4f * k * (marks.height.wrapped(x + 1, y) - marks.height.wrapped(x - 1, y));
      const float tone = std::min(1.0f, 0.35f + 1.3f * g.colour.l.v[i]);
      g.colour.l.v[i] += tone * (1 - o.delight) * marks.lamp.v[i] * slope / (1 + std::fabs(slope));
    }
  {
    const LabPlanes miss = less(given, g.colour, o.scale);
    for (const float v : miss.l.v) g.proof += std::fabs(v) / static_cast<float>(miss.l.v.size());
  }
  // Occlusion: how far below its surroundings, near and wide.
  const Plane near = blurred(g.height, 0.7f * k), wide = blurred(g.height, 2.5f * k);
  g.occlusion = Plane(g.w, g.h);
  for (size_t i = 0; i < count; ++i) {
    const float deep = 0.6f * std::max(0.0f, near.v[i] - g.height.v[i]) +
                       0.5f * std::max(0.0f, wide.v[i] - g.height.v[i]);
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
  g.rough = Plane(g.w, g.h);
  g.metal = metal;
  for (size_t i = 0; i < count; ++i) {
    const float grime = clamp01(2.0f * (1.0f - g.occlusion.v[i]));
    const float swing =
        -0.8f * marks.colour.l.v[i] + 0.06f * marks.fine.v[i] - 0.1f * marks.cut.v[i];
    g.rough.v[i] =
        std::clamp(rough.v[i] + swing + (0.95f - rough.v[i]) * 0.4f * grime, 0.04f, 1.0f);
  }
  return g;
}

}  // namespace ge::blueprint
