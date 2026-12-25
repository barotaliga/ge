// The electronics (motifs.hpp): a wall of computers, drawn a texel at a time as such walls are.
// Rows of lamps, keys, dials, traces and ribbons of cable that turn together, screens and labels.
//
// ge:summary The painter's electronics: lamp rows, keys, dials, circuit traces, ribbons, consoles
// ge:keywords electronics computer lamp key button dial gauge circuit trace ribbon cable console
// ge:keywords glow panel painter synthetic
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include <algorithm>
#include <cmath>

#include "blueprint/painter/motifs.hpp"

namespace ge::blueprint::painter {

namespace {

// What one wall's modules have in common: its metals and its few colours of light.
struct Kit {
  Coat dark, face, other;
  Lab light[3];
  float high = 1, glow = 0;  // how far its parts stand out, texels; how far a lamp's light spills
};

float whole_in(Dice& d, int lo, int hi) {
  return static_cast<float>(d.whole(lo, std::max(lo, hi)));
}

Lab lamp_colour(Dice& d) {
  static constexpr float kHues[] = {25, 32, 55, 85, 105, 145, 190, 250};
  const bool usual = d.chance(0.8f);
  const float known = kHues[d.whole(0, 7)], off = usual ? d.in(-8, 8) : d.in(0, 360);
  const float hue = usual ? known + off : off;
  const bool warm = hue < 65 || hue > 330;  // a pale red is a pink
  return paint(
      {d.in(0.45f, warm ? 0.72f : 0.95f), d.chance(0.1f) ? 0.02f : d.in(0.08f, 0.24f), hue});
}

Kit kit_of(Scene& s) {
  Dice& d = s.d;
  Kit k;
  k.dark = coat_of(d, Kind::metal, s.mood);
  const float share = d.in(0.12f, 0.6f), least = d.in(0.07f, 0.2f);
  const float deep = std::max(share, least / std::max(0.2f, k.dark.base.l));
  k.dark.base = k.dark.base * deep, k.dark.second = k.dark.second * deep,
  k.dark.third = k.dark.third * deep;
  k.face = coat_of(d, Kind::metal, s.mood);
  k.other = d.chance(0.5f) ? painted_metal(d, s.mood) : coat_of(d, Kind::metal, s.mood);
  for (Lab& c : k.light) c = lamp_colour(d);
  if (d.chance(0.4f)) k.light[1] = k.light[0];  // one colour rules
  k.high = d.size(0.4f, 1.8f);
  k.glow = d.chance(0.5f) ? d.in(0.15f, 0.7f) : 0;
  return k;
}

// A lamp or a lit key: its own colour, shining, and its light spilt on what is round it.
void lit(Scene& s, const Rect& r, Lab c, float bright, float corner, float spill) {
  Dice& d = s.d;
  const float small = std::min(r.w(), r.h()), far = spill > 0 ? std::min(4.0f, 0.8f + small) : 0;
  const float core = d.chance(0.4f) ? d.in(0.0f, 0.3f) : 0.0f;
  const Shape o = box_of(r, corner);
  c = c * mix(0.45f, 1.0f, bright);
  s.e.each(o, std::max(kPixel, far), [&](size_t i, float dist, int, int) {
    const float in = clamp01(0.5f - dist * kFine);
    if (in < 1 && dist < far) {
      const float t = 1 - std::max(0.0f, dist) / far, w = spill * bright * t * t * (1 - in);
      s.e.colour.set(i, s.e.colour.get(i) + c * (0.5f * w));
      s.e.shine.v[i] = std::max(s.e.shine.v[i], 0.5f * w);
    }
    if (in <= 0) return;
    const float deep = clamp01(-2 * dist / small);
    const Lab own{std::min(1.0f, c.l * (1 + core * deep)), c.a, c.b};
    s.e.colour.set(i, s.e.colour.get(i) * (1 - in) + own * in);
    s.e.shine.v[i] = mix(s.e.shine.v[i], mix(0.3f, 1.0f, bright), in);
    s.e.rough.v[i] = mix(s.e.rough.v[i], 0.3f, in), s.e.metal.v[i] *= 1 - in;
    if (in > 0.5f) s.e.kind[i] = static_cast<uint8_t>(Kind::glass);
  });
}

void block(Scene& s, const Rect& r, const Coat& c, float up, float edge, float tone) {
  if (r.w() < 0.7f || r.h() < 0.7f) return;
  const Shape o = box_of(r, 0);
  s.e.raise(o, up, std::min(edge, 0.45f * std::min(r.w(), r.h())), Bevel::chamfer, true);
  s.e.dress(o, c, tone);
}

// Small lamps in rows, some of them out.
void lamp_rows(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const float w = whole_in(d, 1, 3), h = d.chance(0.6f) ? w : whole_in(d, 1, 3);
  const float px = w + whole_in(d, 1, 3), py = h + whole_in(d, 1, 3);
  const float on = d.in(0.3f, 1.0f), up = d.in(-0.6f, 0.6f);
  const int mode = d.whole(0, 2);  // one colour, a colour a row, any
  const Lab off = k.dark.base * d.in(0.6f, 1.6f);
  int row = 0;
  for (float y = r.y0 + 1; y + h <= r.y1; y += py, ++row)
    for (float x = r.x0 + 1; x + w <= r.x1; x += px) {
      const Rect q{x, y, x + w, y + h};
      const int which = mode == 0 ? 0 : mode == 1 ? row % 3 : d.whole(0, 2);
      const bool shines = d.chance(on);
      s.e.raise(box_of(q, 0), up, 0.4f, Bevel::soft, false);
      if (shines)
        lit(s, q, k.light[which], d.in(0.6f, 1.0f), 0, k.glow);
      else
        s.e.stencil(box_of(q, 0), off, 1);
    }
}

// Keys or buttons: blocks a texel apart, a few of them lit.
void keys(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const float w = whole_in(d, 2, 6), h = d.chance(0.5f) ? w : whole_in(d, 2, 4);
  const float gap = d.chance(0.8f) ? 1.0f : 2.0f, share = d.chance(0.6f) ? d.in(0.05f, 0.5f) : 0;
  const float up = k.high * d.in(0.4f, 1.0f), edge = d.in(0.3f, 0.9f);
  const Coat& c = d.chance(0.5f) ? k.face : k.other;
  for (float y = r.y0 + 1; y + h <= r.y1; y += h + gap)
    for (float x = r.x0 + 1; x + w <= r.x1; x += w + gap) {
      const Rect q{x, y, x + w, y + h};
      block(s, q, c, up, edge, d.in(-0.08f, 0.08f));
      if (d.chance(share)) {
        const Lab light = k.light[d.whole(0, 2)];
        const bool all = std::min(w, h) < 4 || d.chance(0.5f);
        lit(s, all ? q : q.inset(1), light, d.in(0.5f, 1.0f), 0, k.glow);
      }
    }
}

// Lines that keep together and turn at right angles: traces on a board, wires, a ribbon of cable.
void ribbon(Scene& s, const Rect& r, const Kit& k, bool flat) {
  Dice& d = s.d;
  const float half = flat ? 0.5f : d.chance(0.5f) ? 0.5f : d.chance(0.6f) ? 1.0f : 1.5f;
  const float pitch = 2 * half + (flat || d.chance(0.4f) ? whole_in(d, 1, 2) : 0.0f);
  const int most = std::max(1, static_cast<int>(0.55f * std::min(r.w(), r.h()) / pitch)),
            n = d.whole(1, std::min(most, 9)), legs = d.whole(1, 5), middle = n / 2;
  bool across = d.chance(0.5f);
  // The bundle's path, on the texels, inside the place it is given.
  float xs[7], ys[7];
  const auto place = [&](float lo, float hi) {
    const float before = pitch * static_cast<float>(middle),
                room = std::max(0.0f, hi - lo - pitch * static_cast<float>(n));
    return std::floor(lo + before + d.unit() * room) + half;
  };
  xs[0] = across ? r.x0 : place(r.x0, r.x1), ys[0] = across ? place(r.y0, r.y1) : r.y0;
  for (int i = 1; i <= legs; ++i, across = !across) {
    const bool last = i == legs;
    xs[i] = !across ? xs[i - 1] : last ? (d.chance(0.5f) ? r.x1 : r.x0) : place(r.x0, r.x1);
    ys[i] = across ? ys[i - 1] : last ? (d.chance(0.5f) ? r.y1 : r.y0) : place(r.y0, r.y1);
  }
  // Each keeps its side of the bundle round a corner, so they never cross: which side of a leg that
  // is, by the way the leg runs.
  float sx[6], sy[6];
  for (int i = 0; i < legs; ++i) {
    const bool level = ys[i] == ys[i + 1] && (xs[i] != xs[i + 1] || i % 2 == (across ? 1 : 0));
    sx[i] = level ? 0.0f : ys[i + 1] >= ys[i] ? -1.0f : 1.0f;
    sy[i] = !level ? 0.0f : xs[i + 1] >= xs[i] ? 1.0f : -1.0f;
  }
  Coat c[2] = {d.chance(0.5f) ? painted_metal(d, s.mood) : k.face, k.other};
  if (flat) c[0].base = d.chance(0.5f) ? k.light[0] * 0.8f : c[0].base;
  const int alike = d.whole(1, 2);
  const float up = flat ? d.in(0.0f, 0.4f) : half * d.in(0.7f, 1.3f);
  const bool pads = flat && d.chance(0.6f);
  // One conductor at a time, its height by the nearest of its legs, so a corner is no lump.
  Plane near(kSide, kSide);
  for (int j = 0; j < n; ++j) {
    const float off = pitch * static_cast<float>(j - middle);
    float x[7], y[7];
    for (int i = 0; i <= legs; ++i) {
      const int a = std::max(0, i - 1), b = std::min(legs - 1, i);
      x[i] = xs[i] + off * (sx[a] != 0 ? sx[a] : sx[b]);
      y[i] = ys[i] + off * (sy[a] != 0 ? sy[a] : sy[b]);
    }
    std::fill(near.v.begin(), near.v.end(), 9.0f);
    const auto leg = [&](int i) {
      Shape o = box_of({std::min(x[i], x[i + 1]) - half, std::min(y[i], y[i + 1]) - half,
                        std::max(x[i], x[i + 1]) + half, std::max(y[i], y[i + 1]) + half},
                       0);
      s.e.each(o, 0.5f,
               [&](size_t at, float dist, int, int) { near.v[at] = std::min(near.v[at], dist); });
      s.e.dress(o, c[j % alike], 0);
    };
    for (int i = 0; i < legs; ++i) leg(i);
    for (size_t at = 0; at < near.v.size(); ++at)
      if (near.v[at] < 0) s.e.z.v[at] += up * bevelled(Bevel::round, -near.v[at] / half);
    if (pads)
      for (const int i : {0, legs}) {
        s.e.dress(box_of({x[i] - half, y[i] - half, x[i] + half + 1, y[i] + half + 1}, 0), k.face,
                  0.1f);
      }
  }
}

// A round dial with its hand, or an upright bar part full.
void gauge(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const float small = std::min(r.w(), r.h());
  const Lab face = d.chance(0.5f) ? paint({d.in(0.6f, 0.9f), 0.03f, 90}) : k.dark.base,
            ink = face.l > 0.5f ? paint({0.15f, 0.02f, 60}) : k.light[0];
  if (small >= 7 && d.chance(0.6f)) {
    Shape o;
    o.form = Form::ellipse, o.hx = o.hy = 0.5f * small - 1;
    o.x = 0.5f * (r.x0 + r.x1), o.y = 0.5f * (r.y0 + r.y1);
    s.e.raise(o, k.high, 0.8f, Bevel::round, true), s.e.dress(o, k.face);
    o.hx -= 1, o.hy -= 1;
    s.e.raise(o, -0.6f * k.high, 0.5f, Bevel::soft, false), s.e.stencil(o, face, 1);
    Shape hand;
    hand.form = Form::stroke, hand.hx = 0.35f * o.hx, hand.hy = 0.4f, hand.turn = d.unit();
    hand = settled(hand);
    hand.x = o.x + hand.c * hand.hx, hand.y = o.y + hand.s * hand.hx;
    s.e.stencil(hand, ink, 1);
    return;
  }
  const float w = whole_in(d, 2, 4);
  for (float x = r.x0 + 1; x + w <= r.x1; x += w + 2) {
    const Rect q{x, r.y0 + 1, x + w, r.y1 - 1};
    if (q.h() < 3) return;
    s.e.raise(box_of(q, 0), -0.5f * k.high, 0.5f, Bevel::soft, false);
    s.e.stencil(box_of(q, 0), k.dark.base * 0.6f, 1);
    const float full = std::floor(q.h() * d.unit());
    if (full >= 1) lit(s, {q.x0, q.y1 - full, q.x1, q.y1}, k.light[d.whole(0, 2)], 0.8f, 0, 0);
  }
}

// Slots a texel or two wide, or a mesh of holes.
void louvre(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const float open = whole_in(d, 1, 2), step = open + whole_in(d, 1, 2), deep = k.high;
  const bool across = d.chance(0.6f), mesh = d.chance(0.3f);
  const Rect in = r.inset(1);
  for (float t = 0; t + open <= (across ? in.h() : in.w()); t += step)
    for (float u = 0; u + open <= (across ? in.w() : in.h()); u += mesh ? step : 1e3f) {
      const float run = mesh ? open : across ? in.w() : in.h();
      const Rect q = across ? Rect{in.x0 + u, in.y0 + t, in.x0 + u + run, in.y0 + t + open}
                            : Rect{in.x0 + t, in.y0 + u, in.x0 + t + open, in.y0 + u + run};
      s.e.raise(box_of(q, 0), -deep, 0.5f, Bevel::soft, false);
      s.e.dress(box_of(q, 0), k.dark);
    }
}

// A label: a strip of paint with marks too small to read.
void label(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const float h = std::min(r.h() - 2, whole_in(d, 2, 5));
  if (h < 2) return;
  const Rect q{r.x0 + 1, r.y0 + 1, r.x1 - 1, r.y0 + 1 + h};
  const Lab ground = paint({d.in(0.15f, 0.85f), d.in(0.0f, 0.12f), d.in(0, 360)});
  if (d.chance(0.6f)) s.e.stencil(box_of(q, 0), ground, 1);
  const Lab ink = ground.l > 0.5f ? k.dark.base * 0.5f : paint({d.in(0.6f, 0.9f), 0.03f, 90});
  for (float x = q.x0 + 1; x + 1 <= q.x1 - 1;) {
    const float w = whole_in(d, 1, 3), tall = whole_in(d, 1, static_cast<int>(h) - 1);
    if (d.chance(0.75f))
      s.e.stencil(box_of({x, q.y1 - tall, std::min(x + w, q.x1 - 1), q.y1 - 0.5f}, 0), ink, 1);
    x += w + 1;
  }
}

// Parts packed edge to edge in the dark, a texel or two wide: too much to follow, all of it square.
void crowd(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const int count = static_cast<int>(r.w() * r.h() * d.in(0.04f, 0.12f)) + 1;
  for (int i = 0; i < count; ++i) {
    const bool level = d.chance(0.5f);
    const float thin = whole_in(d, 1, 2), run = whole_in(d, 1, 10);
    const float w = std::min(level ? run : thin, r.w()), h = std::min(level ? thin : run, r.h());
    const float x = r.x0 + whole_in(d, 0, static_cast<int>(r.w() - w)),
                y = r.y0 + whole_in(d, 0, static_cast<int>(r.h() - h));
    const Rect q{x, y, x + w, y + h};
    const Coat& c = d.chance(0.5f) ? k.dark : d.chance(0.6f) ? k.face : k.other;
    const float up = k.high * d.in(-0.5f, 1.0f), tone = d.in(-0.12f, 0.12f);
    s.e.raise(box_of(q, 0), up, 0.4f, Bevel::soft, false);
    s.e.dress(box_of(q, 0), c, tone);
    if (w <= 2 && h <= 2 && d.chance(0.35f)) {
      const Lab light = k.light[d.whole(0, 2)];
      lit(s, q, light, d.in(0.5f, 1.0f), 0, k.glow);
    }
  }
}

void big_lamp(Scene& s, const Rect& r, const Kit& k) {
  Dice& d = s.d;
  const float rim = std::min(r.w(), r.h()) > 6 ? whole_in(d, 1, 2) : 1.0f;
  const Rect in = r.inset(rim);
  if (in.w() < 1 || in.h() < 1) return;
  const int across = d.whole(1, 3);
  const float step = in.w() / static_cast<float>(across);
  const auto cut = [&](int i) { return std::floor(in.x0 + static_cast<float>(i) * step + 0.5f); };
  for (int i = 0; i < across; ++i) {  // one, or a row with a bar between
    const Rect q{cut(i), in.y0, cut(i + 1) - (i + 1 < across ? 1.0f : 0.0f), in.y1};
    if (q.w() < 1) return;
    s.e.raise(box_of(q, 0), -0.6f * k.high, 0.5f, Bevel::soft, false);
    const float bright = d.in(0.7f, 1.0f), spill = d.chance(0.7f) ? d.in(0.2f, 0.8f) : 0.0f;
    lit(s, q, k.light[0], bright, 0, spill);
  }
}

void module_in(Scene& s, const Rect& cell, const Kit& k) {
  Dice& d = s.d;
  const float edge = whole_in(d, 0, 1);
  const Rect r{cell.x0 + edge, cell.y0 + edge, cell.x1, cell.y1};
  if (r.w() < 2 || r.h() < 2) return;
  if (d.chance(0.65f)) {
    const Coat& c = d.chance(0.5f) ? k.face : d.chance(0.5f) ? k.other : k.dark;
    const float up = k.high * d.in(-0.6f, 1.0f), bevel = d.size(0.3f, 1.5f);
    block(s, r, c, up, bevel, d.in(-0.08f, 0.08f));
  }
  const float u = d.unit(), small = std::min(r.w(), r.h());
  if (u < 0.17f) {
    lamp_rows(s, r, k);
  } else if (u < 0.29f) {
    keys(s, r, k);
  } else if (u < 0.41f) {
    ribbon(s, r, k, true);
  } else if (u < 0.52f) {
    ribbon(s, r, k, false);
  } else if (u < 0.60f) {
    gauge(s, r, k);
  } else if (u < 0.69f) {
    louvre(s, r, k);
  } else if (u < 0.76f) {
    label(s, r, k);
  } else if (u < 0.90f) {
    crowd(s, r, k);
  } else if (small >= 8 && u < 0.95f) {
    screen(s, r.inset(1));
  } else {
    big_lamp(s, r, k);
  }
}

// Cuts a place in two, on the texels, until its parts are the size of a module.
void divide(Scene& s, const Rect& r, const Kit& k, float least) {
  Dice& d = s.d;
  const bool level = r.h() > r.w() * d.in(0.6f, 1.5f);
  const float len = level ? r.h() : r.w();
  if (len < 2 * least || (len < 30 && d.chance(0.3f))) return module_in(s, r, k);
  const float at = std::floor(d.in(least, len - least) + 0.5f);
  if (level) {
    divide(s, {r.x0, r.y0, r.x1, r.y0 + at}, k, least);
    divide(s, {r.x0, r.y0 + at, r.x1, r.y1}, k, least);
  } else {
    divide(s, {r.x0, r.y0, r.x0 + at, r.y1}, k, least);
    divide(s, {r.x0 + at, r.y0, r.x1, r.y1}, k, least);
  }
}

}  // namespace

void electronics(Scene& s, const Rect& r) {
  Dice& d = s.d;
  const Kit k = kit_of(s);
  const Coat& ground = d.chance(0.7f) ? k.dark : k.face;
  s.e.dress(box_of(r, 0), ground);
  const float least = d.size(4, 14);
  if (d.chance(0.2f))
    crowd(s, r, k);
  else
    divide(s, r, k, std::min(least, 0.5f * std::min(r.w(), r.h())));
  if (d.chance(0.25f)) ribbon(s, r, k, false);  // over everything
}

}  // namespace ge::blueprint::painter
