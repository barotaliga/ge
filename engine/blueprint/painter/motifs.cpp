// The small things on a surface (motifs.hpp): rivets, plates, vents, pipes, screens, lamps, signs.
//
// ge:summary The painter's fittings: rivets, plates, vents, grilles, pipes, screens, lamps, letters
// ge:keywords motif rivet plate vent grille pipe screen lamp letters emblem cable stain painter
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include "blueprint/painter/motifs.hpp"

#include <algorithm>
#include <cmath>

namespace ge::blueprint::painter {

Scene::Scene(uint32_t seed) : d{core::make_rng(seed)} {
  mood = roll_mood(d);
  on_grid = d.chance(0.55f);
}

float Scene::snap(float v) const { return on_grid ? std::floor(v + 0.5f) : v; }
Rect Scene::snap(Rect r) const { return {snap(r.x0), snap(r.y0), snap(r.x1), snap(r.y1)}; }

namespace {

Bevel any_bevel(Dice& d) {
  const float u = d.unit();
  return u < 0.5f    ? Bevel::chamfer
         : u < 0.75f ? Bevel::round
         : u < 0.9f  ? Bevel::soft
                     : Bevel::step;
}
// A lift of made things: mostly slight.
float lift(Dice& d) { return d.size(0.35f, 2.2f); }

// Walks a row of places along the longer side of r, `step` apart, centred.
template <class F>
void row(const Rect& r, float step, bool across, const F& f) {
  const float len = across ? r.w() : r.h();
  const int n = std::max(1, static_cast<int>(len / step));
  for (int i = 0; i < n; ++i) {
    const float t = (static_cast<float>(i) + 0.5f) * len / static_cast<float>(n);
    f(across ? r.x0 + t : 0.5f * (r.x0 + r.x1), across ? 0.5f * (r.y0 + r.y1) : r.y0 + t);
  }
}

}  // namespace

void rivet(Scene& s, float x, float y, float r, const Coat* coat) {
  Shape o;
  o.form = Form::ellipse, o.x = x, o.y = y, o.hx = o.hy = r;
  if (r > 1.6f && s.d.chance(0.3f)) {  // a seat pressed into the plate
    Shape seat = o;
    seat.hx = seat.hy = r * 1.4f;
    s.e.groove(seat, r * 0.3f, r * 0.2f);
  }
  s.e.raise(o, r * 0.75f, r, Bevel::round, false);
  if (coat != nullptr) s.e.dress(o, *coat, 0.03f);
}

void rivet_frame(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const float size = d.size(0.7f, 3.2f);
  const Rect in = r.inset(size * d.in(1.3f, 2.2f));
  if (in.w() < 2 * size || in.h() < 2 * size) return;
  const Coat metal = coat_of(d, Kind::metal, s.mood);
  const Coat* c = d.chance(0.5f) ? &metal : nullptr;
  const int mode = d.whole(0, 4);  // 0,1 corners; 2 all round; 3 left and right; 4 top and bottom
  if (mode <= 1) {
    for (int k = 0; k < 4; ++k)
      rivet(s, s.snap((k & 1) != 0 ? in.x1 : in.x0), s.snap((k & 2) != 0 ? in.y1 : in.y0), size, c);
    return;
  }
  const float step = size * d.in(2.6f, 7.0f);
  const auto put = [&](float x, float y) { rivet(s, x, y, size, c); };
  if (mode != 3)
    row({in.x0, in.y0, in.x1, in.y0}, step, true, put),
        row({in.x0, in.y1, in.x1, in.y1}, step, true, put);
  if (mode != 4)
    row({in.x0, in.y0, in.x0, in.y1}, step, false, put),
        row({in.x1, in.y0, in.x1, in.y1}, step, false, put);
}

void plate(Scene& s, const Rect& r, const Coat* coat) {
  Dice& d = s.d;
  const float small = std::min(r.w(), r.h());
  const float cut = d.chance(0.45f) ? 0.0f : d.in(0.05f, 0.3f) * small;
  const Shape o = box_of(r, cut, d.chance(0.5f) ? Form::box : Form::cut);
  const float high = lift(d);
  const float up = d.chance(0.7f) ? high : -high;
  if (d.chance(0.35f)) {
    const float deep = d.in(0.3f, 1.0f);
    s.e.groove(o, deep, d.in(0.3f, 1.2f));
  }
  const float edge = std::min(small * 0.45f, d.size(0.4f, 3.0f));
  s.e.raise(o, up, edge, any_bevel(d), true);
  if (coat != nullptr) s.e.dress(o, *coat, d.in(-0.05f, 0.05f));
}

void vent(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const bool across = d.chance(0.6f);
  const float pitch = d.size(2.0f, 7.0f), len = across ? r.h() : r.w();
  const int n = std::max(2, static_cast<int>(len / pitch));
  const float step = len / static_cast<float>(n), open = step * d.in(0.3f, 0.7f);
  const float deep = d.in(0.8f, 3.0f), corner = d.chance(0.4f) ? open * 0.5f : 0.0f;
  Coat dark = coat_of(d, Kind::metal, s.mood);
  dark.base = dark.base * 0.45f, dark.second = dark.second * 0.45f, dark.third = dark.third * 0.5f;
  const bool slats = d.chance(0.3f), black = d.chance(0.6f);
  for (int i = 0; i < n; ++i) {
    const float at = (static_cast<float>(i) + 0.5f) * step;
    const Rect q = across ? Rect{r.x0, r.y0 + at - open * 0.5f, r.x1, r.y0 + at + open * 0.5f}
                          : Rect{r.x0 + at - open * 0.5f, r.y0, r.x0 + at + open * 0.5f, r.y1};
    const Shape o = box_of(q, corner);
    if (slats) {  // each blade leans: high at its lower edge
      s.e.raise(o, deep * 0.6f, open * 0.9f, Bevel::cove, false);
      continue;
    }
    s.e.raise(o, -deep, d.in(0.3f, 0.6f) * open, Bevel::soft, false);
    if (black) s.e.dress(o, dark);
  }
}

void grille(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const float pitch = d.size(3.0f, 11.0f), bar = pitch * d.in(0.22f, 0.5f);
  Coat back = coat_of(d, d.chance(0.5f) ? Kind::metal : Kind::glass, s.mood);
  back.base = back.base * d.in(0.3f, 1.0f);
  const Shape all = box_of(r, 0);
  const float deep = d.in(0.6f, 2.5f);
  s.e.raise(all, -deep, 0.4f, Bevel::soft, true);
  s.e.dress(all, back);
  const Coat c = coat_of(d, Kind::metal, s.mood);
  const bool both = d.chance(0.65f), round = d.chance(0.5f);
  const int nx = std::max(1, static_cast<int>(r.w() / pitch)),
            ny = std::max(1, static_cast<int>(r.h() / pitch));
  for (int pass = 0; pass < (both ? 2 : 1); ++pass) {
    const int n = pass == 0 ? nx : ny;
    for (int i = 0; i <= n; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(n);
      const float x = s.snap(r.x0 + t * r.w()), y = s.snap(r.y0 + t * r.h());
      const Rect q = pass == 0 ? Rect{x - bar * 0.5f, r.y0, x + bar * 0.5f, r.y1}
                               : Rect{r.x0, y - bar * 0.5f, r.x1, y + bar * 0.5f};
      const Shape o = box_of(q, 0);
      s.e.raise(o, deep, bar * 0.5f, round ? Bevel::round : Bevel::chamfer, false);
      s.e.dress(o, c);
    }
  }
  if (both && d.chance(0.35f))
    for (int j = 0; j <= ny; ++j)
      for (int i = 0; i <= nx; ++i)
        rivet(s, r.x0 + r.w() * static_cast<float>(i) / static_cast<float>(nx),
              r.y0 + r.h() * static_cast<float>(j) / static_cast<float>(ny), bar * 0.45f, nullptr);
}

void pipes(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const bool down = d.chance(0.5f);
  const float len = down ? r.w() : r.h();
  float at = d.chance(0.5f) ? 0 : d.in(0.0f, 4.0f);
  Coat c = d.chance(0.5f) ? coat_of(d, Kind::metal, s.mood) : painted_metal(d, s.mood);
  while (at < len) {
    const float w = std::min(d.size(1.5f, 15.0f), len - at);
    if (w < 1.0f) break;
    if (d.chance(0.25f))
      c = d.chance(0.6f) ? coat_of(d, Kind::metal, s.mood) : painted_metal(d, s.mood);
    const Rect q = down ? Rect{r.x0 + at, r.y0, r.x0 + at + w, r.y1}
                        : Rect{r.x0, r.y0 + at, r.x1, r.y0 + at + w};
    const Shape o = box_of(q, 0);
    s.e.raise(o, w * d.in(0.3f, 0.5f), w * 0.5f, Bevel::round, false);
    s.e.dress(o, c);
    if (w > 2.5f && d.chance(0.5f)) {  // bands and couplings
      const float step = d.size(2.0f, 24.0f), wide = std::min(step * 0.6f, d.size(0.7f, 5.0f));
      const float run = down ? q.h() : q.w();
      const int n = std::max(1, static_cast<int>(run / step));
      for (int i = 0; i < n; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) * run / static_cast<float>(n);
        const Rect b = down ? Rect{q.x0, q.y0 + t - wide * 0.5f, q.x1, q.y0 + t + wide * 0.5f}
                            : Rect{q.x0 + t - wide * 0.5f, q.y0, q.x0 + t + wide * 0.5f, q.y1};
        s.e.raise(box_of(b, 0), d.in(0.3f, 0.8f), wide * 0.3f, Bevel::round, false);
      }
    }
    at += w + (d.chance(0.5f) ? 0 : d.size(0.6f, 10.0f));
  }
}

