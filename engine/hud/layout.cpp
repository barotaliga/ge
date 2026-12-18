// The HUD as data, defined: the anchors' words, the table, the frame, the stacks and the two
// clearance rules, each kind's draw, the fade, and a place's properties set from words and reset.
// The console's side (hud_element, the cvars, the layout file) is layout_console.cpp's.
//
// ge:summary The HUD layout defined: elements placed and drawn, a place set from words and reset
// ge:keywords hud layout draw stack under-corners fade anchor-name anchor-from set_place
// ge:keywords reset_place place_text prop
// ge:skill ui console
// ge:test tests/hud_layout_test.cpp
#include "hud/layout.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <utility>

#include "core/num_text.hpp"

namespace ge::hud {

namespace {

constexpr std::array<std::string_view, 9> kAnchorNames = {"top_left",    "top",    "top_right",
                                                          "left",        "center", "right",
                                                          "bottom_left", "bottom", "bottom_right"};

bool meets(const ui::Rect& a, const ui::Rect& b) {
  return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

// The nine stacks of a frame's draw and the boxes each has taken.
struct Stacks {
  const Frame* f;
  float gap;
  std::array<std::optional<Stack>, 9> stack;
  std::array<std::vector<ui::Rect>, 9> boxes;

  // A box of `w` x `h` at `a`, the next in its stack. `under_corners` decides the stack's drop
  // when it is the first box at a middle anchor of the top or bottom row.
  ui::Rect next(Anchor a, float w, float h, bool under_corners) {
    const auto i = static_cast<size_t>(a);
    if (!stack[i]) {
      float drop = 0;
      const size_t row = i / 3;
      if (under_corners && i % 3 == 1 && row != 1) {
        const ui::Rect first = place(*f, a, w, h);
        const size_t l = row * 3, r = row * 3 + 2;
        bool met = false;
        for (const size_t c : {l, r})
          for (const ui::Rect& b : boxes[c]) met |= meets(first, b);
        if (met) {
          const float used =
              std::max(stack[l] ? stack[l]->used() : 0.0f, stack[r] ? stack[r]->used() : 0.0f);
          drop = (used + gap) * (row == 0 ? 1.0f : -1.0f);
        }
      }
      stack[i].emplace(*f, a, gap, 0.0f, drop);
    }
    Stack& s = *stack[i];  // NOLINT(bugprone-unchecked-optional-access): emplaced above
    const ui::Rect r = s.next(w, h);
    boxes[i].push_back(r);
    return r;
  }
};

ui::Rect moved(ui::Rect r, float dx, float dy) {
  r.x += dx;
  r.y += dy;
  return r;
}

}  // namespace

std::string_view anchor_name(Anchor a) { return kAnchorNames[static_cast<size_t>(a)]; }

std::optional<Anchor> anchor_from(std::string_view word) {
  for (size_t i = 0; i < kAnchorNames.size(); ++i)
    if (kAnchorNames[i] == word) return static_cast<Anchor>(i);
  return std::nullopt;
}

int Layout::add(const ElementSpec& spec) {
  Element& e = elements_.emplace_back();
  e.id = std::string(spec.id);
  e.help = std::string(spec.help);
  e.parent = std::string(spec.parent);
  e.spec = spec;
  e.spec.id = e.id;
  e.spec.help = e.help;
  e.spec.parent = e.parent;
  e.under = spec.under.empty() ? -1 : find(spec.under);
  e.spec.under = {};
  e.place = {
      spec.show, std::string(anchor_name(spec.anchor)), spec.x, spec.y, spec.scale, spec.alpha,
      e.parent,  std::string(anchor_name(spec.attach))};
  return static_cast<int>(elements_.size() - 1);
}

int Layout::find(std::string_view id) const {
  for (size_t i = 0; i < elements_.size(); ++i)
    if (elements_[i].id == id) return static_cast<int>(i);
  return -1;
}

Frame Layout::frame(int width, int height, const Style& style, Insets insets) const {
  Style s = style;
  s.margin = static_cast<float>(margin);
  Frame f = frame_for(width, height, s, insets);
  if (scale != 1) f.scale *= static_cast<float>(scale);
  return f;
}

namespace {

// The point `a` of `r`.
ui::Vec2 point_of(const ui::Rect& r, Anchor a) {
  const int col = static_cast<int>(a) % 3, row = static_cast<int>(a) / 3;
  return {r.x + r.w * 0.5f * static_cast<float>(col), r.y + r.h * 0.5f * static_cast<float>(row)};
}

Strip strip_of(const Element& e, const Style& st) {
  const Content& c = e.content;
  return Strip{&c.cells, c.density, c.face != nullptr ? *c.face : st.value_face, st.shadow};
}

bool picture_kind(Kind k) { return k == Kind::picture || k == Kind::digits || k == Kind::strip; }

// The picture kinds' size at one screen px per picture pixel.
Anchor flip(Anchor a) {
  const int col = static_cast<int>(a) % 3, row = static_cast<int>(a) / 3;
  return static_cast<Anchor>(row * 3 + (2 - col));
}

Size natural(const Element& e, const Style& st) {
  const Content& c = e.content;
  switch (e.spec.kind) {
    case Kind::picture:
      return measure(Picture{c.image, c.color, c.density}, 1);
    case Kind::digits:
      return measure(Digits{c.sheet, c.value, e.spec.digit_cells, c.alt, c.color}, 1);
    case Kind::strip:
      return measure(e.spec.strip, strip_of(e, st), 1);
    default:
      return {0, 0};
  }
}

}  // namespace

std::vector<Placed> Layout::draw(ui::DrawList& dl, const Frame& f, const Style& st) {
  std::vector<Placed> placed;
  Stacks stacks{&f, f.px(st.gap), {}, {}};
  for (size_t ei = 0; ei < elements_.size(); ++ei) {
    Element& e = elements_[ei];
    e.shown = false;
    const Content& c = e.content;
    if (!c.on || !e.place.show || (e.spec.kind == Kind::feed && c.feed == nullptr)) continue;
    // Mirrored (a HUD swapped to the other side), every element but the fixed ones takes the
    // other column's anchor and attach point and the other way along x.
    const bool flipped = mirror && !e.spec.fixed_side;
    Anchor a = anchor_from(e.place.anchor).value_or(e.spec.anchor);
    if (flipped) a = flip(a);
    // A parent declared before this element and shown this frame; a hidden one hands it on to
    // its own parent (a loadout over a stock that is off hangs where the stock would); with no
    // ancestor shown it stands alone.
    const Element* parent = nullptr;
    for (std::string_view name = e.place.parent; !name.empty() && parent == nullptr;) {
      const int pi = find(name);
      if (pi < 0 || static_cast<size_t>(pi) >= ei) break;
      const Element& up = elements_[static_cast<size_t>(pi)];
      if (up.shown)
        parent = &up;
      else
        name = up.place.parent;
    }
    Frame fe = f;
    fe.scale = (parent ? parent->drawn_scale : f.scale) * static_cast<float>(e.place.scale);
    float dx =
        (flipped ? -1.0f : 1.0f) * (parent ? static_cast<float>(e.place.x) * parent->drawn_unit
                                           : static_cast<float>(e.place.x) * f.safe.w);
    float dy = parent ? static_cast<float>(e.place.y) * parent->drawn_unit
                      : static_cast<float>(e.place.y) * f.safe.h;
    // The picture kinds' unit: screen px per picture pixel, fitted and snapped.
    float u = fe.scale * e.spec.unit;
    if (picture_kind(e.spec.kind)) {
      const Size n = natural(e, st);
      if (e.spec.fit > 0 && n.w * u > e.spec.fit * f.safe.w && n.w > 0)
        u = e.spec.fit * f.safe.w / n.w;
      if (e.spec.snap && u >= 1) u = static_cast<float>(static_cast<int>(u));
      fe.scale = u / e.spec.unit;
      dx += c.shift_x * u;  // the player's own nudge, in art pixels
      dy += c.shift_y * u;
    }
    const ui::Align align = align_of(a);
    const size_t mark = dl.size();
    const bool corners = e.spec.under_corners;
    ui::Rect box;
    auto slot = [&](float w, float h) {
      ui::Rect r;
      if (parent != nullptr) {
        Anchor at = anchor_from(e.place.attach).value_or(e.spec.attach);
        if (flipped) at = flip(at);
        const ui::Vec2 p = point_of(parent->drawn, a);
        const ui::Vec2 o = point_of({0, 0, w, h}, at);
        r = {p.x - o.x + dx, p.y - o.y + dy, w, h};
      } else {
        r = moved(stacks.next(a, w, h, corners), dx, dy - (a == Anchor::center ? view_rise : 0));
        // Flush: on the screen's own edge, past the margin and the insets (a status bar with no
        // world showing under it).
        if (e.spec.flush) {
          const int row = static_cast<int>(a) / 3;
          if (row == 2) r.y = static_cast<float>(f.height) - h;
          if (row == 0) r.y = 0;
        }
      }
      if (e.under >= 0) {
        const Element& un = elements_[static_cast<size_t>(e.under)];
        if (un.shown) r.y = std::max(r.y, un.drawn.bottom() + stacks.gap);
      }
      return r;
    };
    switch (e.spec.kind) {
      case Kind::readout: {
        const Readout r{c.value, c.caption, c.color};
        const Size z = measure(fe, st, r);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, r, box, align);
        break;
      }
      case Kind::big: {
        const Big b{c.value, c.unit, c.caption, c.color};
        const Size z = measure(fe, st, b);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, b, box, align);
        break;
      }
      case Kind::bar: {
        Meter m = e.spec.bar;
        m.value = c.level;
        m.fill = c.color;
        const Size mz = measure(fe, m);
        const ui::Rect rb = slot(mz.w, mz.h);
        hud::draw(dl, fe, st, m, rb);
        box = rb;
        if (!c.caption.empty()) {
          const Readout said{"", c.caption, c.color};
          const Size sz = measure(fe, st, said);
          const ui::Rect rs = slot(std::max(sz.w, mz.w), sz.h);
          hud::draw(dl, fe, st, said, rs, align);
          box.h = rs.bottom() - rb.y;
        }
        break;
      }
      case Kind::pips: {
        Pips p = e.spec.pips;
        p.count = c.count;
        p.lit = c.lit;
        p.blink_off = c.blink_off;
        p.color = c.color;
        const Size z = measure(fe, p);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, p, box);
        break;
      }
      case Kind::banner: {
        const Banner b{c.value, c.caption, c.color, e.spec.banner_plate};
        const Size z = measure(fe, st, b);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, b, box);
        break;
      }
      case Kind::feed: {
        const float w = std::min(e.spec.feed_w, (fe.safe.w / fe.scale) * e.spec.feed_share);
        box = draw_feed(dl, fe, st, *c.feed, c.t, a, e.spec.feed_size, w, dx, dy);
        break;
      }
      case Kind::picture: {
        const Picture p{c.image, c.color, c.density};
        const Size z = measure(p, u);
        box = slot(z.w, z.h);
        hud::draw(dl, p, box, u);
        break;
      }
      case Kind::digits: {
        const Digits d{c.sheet, c.value, e.spec.digit_cells, c.alt, c.color};
        const Size z = measure(d, u);
        box = slot(z.w, z.h);
        hud::draw(dl, d, box, u);
        break;
      }
      case Kind::strip: {
        const Strip sp = strip_of(e, st);
        const Size z = measure(e.spec.strip, sp, u);
        box = slot(z.w, z.h);
        hud::draw(dl, e.spec.strip, sp, box, u, flipped);
        break;
      }
      case Kind::ring: {
        const Ring r{c.level, c.color, c.over, st.track};
        RingShape shape = e.spec.ring;
        if (flipped) {  // the arc reflected across the vertical: its ends swap sides
          shape.from_deg = 360 - e.spec.ring.to_deg;
          shape.to_deg = 360 - e.spec.ring.from_deg;
          shape.reverse = !shape.reverse;
        }
        const Size z = measure(fe, shape);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, shape, r, box);
        break;
      }
      case Kind::dial: {
        const Dial& d = e.spec.dial;
        const DialReading r{ease_needle(e.needle, c.number, c.t, d.settle), c.value, c.unit,
                            c.color};
        const Size z = measure(fe, d);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, d, r, box);
        break;
      }
      case Kind::wind: {
        const WindReading r{c.heading,   c.felt_x, c.felt_z, c.weather, c.weather_x,
                            c.weather_z, c.value,  c.unit,   c.color};
        const Size z = measure(fe, st, e.spec.wind);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, e.spec.wind, r, box);
        break;
      }
      case Kind::compass: {
        const Size z = measure(fe, e.spec.compass);
        box = slot(z.w, z.h);
        hud::draw(dl, fe, st, e.spec.compass, {c.heading, c.marks, c.color}, box);
        break;
      }
    }
    const float fade = static_cast<float>(e.place.alpha * alpha);
    if (fade != 1) dl.fade(mark, fade);
    e.drawn = box;
    e.drawn_scale = fe.scale;
    e.drawn_unit = picture_kind(e.spec.kind) ? u : fe.scale;
    e.shown = true;
    placed.push_back({e.id, box});
  }
  return placed;
}

