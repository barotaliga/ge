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
constexpr float kHold = 0.6f;     // texels: colour is held to the source over about this much
constexpr float kStray = 0.025f;  // a colour: a texel's miss below this is dither or grain
constexpr int kPlaced = 3;        // times a texel that strays further is pulled back
constexpr float kLoose = 0.7f;    // texels: how far the drawing is softened where it is grain
constexpr float kCrisp = 1.2f;    // how far a soft edge is pulled apart, against the mean around it
constexpr float kNear = 0.6f;     // texels: that mean
constexpr float kFine = 1.2f;     // the grain finer than a texel, against the grain at a texel
constexpr float kRelief = 1.4f;   // the reader draws a bump it is unsure of flatter than it is

LabPlanes less(const LabPlanes& source, const LabPlanes& drawing, int scale) {
  LabPlanes out(source.l.w, source.l.h);
  const Plane l = shrunk(drawing.l, scale), a = shrunk(drawing.a, scale),
              b = shrunk(drawing.b, scale);
  for (size_t i = 0; i < l.v.size(); ++i) out.set(i, source.get(i) - Lab{l.v[i], a.v[i], b.v[i]});
  return out;
}

// A texel far off its source is no dither and no grain: an edge is drawn beside its place, or a
// lamp has lost its colour. Those alone are pulled back a texel at a time.
void place(LabPlanes& drawing, const LabPlanes& source, int scale) {
  LabPlanes miss = less(source, drawing, scale);
  for (size_t i = 0; i < miss.l.v.size(); ++i) {
    const Lab m = miss.get(i);
    miss.set(i, m * ramp(kStray, 3 * kStray, std::sqrt(m.l * m.l + 4 * (m.a * m.a + m.b * m.b))));
  }
  Plane* to[] = {&drawing.l, &drawing.a, &drawing.b};
  const Plane* from[] = {&miss.l, &miss.a, &miss.b};
  for (int c = 0; c < 3; ++c) {
    const Plane back = grown(*from[c], scale);
    for (size_t i = 0; i < back.v.size(); ++i) to[c]->v[i] += back.v[i];
  }
}

// Beside a line, what the drawing leaves of its source far above the grain around it is the edge's
// own miss. Broken into flakes it would hang there as chips of a colour nobody painted.
void hush(Ground& g, const Plane& line, int scale) {
  const Plane on = shrunk(line, scale);
  for (size_t i = 0; i < on.v.size(); ++i) {
    const Lab c = g.grain.get(i);
    const float size = std::sqrt(dot(c, c)), most = 1.5f * g.noise.v[i] + 0.004f;
    if (size > most) g.grain.set(i, c * mix(1.0f, most / size, on.v[i]));
  }
}

// The least and the greatest of the 3 x 3 source texels round each, drawn as large as the picture.
struct Span {
  Plane low, high;
};
Span span_of(const Plane& source) {
  Span s{Plane(source.w, source.h), Plane(source.w, source.h)};
  for (int y = 0; y < source.h; ++y)
    for (int x = 0; x < source.w; ++x) {
      float a = 1e9f, b = -1e9f;
      for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) {
          const float v = source.wrapped(x + i, y + j);
          a = std::min(a, v), b = std::max(b, v);
        }
      s.low.at(x, y) = a, s.high.at(x, y) = b;
    }
  return s;
}

// What the reader left soft, pulled apart: each point away from the mean around it, and no further
// than the source's own texels go, so nothing rings.
void crisp(LabPlanes& p, const LabPlanes& source, const Plane& line, int scale) {
  Plane* to[] = {&p.l, &p.a, &p.b};
  const Plane* from[] = {&source.l, &source.a, &source.b};
  Plane edge;  // 0 where the light only turns, as round a pipe: shading stays soft
  for (int c = 0; c < 3; ++c) {
    const Span s = span_of(*from[c]);
    if (c == 0) {
      edge = s.high;
      for (size_t i = 0; i < edge.v.size(); ++i)
        edge.v[i] = ramp(0.05f, 0.2f, s.high.v[i] - s.low.v[i]);
      edge = grown(edge, scale);
    }
    const Plane lo = grown(s.low, scale), hi = grown(s.high, scale),
                soft = blurred(*to[c], kNear * static_cast<float>(scale));
    for (size_t i = 0; i < soft.v.size(); ++i) {
      const float v = to[c]->v[i];
      to[c]->v[i] = std::clamp(v + kCrisp * edge.v[i] * (0.4f + 0.6f * line.v[i]) * (v - soft.v[i]),
                               std::min(v, lo.v[i]), std::max(v, hi.v[i]));
    }
  }
}