void screen(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const Shape o = box_of(r, d.in(0, 0.25f) * std::min(r.w(), r.h()));
  const float deep = d.in(0.4f, 1.8f), edge = d.in(0.4f, 1.6f);
  s.e.raise(o, -deep, edge, any_bevel(d), true);
  const Rect in = r.inset(d.in(0.3f, 1.5f));
  if (in.w() < 2 || in.h() < 2) return;
  Coat glass = coat_of(d, Kind::glass, s.mood);
  glass.base = paint({d.in(0.08f, 0.35f), d.in(0.0f, 0.1f), d.in(0, 360)});
  s.e.dress(box_of(in, 0), glass);
  const Lab ink = paint({d.in(0.5f, 0.9f), d.in(0.05f, 0.2f), d.in(0, 360)});
  if (d.chance(0.6f)) {  // lines of text or bars
    const float step = d.in(1.5f, 4.0f);
    for (float y = in.y0 + 1; y + 1 < in.y1; y += step) {
      if (d.chance(0.25f)) continue;
      const float x1 = in.x0 + 1 + d.unit() * (in.w() - 1);
      if (x1 - in.x0 > 2)
        s.e.stencil(box_of({in.x0 + 1, y, x1, y + step * 0.5f}, 0), ink * d.in(0.6f, 1.0f), 1);
    }
  } else if (d.chance(0.5f)) {
    emblem(s, in, false);
  }
}