namespace {

constexpr std::array<std::string_view, kProps> kPropNames = {"show",  "anchor", "x",      "y",
                                                             "scale", "alpha",  "parent", "attach"};

std::string number_words(double v) { return core::num::to_string(v); }

// `value` as a number in [lo, hi], or what is wrong with it.
std::string read_number(std::string_view value, double lo, double hi, double& out) {
  double v = 0;
  if (!console::parse_number(value, v)) return "\"" + std::string(value) + "\" is not a number";
  if (v < lo || v > hi)
    return std::string(value) + " is outside " + number_words(lo) + ".." + number_words(hi);
  out = v;
  return {};
}

}  // namespace

std::string_view prop_name(Prop p) { return kPropNames[static_cast<size_t>(p)]; }

std::optional<Prop> prop_from(std::string_view word) {
  for (size_t i = 0; i < kPropNames.size(); ++i)
    if (kPropNames[i] == word) return static_cast<Prop>(i);
  return std::nullopt;
}

std::string Layout::set_place(int i, Prop p, std::string_view value) {
  Element& e = elements_[static_cast<size_t>(i)];
  ElementPlace& pl = e.place;
  // A child's offsets are in its parent's units (picture px), a top-level one's shares.
  const double reach = pl.parent.empty() ? 1 : 4096;
  switch (p) {
    case Prop::show: {
      if (value != "0" && value != "1") return "\"" + std::string(value) + "\" is neither 0 nor 1";
      pl.show = value == "1";
      return {};
    }
    case Prop::anchor:
    case Prop::attach: {
      if (!anchor_from(value)) return "\"" + std::string(value) + "\" is none of the nine anchors";
      (p == Prop::anchor ? pl.anchor : pl.attach) = std::string(value);
      return {};
    }
    case Prop::x:
      return read_number(value, -reach, reach, pl.x);
    case Prop::y:
      return read_number(value, -reach, reach, pl.y);
    case Prop::scale:
      return read_number(value, 0.25, 4, pl.scale);
    case Prop::alpha:
      return read_number(value, 0, 1, pl.alpha);
    case Prop::parent: {
      if (!value.empty() && value != "none") {
        const int up = find(value);
        if (up < 0 || up >= i)
          return "\"" + std::string(value) + "\" is no element declared before " + e.id;
      }
      pl.parent = value == "none" ? std::string() : std::string(value);
      return {};
    }
  }
  return {};
}