// The marks laid on the drawing. A flake takes its texel's miss with it, and beside a lamp that is
// the lamp's own hue turned round: so no mark is of a hue the source has nowhere near it.
void lay(LabPlanes& drawing, const LabPlanes& marks, const LabPlanes& source, int scale) {
  for (size_t i = 0; i < drawing.l.v.size(); ++i) drawing.l.v[i] += marks.l.v[i];
  Plane* to[] = {&drawing.a, &drawing.b};
  const Plane* add[] = {&marks.a, &marks.b};
  const Plane* from[] = {&source.a, &source.b};
  for (int c = 0; c < 2; ++c) {
    const Span s = span_of(*from[c]);
    const Plane lo = grown(s.low, scale), hi = grown(s.high, scale);
    for (size_t i = 0; i < lo.v.size(); ++i) {
      float& v = to[c]->v[i];
      v = std::clamp(v + add[c]->v[i], std::min(v, lo.v[i]), std::max(v, hi.v[i]));
    }
  }
}
}  // namespace

Grown grow(const LabPlanes& given, const GrowOptions& o) {
  // Everything is worked at the size asked for, or at the reader's own when more is asked.
  const int work = std::min(o.scale, kReaderScale), more = o.scale / work;
  const Reading r = Reader::standard().read(given, o.kind, work);
  const Makeup m = makeup_of(given, r, o.kind);
  Ground ground;
  ground.drawing = r.colour;
  Plane* drawn[] = {&ground.drawing.l, &ground.drawing.a, &ground.drawing.b};
  // Held to the source as a whole, not texel by texel: a texel's own miss is dither or grain, and
  // following it would bend the lines the reader has straightened.
  {
    const LabPlanes miss = less(given, ground.drawing, work);
    const Plane* from[] = {&miss.l, &miss.a, &miss.b};
    for (int c = 0; c < 3; ++c) {
      const Plane back = grown(blurred(*from[c], kHold), work);
      for (size_t i = 0; i < back.v.size(); ++i) drawn[c]->v[i] += back.v[i];
    }
  }
  for (int k = 0; k < kPlaced; ++k) place(ground.drawing, given, work);
  Plane line = lines_of(ground.drawing, work);
  {
    Plane drawn_on(m.w, m.h);
    for (size_t i = 0; i < m.habit.size(); ++i) drawn_on.v[i] = o.drawn ? 1.0f : m.habit[i].drawn;
    const Plane whole = grown(drawn_on, work);
    for (size_t i = 0; i < line.v.size(); ++i) line.v[i] = std::max(line.v[i], whole.v[i]);
  }
  // A grain is not drawn but grown: what the reader made of it is let go, for the flakes to take.
  for (Plane* p : drawn) {
    const Plane soft = blurred(*p, kLoose * static_cast<float>(work));
    for (size_t i = 0; i < p->v.size(); ++i) p->v[i] = mix(soft.v[i], p->v[i], line.v[i]);
  }
  ground.grain = less(undithered(given), ground.drawing, work);
  ground.noise = grain_size(ground.grain);
  hush(ground, line, work);
  for (float& v : ground.noise.v) v *= o.drawn ? 0.0f : kFine;
  if (o.drawn) ground.grain = LabPlanes(m.w, m.h);
  // The reader draws an edge as soft as it is unsure of its place: smoothed along its line and
  // pulled together across it. The bumps stay as they were read: smoothed
  // along the colour's lines they came out creased where two lines meet.
  redraw_lines(ground.drawing, work);
  crisp(ground.drawing, given, line, work);
  Plane light = grown(r.light, more);
  for (Plane* p : drawn) *p = grown(*p, more);
  const Marks marks = grow_marks(ground, m, o.scale, o.seed);
  const Plane shape = grown(r.height, more);
  Plane rough = grown(r.rough, more), metal = grown(r.metal, more);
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
  for (size_t i = 0; i < count; ++i)
    g.height.v[i] = o.relief * (kRelief * shape.v[i] + marks.height.v[i]);
  // The painter's lamp out of the colour, as far as asked; the marks go on after it.
  if (o.delight > 0)
    for (size_t i = 0; i < count; ++i) {
      const float k = 1 / mix(1.0f, std::clamp(light.v[i], 0.45f, 1.6f), o.delight);
      g.colour.set(i, g.colour.get(i) * k);
    }
  lay(g.colour, marks.colour, given, o.scale);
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