void lamp(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const float small = std::min(r.w(), r.h());
  const bool round = d.chance(0.45f);
  const float cut = d.in(0.0f, 0.4f) * small;
  Shape o = box_of(r, cut, d.chance(0.6f) ? Form::box : Form::cut);
  if (round) o.form = Form::ellipse;
  const Lab c =
      paint({d.in(0.6f, 0.97f), d.in(0.0f, 0.22f), d.chance(0.5f) ? d.in(70, 110) : d.in(0, 360)});
  if (small > 4 && d.chance(0.7f)) {  // a rim
    const float rim = d.size(0.5f, 2.0f);
    s.e.groove(o, rim, -d.in(0.3f, 1.2f));
  }
  s.e.raise(o, -d.in(0.2f, 1.2f), 0.5f, Bevel::soft, true);
  const float glow = d.in(0.75f, 1.0f);
  const float fade = d.in(0.0f, 0.5f);
  s.e.each(o, kPixel, [&](size_t i, float dist, int, int) {
    const float in = clamp01(0.5f - dist * kFine);
    const float dim = 1 - fade * clamp01(1 + dist / (0.5f * small));
    s.e.colour.set(i, s.e.colour.get(i) * (1 - in) + c * dim * in);
    s.e.shine.v[i] = std::max(s.e.shine.v[i], glow * in);
    s.e.rough.v[i] = mix(s.e.rough.v[i], 0.3f, in), s.e.metal.v[i] *= 1 - in;
    if (in > 0.5f) s.e.kind[i] = static_cast<uint8_t>(Kind::glass);
  });
  if (small > 6 && d.chance(0.5f)) {  // bars across the light
    const Coat metal = coat_of(d, Kind::metal, s.mood);
    const int n = d.whole(1, 3);
    for (int i = 1; i <= n; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(n + 1), w = d.in(0.4f, 1.0f);
      const Shape b =
          box_of(d.chance(0.5f) ? Rect{r.x0, r.y0 + t * r.h() - w, r.x1, r.y0 + t * r.h() + w}
                                : Rect{r.x0 + t * r.w() - w, r.y0, r.x0 + t * r.w() + w, r.y1},
                 0);
      s.e.raise(b, d.in(0.4f, 1.0f), w, Bevel::round, false);
      s.e.dress(b, metal);
    }
  }
}