std::string Layout::place_text(int i, Prop p) const {
  const ElementPlace& pl = elements_[static_cast<size_t>(i)].place;
  switch (p) {
    case Prop::show:
      return pl.show ? "1" : "0";
    case Prop::anchor:
      return pl.anchor;
    case Prop::x:
      return number_words(pl.x);
    case Prop::y:
      return number_words(pl.y);
    case Prop::scale:
      return number_words(pl.scale);
    case Prop::alpha:
      return number_words(pl.alpha);
    case Prop::parent:
      return pl.parent;
    case Prop::attach:
      return pl.attach;
  }
  return {};
}

std::string Layout::default_text(int i, Prop p) const {
  const Element& e = elements_[static_cast<size_t>(i)];
  switch (p) {
    case Prop::show:
      return e.spec.show ? "1" : "0";
    case Prop::anchor:
      return std::string(anchor_name(e.spec.anchor));
    case Prop::x:
      return number_words(e.spec.x);
    case Prop::y:
      return number_words(e.spec.y);
    case Prop::scale:
      return number_words(e.spec.scale);
    case Prop::alpha:
      return number_words(e.spec.alpha);
    case Prop::parent:
      return e.parent;
    case Prop::attach:
      return std::string(anchor_name(e.spec.attach));
  }
  return {};
}

void Layout::reset_place(int i) {
  for (int p = 0; p < kProps; ++p) reset_place(i, static_cast<Prop>(p));
}

void Layout::reset_place(int i, Prop p) {
  Element& e = elements_[static_cast<size_t>(i)];
  ElementPlace& pl = e.place;
  switch (p) {
    case Prop::show:
      pl.show = e.spec.show;
      break;
    case Prop::anchor:
      pl.anchor = std::string(anchor_name(e.spec.anchor));
      break;
    case Prop::x:
      pl.x = e.spec.x;
      break;
    case Prop::y:
      pl.y = e.spec.y;
      break;
    case Prop::scale:
      pl.scale = e.spec.scale;
      break;
    case Prop::alpha:
      pl.alpha = e.spec.alpha;
      break;
    case Prop::parent:
      pl.parent = e.parent;
      break;
    case Prop::attach:
      pl.attach = std::string(anchor_name(e.spec.attach));
      break;
  }
  e.player = static_cast<uint8_t>(e.player & ~(1u << static_cast<unsigned>(p)));
}

}  // namespace ge::hud
