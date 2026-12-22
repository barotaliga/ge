// Whole walls (motifs.hpp): panels, masonry, planks, nuggets, rock, carvings, scales.
//
// ge:summary The painter's walls: panels split and split again, masonry, planks, nuggets, carvings
// ge:keywords panel masonry brick ashlar plank nugget cobble rock carving scales dents cracks painter
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include <algorithm>
#include <cmath>

#include "blueprint/painter/motifs.hpp"

namespace ge::blueprint::painter {

namespace {
size_t index_of(int x, int y) { return static_cast<size_t>(y) * kSide + static_cast<size_t>(x); }

template <class F>
void all_points(const F& f) {
  for (int y = 0; y < kSide; ++y)
    for (int x = 0; x < kSide; ++x) f(index_of(x, y), x, y);
}

const Cells& cells_near(float size) {
  const Cells* best = nullptr;
  for (const Cells& c : bank().cells)
    if (best == nullptr || std::fabs(c.size - size) < std::fabs(best->size - size)) best = &c;
  return *best;
}
}  // namespace

void panels(Scene& s, const Rect& r, int depth) {
  Dice& d = s.d;
  const float small = std::min(r.w(), r.h()), large = std::max(r.w(), r.h());
  if (depth > 0 && large > 10 && d.chance(0.8f)) {
    const bool across = r.w() > r.h() * (d.chance(0.8f) ? 1.0f : 0.5f);
    const float len = across ? r.w() : r.h();
    const int parts = d.chance(0.55f) ? 2 : d.whole(3, 5);
    float at = 0;
    const bool even = d.chance(0.5f);
    for (int i = 0; i < parts; ++i) {
      const float share = i + 1 == parts ? len - at
                          : even         ? len / static_cast<float>(parts)
                                         : (len - at) * d.in(0.15f, 0.7f);
      if (share < 1.5f) continue;
      Rect q = across ? Rect{r.x0 + at, r.y0, r.x0 + at + share, r.y1}
                      : Rect{r.x0, r.y0 + at, r.x1, r.y0 + at + share};
      if (i > 0 && s.on_grid) q = s.snap(q);
      panels(s, q, depth - 1);
      at += share;
    }
    return;
  }
  const Rect in = r.inset(d.chance(0.5f) ? 0.0f : d.size(0.3f, 1.5f));
  if (in.w() < 1 || in.h() < 1) return;
  const Coat c = d.chance(0.6f) ? coat_of(d, Kind::metal, s.mood) : painted_metal(d, s.mood);
  plate(s, in, d.chance(0.55f) ? &c : nullptr);
  const float room = std::min(in.w(), in.h());
  if (room < 3.5f) return;
  if (d.chance(0.35f)) rivet_frame(s, in);
  const Rect inner = in.inset(room * d.in(0.12f, 0.3f));
  if (small < 6) return;
  const float u = d.unit();
  if (u < 0.14f)
    vent(s, inner);
  else if (u < 0.22f)
    plate(s, inner, nullptr), plate(s, inner.inset(room * 0.1f), &c);
  else if (u < 0.28f)
    disc(s, inner);
  else if (u < 0.34f)
    screen(s, inner);
  else if (u < 0.39f)
    lamp(s, inner);
  else if (u < 0.45f)
    letters(s, {inner.x0, inner.y0, inner.x1, inner.y0 + std::min(inner.h(), d.in(3, 9))},
            d.chance(0.5f));
  else if (u < 0.52f)
    emblem(s, inner, d.chance(0.6f));
  else if (u < 0.56f)
    stripes(s, d.chance(0.5f)
                   ? inner
                   : Rect{inner.x0, inner.y0, inner.x1, inner.y0 + std::min(5.0f, inner.h())});
  else if (u < 0.62f)
    grille(s, inner);
  else if (u < 0.68f)
    clutter(s, inner, d.whole(3, 12));
}

// Blocks left rough from the chisel: what stands above the mortar broken into knobs.
void hew(Scene& s, float high) {
  Dice& d = s.d;
  const Cells& c = cells_near(d.size(2.6f, 9.0f));
  const int dx = d.whole(0, kSide - 1), dy = d.whole(0, kSide - 1);
  const Dip gap{&c.gap, dx, dy, false}, tone{&c.tone, dx, dy, false};
  const float tall = c.size * d.in(0.1f, 0.35f), bevel = c.size * d.in(0.15f, 0.5f),
              odd = d.in(0.0f, 0.8f), dark = d.in(0.0f, 0.5f), vary = d.in(0.0f, 0.12f);
  const Bevel shape = d.chance(0.7f) ? Bevel::round : Bevel::soft;
  all_points([&](size_t i, int x, int y) {
    const float in = ramp(0.35f * high, 0.95f * high, s.e.z.v[i]);
    if (in <= 0) return;
    const float t = tone.at(x, y), knob = bevelled(shape, gap.at(x, y) / bevel);
    s.e.z.v[i] += in * tall * (knob * (1 - odd * t) - 0.6f);
    const Lab p = s.e.colour.get(i);
    const float k = (1 - dark * (1 - knob)) * (1 + vary * 2 * (t - 0.5f) / std::max(0.2f, p.l));
    s.e.colour.set(i, p * mix(1.0f, std::max(0.3f, k), in));
  });
}

void masonry(Scene& s) {
  Dice& d = s.d;
  const float u = d.unit();
  const Kind kind = u < 0.4f ? Kind::brick : u < 0.9f ? Kind::stone : Kind::plaster;
  const int across = u < 0.4f ? d.whole(2, 8) : d.whole(1, 5),
            rows = std::max(1, static_cast<int>(static_cast<float>(across) * d.in(0.8f, 2.4f)));
  Coat mortar = coat_of(d, d.chance(0.6f) ? Kind::dirt : Kind::plaster, s.mood);
  mortar.base = mortar.base * d.in(0.35f, 1.3f), mortar.second = mortar.base * d.in(0.7f, 1.1f);
  const Shape all = box_of(kTile, 0);
  s.e.dress(all, mortar);
  const float tall = static_cast<float>(kTexels) / static_cast<float>(rows),
              wide = static_cast<float>(kTexels) / static_cast<float>(across);
  const float small = std::min(tall, wide);
  const float joint = std::min(small * 0.2f, d.size(0.25f, 1.6f)), high = d.size(0.4f, 2.6f),
              bevel = std::min(small * 0.4f, d.size(0.4f, 4.0f));
  const float corner = d.in(0.0f, 0.3f) * small,
              ragged = d.chance(0.6f) ? d.size(0.03f, 0.55f) : 0.0f, uneven = d.in(0.0f, 0.6f);
  const float shift = d.chance(0.8f)   ? 0.5f
                      : d.chance(0.5f) ? 0.0f
                                       : d.in(0.2f, 0.5f),
              vary = d.in(0.0f, 0.12f), jag = d.chance(0.35f) ? d.in(0.05f, 0.3f) : 0.0f;
  const Bevel shape = any_hard_kind(d) == Kind::metal ? Bevel::round : Bevel::soft;
  const Coat one = coat_of(d, kind, s.mood), two = coat_of(d, kind, s.mood);
  const float mixed = d.chance(0.4f) ? d.in(0.05f, 0.5f) : 0.0f;
  for (int j = 0; j < rows; ++j) {
    const float y0 = static_cast<float>(j) * tall;
    float cut_first = 0, cut = 0;
    for (int i = 0; i < across; ++i) {
      const float next = i + 1 == across ? cut_first : jag * wide * d.in(-1, 1);
      const float x0 = (static_cast<float>(i) + shift * static_cast<float>(j & 1)) * wide;
      Rect q{x0 + cut + joint, y0 + joint, x0 + wide + next - joint, y0 + tall - joint};
      cut = next;
      const auto lay = [&](const Rect& b) {
        const Rect g = s.snap(b);
        if (g.w() < 0.8f || g.h() < 0.8f) return;
        Shape o = box_of(g, corner);
        o.ragged = ragged, o.stray = dip(d, bank().grit);
        const float lift_ = high * (1 + uneven * d.in(-1, 1));
        s.e.raise(o, lift_, bevel, shape, false);
        Coat c = d.chance(mixed) ? two : one;
        c.tone_at = dip(d, bank().cloud), c.first_at = dip(d, bank().cloud),
        c.fine_at = dip(d, bank().grit);
        s.e.dress(o, c, vary * d.in(-1, 1));
      };
      if (kind == Kind::stone && jag > 0 && q.w() > 10 && q.h() > 8 &&
          d.chance(0.35f)) {  // two small for one large
        const float t = q.y0 + q.h() * d.in(0.3f, 0.7f);
        lay({q.x0, q.y0, q.x1, t - joint}), lay({q.x0, t + joint, q.x1, q.y1});
      } else {
        lay(q);
      }
    }
    cut_first = 0;
  }
  if (kind != Kind::plaster && d.chance(0.3f)) hew(s, high);
}

void planks(Scene& s) {
  Dice& d = s.d;
  const bool down = d.chance(0.65f);
  const int n = d.whole(1, 9);
  const float wide = static_cast<float>(kTexels) / static_cast<float>(n),
              gap = std::min(wide * 0.12f, d.size(0.2f, 1.2f));
  const Coat base = coat_of(d, Kind::wood, s.mood);
  Coat dark = base;
  dark.base = base.base * 0.35f, dark.second = dark.base, dark.first_from = 9;
  s.e.dress(box_of(kTile, 0), dark);
  const float high = d.in(0.4f, 1.8f), vary = d.in(0.0f, 0.1f);
  const bool nails = d.chance(0.5f);
  const float nail = d.size(0.5f, 1.3f), nail_y = d.in(3, 30);
  for (int i = 0; i < n; ++i) {
    const float a = static_cast<float>(i) * wide + gap, b = static_cast<float>(i + 1) * wide - gap;
    const Rect q = s.snap(down ? Rect{a, -1, b, kTexels + 1} : Rect{-1, a, kTexels + 1, b});
    Shape o = box_of(q, 0);
    o.ragged = d.chance(0.5f) ? d.in(0.0f, 0.3f) : 0, o.stray = dip(d, bank().streak),
    o.stray.turned = !down;
    s.e.raise(o, high * d.in(0.7f, 1.3f), d.in(0.4f, 1.5f), Bevel::soft, false);
    Coat c = base;
    for (Dip* p : {&c.first_at, &c.tone_at, &c.fine_at})
      *p = dip(d, bank().streak), p->turned = !down;
    s.e.dress(o, c, vary * d.in(-1, 1));
    if (d.chance(0.35f)) {  // a board's end
      const float t = d.in(0, kTexels);
      const Shape e =
          box_of(down ? Rect{a, t - 0.3f, b, t + 0.3f} : Rect{t - 0.3f, a, t + 0.3f, b}, 0);
      s.e.raise(e, -high, 0.3f, Bevel::soft, false);
      s.e.dress(e, dark);
    }
    if (nails && wide > 4) {
      const float m = 0.5f * (a + b), off = d.chance(0.5f) ? 0 : wide * 0.25f;
      for (int k = 0; k < 2; ++k) {
        const float t = nail_y + static_cast<float>(k) * 32;
        rivet(s, down ? m - off : t, down ? t : m - off, nail, nullptr);
        if (off > 0) rivet(s, down ? m + off : t, down ? t : m + off, nail, nullptr);
      }
    }
  }
  if (d.chance(0.45f)) {  // iron bands
    const Coat iron = coat_of(d, Kind::metal, s.mood);
    const int bands = d.whole(1, 2);
    const float w = d.in(3, 11), first = d.in(0, 20);
    for (int k = 0; k < bands; ++k) {
      const float t = first + static_cast<float>(k) * 32;
      const Rect q = down ? Rect{-1, t, kTexels + 1, t + w} : Rect{t, -1, t + w, kTexels + 1};
      const Shape o = box_of(s.snap(q), 0);
      s.e.raise(o, d.in(0.5f, 1.8f), d.in(0.4f, 1.2f), Bevel::chamfer, true);
      s.e.dress(o, iron);
      const int bolts = d.whole(2, 8);
      const float size = std::min(w * 0.35f, d.in(0.6f, 2.0f));
      for (int i = 0; i < bolts; ++i) {
        const float p = (static_cast<float>(i) + 0.5f) * kTexels / static_cast<float>(bolts);
        rivet(s, down ? p : t + w * 0.5f, down ? t + w * 0.5f : p, size, nullptr);
      }
    }
  }
}

void nuggets(Scene& s) {
  Dice& d = s.d;
  const Cells& c = cells_near(d.size(2.6f, 22.0f));
  const int dx = d.whole(0, kSide - 1), dy = d.whole(0, kSide - 1);
  const Dip gap{&c.gap, dx, dy, false}, tone{&c.tone, dx, dy, false}, lean{&c.lean, dx, dy, false};
  const float joint = d.size(0.1f, 0.12f * c.size + 0.15f), high = c.size * d.in(0.08f, 0.32f),
              bevel = c.size * d.in(0.12f, 0.5f);
  const float tilt = d.in(0.0f, 0.18f) * (d.chance(0.6f) ? 1.0f : 0.0f), vary = d.in(0.0f, 0.13f),
              odd = d.in(0.0f, 1.0f);
  const float pick = d.unit();
  const Kind kind = pick < 0.65f ? Kind::stone : pick < 0.8f ? Kind::glass : any_hard_kind(d);
  const Coat top = coat_of(d, kind, s.mood);
  // Panes of glass stand in lead, each its own shade; stones in earth or moss.
  const bool panes = kind == Kind::glass;
  Coat low = coat_of(d, panes ? Kind::metal : d.chance(0.4f) ? Kind::grass : Kind::dirt, s.mood);
  low.base = low.base * d.in(panes ? 0.1f : 0.4f, panes ? 0.6f : 1.0f);
  low.second = low.second * (panes ? 0.3f : 0.6f);
  const float shade = panes ? d.in(0.0f, 1.2f) : 0.0f;
  const Shape all = box_of(kTile, 0);
  s.e.dress(all, low);
  Easel over = s.e;
  over.dress(all, top);
  const Bevel shape = d.chance(0.6f) ? Bevel::round : Bevel::soft;
  const Dip stray = dip(d, bank().grit);
  const float ragged = d.chance(0.5f) ? d.in(0.0f, 0.5f) : 0;
  all_points([&](size_t i, int x, int y) {
    const float in = gap.at(x, y) - joint + ragged * stray.at(x, y),
                w = clamp01(0.5f + in * kFine * 0.5f);
    if (w <= 0) return;
    const float t = tone.at(x, y);
    s.e.z.v[i] = mix(s.e.z.v[i],
                     over.z.v[i] + high * (1 - odd * 0.6f * t) * bevelled(shape, in / bevel) +
                         tilt * lean.at(x, y),
                     w);
    const Lab p = over.colour.get(i);
    s.e.colour.set(
        i, s.e.colour.get(i) * (1 - w) +
               p * std::max(0.3f, 1 + (shade + vary * 2 / std::max(0.2f, p.l)) * (t - 0.5f)) * w);
    s.e.rough.v[i] = mix(s.e.rough.v[i], over.rough.v[i], w),
    s.e.metal.v[i] = mix(s.e.metal.v[i], over.metal.v[i], w);
    if (w > 0.5f) s.e.kind[i] = over.kind[i];
  });
}

void rock(Scene& s) {
  Dice& d = s.d;
  const float u = d.unit();
  Coat c = coat_of(d, u < 0.45f ? Kind::stone : u < 0.68f ? Kind::dirt : Kind::grass, s.mood);
  s.e.dress(box_of(kTile, 0), c);
  const Cells& facets = cells_near(d.size(4.0f, 22.0f));
  const int dx = d.whole(0, kSide - 1), dy = d.whole(0, kSide - 1);
  const Dip lean{&facets.lean, dx, dy, false}, gap{&facets.gap, dx, dy, false};
  const Dip ridge = dip(d, bank().ridge), swell = dip(d, bank().cloud);
  const float a = d.chance(0.5f) ? d.in(0.1f, 0.4f) : 0, b = d.chance(0.6f) ? d.in(0.2f, 1.8f) : 0,
              e = d.in(0.2f, 1.6f);
  const float dark = d.in(0.0f, 0.12f);
  all_points([&](size_t i, int x, int y) {
    const float r = ridge.at(x, y), v = swell.at(x, y);
    s.e.z.v[i] +=
        a * lean.at(x, y) + b * r + e * v + (a > 0 ? 0.15f * std::min(gap.at(x, y), 2.0f) : 0);
    s.e.colour.set(i, s.e.colour.get(i) * std::max(0.3f, 1 + dark * (r + v) / 0.4f));
  });
  if (d.chance(0.3f)) cracks(s);
}

// Something modelled by hand: soft lumps and hollows, one half the mirror of the other.
void carving(Scene& s, const Rect& r, const Coat& c) {
  Dice& d = s.d;
  const float mx = 0.5f * (r.x0 + r.x1), my = 0.5f * (r.y0 + r.y1), half = 0.5f * r.w(),
              tall = 0.5f * r.h();
  Plane lump(kSide, kSide), mask(kSide, kSide);
  const int parts = d.whole(5, 22);
  for (int k = 0; k < parts; ++k) {
    Shape o;
    o.form = d.chance(0.75f) ? Form::ellipse : Form::stroke;
    const bool first = k == 0;
    o.hx = half * (first ? d.in(0.5f, 0.85f) : d.size(0.06f, 0.5f)),
    o.hy = tall * (first ? d.in(0.5f, 0.9f) : d.size(0.06f, 0.5f));
    if (o.form == Form::stroke) o.hy = std::min(o.hy, half * 0.12f) + 0.3f;
    const float turn = first ? 0 : d.in(-0.25f, 0.25f),
                off = first || d.chance(0.25f) ? 0 : half * d.in(0.1f, 0.85f);
    const float y = first ? my : my + tall * d.in(-0.85f, 0.85f);
    const float small = std::min(o.hx, o.hy),
                h = small * d.in(0.35f, 0.9f) * (first || d.chance(0.6f) ? 1.0f : -1.0f);
    for (int side = -1; side <= (off > 0 ? 1 : -1); side += 2) {
      Shape m = o;
      m.x = mx + static_cast<float>(side) * off, m.y = y, m.turn = static_cast<float>(side) * turn;
      m = settled(m);
      s.e.each(m, 0, [&](size_t i, float dist, int, int) {
        const float t = bevelled(Bevel::round, -dist / small);
        lump.v[i] += h * t;
        mask.v[i] = std::max(mask.v[i], clamp01(-dist * 2));
      });
    }
  }
  lump = blurred(lump, d.in(1.5f, 6.0f));
  const Shape all = box_of(r, 0);
  Easel over = s.e;
  over.dress(all, c);
  all_points([&](size_t i, int, int) {
    const float w = mask.v[i];
    s.e.z.v[i] = mix(s.e.z.v[i], over.z.v[i], w) + lump.v[i];
    s.e.colour.set(i, s.e.colour.get(i) * (1 - w) + over.colour.get(i) * w);
    s.e.rough.v[i] = mix(s.e.rough.v[i], over.rough.v[i], w),
    s.e.metal.v[i] = mix(s.e.metal.v[i], over.metal.v[i], w);
    if (w > 0.5f) s.e.kind[i] = over.kind[i];
  });
}

void scales(Scene& s) {
  Dice& d = s.d;
  const Coat c =
      d.chance(0.6f) ? coat_of(d, Kind::metal, s.mood) : coat_of(d, any_hard_kind(d), s.mood);
  s.e.dress(box_of(kTile, 0), c);
  const int n = d.whole(1, 8),
            rows = 2 * std::max(1, static_cast<int>(static_cast<float>(n) * d.in(0.7f, 1.4f)));
  const float w = static_cast<float>(kTexels) / static_cast<float>(n),
              h = static_cast<float>(kTexels) / static_cast<float>(rows);
  const float edge = std::min(w * 0.1f, d.size(0.25f, 1.2f)), up = d.in(0.5f, 2.2f),
              vary = d.in(0.0f, 0.08f);
  const bool round = d.chance(0.6f);
  const Coat two = coat_of(d, c.kind, s.mood);
  // From the bottom up, so that each row lies over the one below it.
  for (int j = rows - 1; j >= 0; --j)
    for (int i = 0; i < n; ++i) {
      Shape o;
      o.form = round ? Form::ellipse : Form::cut;
      o.x = (static_cast<float>(i) + 0.5f * static_cast<float>(j & 1) + 0.5f) * w,
      o.y = (static_cast<float>(j) + 0.5f) * h;
      o.hx = w * 0.52f, o.hy = h * 1.05f, o.r = w * 0.35f;
      s.e.groove(o, edge, up * 0.6f);
      s.e.raise(o, up * 0.5f, edge * 2, Bevel::soft, false);
      Coat k = d.chance(0.3f) ? two : c;
      k.tone_at = dip(d, bank().cloud), k.first_at = dip(d, bank().cloud);
      s.e.dress(o, k, vary * d.in(-1, 1));
    }
}

void crosshatch(Scene& s) {
  Dice& d = s.d;
  const int n = d.whole(4, 22);
  const float step = static_cast<float>(kTexels) / static_cast<float>(n),
              h = std::min(step * 0.3f, d.in(0.2f, 1.2f));
  const bool dots = d.chance(0.5f), lean = d.chance(0.6f);
  all_points([&](size_t i, int x, int y) {
    const float px = static_cast<float>(x) * kPixel / step,
                py = static_cast<float>(y) * kPixel / step;
    const float u = lean ? px + py : px, v = lean ? px - py : py;
    const float a = std::fabs(u - std::floor(u) - 0.5f) * 2,
                b = std::fabs(v - std::floor(v) - 0.5f) * 2;
    s.e.z.v[i] += h * (dots ? ramp(0.35f, 0.75f, 1 - std::sqrt(a * a + b * b) * 0.8f)
                            : ramp(0.6f, 0.95f, std::max(a, b)));
  });
}

void dents(Scene& s, int count) {
  Dice& d = s.d;
  const float low = d.chance(0.6f) ? 0.4f : 1.5f;
  const bool dark = d.chance(0.5f);
  for (int k = 0; k < count; ++k) {
    Shape o;
    o.form = Form::ellipse;
    o.x = d.in(0, kTexels), o.y = d.in(0, kTexels);
    o.hx = d.size(low, low * 5), o.hy = o.hx * d.in(0.4f, 1.0f), o.turn = d.unit();
    o = settled(o);
    const float deep = std::min(o.hx, o.hy) * d.in(0.15f, 0.7f);
    s.e.raise(o, -deep, o.hy, Bevel::round, false);
    if (dark)
      s.e.each(o, 0, [&](size_t i, float dist, int, int) {
        s.e.colour.set(i, s.e.colour.get(i) * (1 - 0.3f * clamp01(-dist * 2)));
      });
  }
}

void cracks(Scene& s) {
  Dice& d = s.d;
  const int count = d.whole(1, 5);
  for (int k = 0; k < count; ++k) {
    float x = d.in(0, kTexels), y = d.in(0, kTexels), a = d.unit(), w = d.size(0.2f, 0.8f);
    const int legs = d.whole(4, 16);
    for (int i = 0; i < legs && w > 0.1f; ++i) {
      const float len = d.in(1.5f, 5);
      Shape o;
      o.form = Form::stroke, o.hx = 0.5f * len, o.hy = w, o.turn = a;
      o.x = x + 0.5f * len * cosine(a), o.y = y + 0.5f * len * sine(a);
      o = settled(o);
      s.e.raise(o, -w * 2, w, Bevel::soft, false);
      s.e.each(o, 0, [&](size_t n, float dist, int, int) {
        s.e.colour.set(n, s.e.colour.get(n) * (1 - 0.5f * clamp01(-dist / w)));
      });
      x += len * cosine(a), y += len * sine(a);
      a += d.in(-0.16f, 0.16f), w *= d.in(0.8f, 1.02f);
    }
  }
}

// Works seen through an open cover: ladders of thin bars, banks of small blocks and frames, a texel
// or two wide, packed over a dark floor.
void machine(Scene& s) {
  Dice& d = s.d;
  Coat deep = coat_of(d, Kind::metal, s.mood);
  deep.base = deep.base * d.in(0.15f, 0.6f), deep.second = deep.base * d.in(0.6f, 1.2f);
  s.e.dress(box_of(kTile, 0), deep);
  Coat coats[3] = {coat_of(d, Kind::metal, s.mood), coat_of(d, Kind::metal, s.mood),
                   painted_metal(d, s.mood)};
  const int groups = d.whole(12, 40);
  const float corner = d.chance(0.5f) ? 0.0f : d.in(0.2f, 0.9f), high = d.size(0.4f, 2.0f);
  for (int g = 0; g < groups; ++g) {
    const float w = d.size(4, 34), h = d.size(4, 34), x = d.in(-4, kTexels - 4),
                y = d.in(-4, kTexels - 4);
    const Coat& c = coats[d.chance(0.6f) ? 0 : d.whole(1, 2)];
    const float up = high * d.in(0.4f, 1.3f), bevel = d.size(0.2f, 1.0f);
    const auto piece = [&](Rect q) {
      q = s.snap(q);
      if (q.w() < 0.7f || q.h() < 0.7f) return;
      const Shape o = box_of(q, corner);
      s.e.raise(o, up, bevel, Bevel::round, true);
      s.e.dress(o, c, d.in(-0.06f, 0.06f));
    };
    const float u = d.unit(), pitch = d.size(1.8f, 6.0f), thick = pitch * d.in(0.35f, 0.75f);
    if (u < 0.6f) {  // a ladder of bars, their ends uneven or not
      const bool level = d.chance(0.65f);
      const float uneven = d.chance(0.5f) ? d.in(0.0f, 0.5f) : 0.0f, run = level ? w : h;
      for (float t = 0; t + thick <= (level ? h : w); t += pitch) {
        const float a = run * uneven * d.unit(), b = run * (1 - uneven * d.unit());
        piece(level ? Rect{x + a, y + t, x + b, y + t + thick}
                    : Rect{x + t, y + a, x + t + thick, y + b});
      }
    } else if (u < 0.85f) {  // a bank of blocks
      const float pitch_y = pitch * d.in(0.7f, 2.0f);
      const int nx = std::max(1, static_cast<int>(std::min(w, 16.0f) / pitch)),
                ny = std::max(1, static_cast<int>(std::min(h, 16.0f) / pitch_y));
      for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
          const float px = x + static_cast<float>(i) * pitch,
                      py = y + static_cast<float>(j) * pitch_y;
          piece({px, py, px + thick, py + pitch_y * 0.7f});
        }
    } else {  // a frame
      piece({x, y, x + w, y + thick}), piece({x, y + h - thick, x + w, y + h});
      piece({x, y, x + thick, y + h}), piece({x + w - thick, y, x + w, y + h});
    }
  }
  const int lights = d.chance(0.5f) ? d.whole(1, 12) : 0;
  for (int i = 0; i < lights; ++i) {
    const float r = d.size(0.8f, 3.0f), x = d.in(4, 60), y = d.in(4, 60);
    screen(s, s.snap(Rect{x - r, y - r, x + r, y + r}));
  }
}

}  // namespace ge::blueprint::painter