void disc(Scene& s, const Rect& r) {
  Dice& d = s.d;
  Shape o;
  o.x = 0.5f * (r.x0 + r.x1), o.y = 0.5f * (r.y0 + r.y1);
  float size = 0.5f * std::min(r.w(), r.h());
  o.form = Form::ellipse;
  if (d.chance(0.25f)) {
    o.form = d.chance(0.5f) ? Form::gear : Form::star;
    o.points = d.whole(4, 12), o.r = d.in(0.5f, 0.85f);
  }
  const Coat c = d.chance(0.5f) ? coat_of(d, Kind::metal, s.mood) : painted_metal(d, s.mood);
  const int rings = d.whole(1, 4);
  for (int i = 0; i < rings && size > 0.8f; ++i) {
    o.hx = o.hy = size;
    const float up = d.in(-1.6f, 1.8f), edge = std::min(size, d.size(0.4f, 3.0f));
    const Bevel bevel = any_bevel(d);
    s.e.raise(o, up, edge, bevel, d.chance(0.4f));
    if (i == 0 || d.chance(0.3f)) s.e.dress(o, i == 0 ? c : coat_of(d, Kind::metal, s.mood));
    o.form = Form::ellipse;
    size *= d.in(0.4f, 0.85f);
  }
  if (size > 1.5f && d.chance(0.5f)) {  // holes or bolts round the middle
    const int n = d.whole(3, 8);
    for (int i = 0; i < n; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(n);
      rivet(s, o.x + size * cosine(t), o.y + size * sine(t), std::max(0.6f, size * 0.18f), nullptr);
    }
  }
}

namespace {
// Raised, sunk or painted, the same strokes.
void inked(Scene& s, const Shape& o, bool carved, float h, Lab ink, float width) {
  if (carved)
    s.e.raise(o, h, width, Bevel::round, false);
  else
    s.e.stencil(o, ink, 0.95f);
}
}  // namespace

void letters(Scene& s, const Rect& r, bool carved) {
  Dice& d = s.d;
  const float tall = r.h(), pen = std::max(0.35f, tall * d.in(0.07f, 0.13f)),
              step = tall * d.in(0.55f, 0.85f);
  const float h = d.in(0.4f, 1.5f) * (d.chance(0.6f) ? -1.0f : 1.0f);
  const Lab ink = paint({d.in(0.1f, 0.9f), d.in(0.0f, 0.2f), d.in(0, 360)});
  const float w = step * 0.62f;
  for (float x = r.x0; x + w <= r.x1; x += step) {
    if (d.chance(0.1f)) continue;
    // Strokes between the points of a 3 by 3 grid: letters, digits and runes of no alphabet.
    const int strokes = d.whole(2, 5);
    int from = d.whole(0, 8);
    for (int k = 0; k < strokes; ++k) {
      int to = d.whole(0, 8);
      if (to == from) to = (to + 3) % 9;
      if (d.chance(0.6f))
        to =
            d.chance(0.5f) ? (from / 3) * 3 + to % 3 : (to / 3) * 3 + from % 3;  // upright or level
      if (to != from) {
        const int from_row = from / 3, to_row = to / 3;
        const float ax = x + w * 0.5f * static_cast<float>(from % 3),
                    ay = r.y0 + tall * 0.5f * static_cast<float>(from_row);
        const float bx = x + w * 0.5f * static_cast<float>(to % 3),
                    by = r.y0 + tall * 0.5f * static_cast<float>(to_row);
        Shape o;
        o.form = Form::stroke, o.x = 0.5f * (ax + bx), o.y = 0.5f * (ay + by);
        const float dx = bx - ax, dy = by - ay, len = std::sqrt(dx * dx + dy * dy);
        o.hx = 0.5f * len, o.hy = pen, o.c = dx / len, o.s = dy / len, o.turn = 1;
        inked(s, o, carved, h, ink, pen);
      }
      from = d.chance(0.8f) ? to : d.whole(0, 8);
    }
  }
}

void emblem(Scene& s, const Rect& r, bool carved) {
  Dice& d = s.d;
  const float size = 0.5f * std::min(r.w(), r.h()), mx = 0.5f * (r.x0 + r.x1),
              my = 0.5f * (r.y0 + r.y1);
  const Lab ink = paint({d.in(0.15f, 0.85f), d.in(0.0f, 0.22f), d.in(0, 360)});
  const float h = d.in(0.5f, 2.0f) * (d.chance(0.7f) ? 1.0f : -1.0f),
              bevel = std::max(0.4f, size * d.in(0.05f, 0.3f));
  const Coat coat = coat_of(d, Kind::metal, s.mood);
  const bool dressed = carved && d.chance(0.5f);
  const int parts = d.whole(1, 5);
  for (int i = 0; i < parts; ++i) {
    Shape o;
    const float u = d.unit();
    o.form = u < 0.3f   ? Form::star
             : u < 0.5f ? Form::ellipse
             : u < 0.7f ? Form::wedge
             : u < 0.9f ? Form::stroke
                        : Form::box;
    o.points = d.whole(3, 9);
    o.hx = size * d.in(0.2f, 0.9f), o.hy = size * d.in(0.1f, 0.7f);
    o.r = o.form == Form::star ? d.in(0.3f, 0.7f) : o.form == Form::wedge ? d.in(0.0f, 1.0f) : 0;
    if (o.form == Form::stroke) o.hx *= 0.7f, o.hy = size * d.in(0.06f, 0.2f);
    if (o.form == Form::star) o.hy = o.hx;
    o.y = my + size * d.in(-0.5f, 0.5f);
    const float off = i == 0 || d.chance(0.3f) ? 0 : size * d.in(0.2f, 0.7f),
                turn = d.in(-0.25f, 0.25f);
    for (int side = -1; side <= (off > 0 ? 1 : -1);
         side += 2) {  // the two halves mirror each other
      Shape m = o;
      m.x = mx + static_cast<float>(side) * off;
      m.turn = static_cast<float>(side) * (off > 0 ? turn : 0);
      m = settled(m);
      if (carved) {
        s.e.raise(m, h, bevel, Bevel::round, false);
        if (dressed) s.e.dress(m, coat);
      } else {
        s.e.stencil(m, ink, 0.95f);
      }
    }
  }
}

void stripes(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const Lab a = paint({d.in(0.55f, 0.8f), d.in(0.0f, 0.17f), d.in(60, 100)}),
            b = paint({d.in(0.1f, 0.3f), 0.01f, 60});
  const float step = d.size(3.0f, 10.0f), lean = d.chance(0.8f) ? 1.0f : 0.0f;
  s.e.each(box_of(r, 0), kPixel, [&](size_t i, float dist, int x, int y) {
    if (dist > 0) return;
    const float t = (static_cast<float>(x) + lean * static_cast<float>(y)) * kPixel / step;
    const float f = std::fabs(t - std::floor(t) - 0.5f) * 2 * step - 0.5f * step;
    s.e.colour.set(i, b + (a - b) * clamp01(0.5f + f * kFine * 0.5f));
    s.e.metal.v[i] *= 0.2f;
  });
}

void some_letters(Scene& s, const Rect& r, float most_high, float carved) {
  const float high = std::min(r.h(), s.d.in(3, most_high));
  letters(s, {r.x0, r.y0, r.x1, r.y0 + high}, s.d.chance(carved));
}

void some_cables(Scene& s, int fewest, int most, float thin, float thick) {
  const int count = s.d.whole(fewest, most);
  cables(s, count, s.d.size(thin, thick));
}

void cables(Scene& s, int count, float thick) {
  Dice& d = s.d;
  Coat c = d.chance(0.5f) ? painted_metal(d, s.mood) : coat_of(d, Kind::metal, s.mood);
  for (int i = 0; i < count; ++i) {
    if (d.chance(0.4f)) c = painted_metal(d, s.mood);
    const float r = thick * d.in(0.5f, 1.3f);
    float x = d.in(0, kTexels), y = d.in(0, kTexels), a = d.unit();
    const bool square = d.chance(0.5f);
    if (square) a = 0.25f * static_cast<float>(d.whole(0, 3));
    const int legs = d.whole(3, 9);
    for (int k = 0; k < legs; ++k) {
      const float len = square ? d.in(4, 24) : d.in(3, 8);
      Shape o;
      o.form = Form::stroke, o.hx = 0.5f * len, o.hy = r, o.turn = a;
      const float dx = cosine(a), dy = sine(a);
      o.x = x + 0.5f * len * dx, o.y = y + 0.5f * len * dy;
      o = settled(o);
      s.e.raise(o, r * 1.2f, r, Bevel::round, false);
      s.e.dress(o, c);
      x += len * dx, y += len * dy;
      a += square ? (d.chance(0.5f) ? 0.25f : -0.25f) : d.in(-0.12f, 0.12f);
    }
  }
}

void clutter(Scene& s, const Rect& r, int count) {
  Dice& d = s.d;
  Coat c = coat_of(d, Kind::metal, s.mood);
  for (int i = 0; i < count; ++i) {
    const float w = std::min(r.w(), d.size(1.0f, 16.0f)), h = std::min(r.h(), d.size(1.0f, 16.0f));
    const float x = d.in(r.x0, std::max(r.x0, r.x1 - w)), y = d.in(r.y0, std::max(r.y0, r.y1 - h));
    const Rect q = s.snap(Rect{x, y, x + w, y + h});
    if (q.w() < 0.7f || q.h() < 0.7f) continue;
    if (d.chance(0.3f))
      c = d.chance(0.55f) ? coat_of(d, Kind::metal, s.mood) : painted_metal(d, s.mood);
    const float u = d.unit(), small = std::min(q.w(), q.h());
    if (u < 0.5f || small < 3) {
      plate(s, q, d.chance(0.6f) ? &c : nullptr);
    } else if (u < 0.65f) {
      vent(s, q);
    } else if (u < 0.75f) {
      disc(s, q);
    } else if (u < 0.82f) {
      pipes(s, q);
    } else if (u < 0.87f) {
      screen(s, q);
    } else if (u < 0.92f) {
      lamp(s, q);
    } else {
      rivet_frame(s, q);
    }
  }
}

void stains(Scene& s) {
  Dice& d = s.d;
  if (d.chance(0.4f)) {  // runs down the wall
    const Lab c =
        paint({d.in(0.1f, 0.35f), d.in(0.0f, 0.1f), d.chance(0.2f) ? 25.0f : d.in(40, 90)});
    const Dip at = dip(d, bank().streak), where = dip(d, bank().cloud);
    const float from = d.in(0.3f, 1.8f), how = d.in(0.2f, 0.9f);
    for (int y = 0; y < kSide; ++y)
      for (int x = 0; x < kSide; ++x) {
        const size_t i = static_cast<size_t>(y) * kSide + static_cast<size_t>(x);
        const float w = how * ramp(from - 0.4f, from + 0.4f, at.at(x, y) + 0.6f * where.at(x, y)) *
                        (1 - s.e.shine.v[i]);
        s.e.colour.set(i, s.e.colour.get(i) * (1 - w) + c * w);
        s.e.metal.v[i] *= 1 - 0.7f * w;
      }
  }
  if (d.chance(0.35f)) {  // splashes
    const bool blood = d.chance(0.5f);
    const Lab c = blood ? paint({d.in(0.2f, 0.42f), d.in(0.1f, 0.18f), 28})
                        : paint({d.in(0.1f, 0.5f), d.in(0.0f, 0.08f), d.in(30, 150)});
    const Dip at = dip(d, bank().cloud), edge = dip(d, bank().grit);
    const float from = d.in(0.2f, 1.8f), soft = d.size(0.05f, 0.5f), rough_ = blood ? 0.35f : 0.8f;
    for (int y = 0; y < kSide; ++y)
      for (int x = 0; x < kSide; ++x) {
        const size_t i = static_cast<size_t>(y) * kSide + static_cast<size_t>(x);
        const float w = 0.95f *
                        ramp(from - soft, from + soft, at.at(x, y) + 0.25f * edge.at(x, y)) *
                        (1 - s.e.shine.v[i]);
        s.e.colour.set(i, s.e.colour.get(i) * (1 - w) + (c * (0.6f + s.e.colour.l.v[i])) * w);
        s.e.metal.v[i] *= 1 - w, s.e.rough.v[i] = mix(s.e.rough.v[i], rough_, w);
      }
  }
}

}  // namespace ge::blueprint::painter
