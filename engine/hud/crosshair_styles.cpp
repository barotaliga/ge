// The ten crosshair styles as shapes. Sizes are in units of a 1080-line screen's pixel (`u` times
// the size setting); each part is kept as a shape and drawn twice, every dark rim of the style
// first and the light parts over them, so no rim darkens a neighbour.
//
// Straight strokes are whole pixels: an even width, since the centre lies between two pixels (an
// odd one only under thickness 1, the centre then a pixel's middle), and whole gaps and lengths, so
// they carry no soft edge. Curves, slants and dots over 2 px antialias.
//
// ge:summary The ten crosshair styles (r_crosshair) drawn as shapes: strokes, dots, arcs, wedges
// ge:keywords crosshair r_crosshair crosshair-style reticle dot cross ring chevron needles horizon
// ge:keywords rim outline gap thickness pixel-exact
// ge:skill ui
// ge:test tests/hud_crosshair_styles_test.cpp
#include <algorithm>
#include <cmath>
#include <iterator>

#include "hud/crosshair.hpp"

namespace ge::hud {

namespace {

constexpr float kPi = 3.14159265f;

// One pass over a style's parts: the rims (every part grown by `rim`) or the light parts (`rim` 0).
struct Pen {
  ui::DrawList& dl;
  float cx, cy;   // the centre: a corner between pixels, or a pixel's middle when `half` is 0.5
  float half;     // from the centre to the nearest pixel edge: 0, or 0.5 for odd strokes
  float u;        // px a unit
  float open;     // units every gap is wider by (crosshair_gap)
  float thick;    // times every width (crosshair_thickness)
  float outline;  // px the rims are wide, in both passes
  float rim = 0;  // px the parts are grown by in this pass
  ui::Color ink{};

  float whole(float units) const { return std::max(1.0f, std::round(units * u)); }
  // Half a stroke's width: an even number of pixels, 2 or more; or thinner than that and odd.
  float half_width(float units) const {
    const float even = std::max(1.0f, std::round(units * std::max(thick, 1.0f) * u / 2));
    if (thick >= 1) return even;
    const float across = std::clamp(std::round(units * thick * u), 1.0f, 2 * even);
    return half > 0 ? across / 2 : std::max(1.0f, std::round(across / 2));
  }
  bool closed(float gap) const { return gap + open <= 0; }
  // Where a stroke starts and ends, from the centre.
  float start(float gap) const {
    return closed(gap) ? half : std::max(half, whole(gap + open) + half - rim);
  }
  float end(float gap, float length) const {
    return (closed(gap) ? 0 : whole(gap + open)) + whole(length) + half + rim;
  }

  void rect(float x0, float y0, float x1, float y1, const ui::Paint& fill, float radius = 0) const {
    ui::Box b;
    b.rect = {cx + x0, cy + y0, x1 - x0, y1 - y0};
    b.radius = radius;
    b.fill = fill;
    dl.box(b);
  }

  // A level stroke to `side`. Closed, the right one starts past the middle pixel the left one has.
  void level(int side, float gap, float length, float width) const {
    const float from = start(gap), to = end(gap, length), h = half_width(width) + rim;
    if (side > 0)
      rect(from, -h, to, h, ui::solid(ink));
    else
      rect(-to, -h, closed(gap) ? half : -from, h, ui::solid(ink));
  }

  // An upright stroke to `side` (1 down), beside level ones of the same numbers: what they cover
  // near the middle is left to them, so no part of a pass is laid twice.
  void upright(int side, float gap, float length, float width) const {
    const float from = start(gap), to = end(gap, length), h = half_width(width) + rim;
    const auto part = [&](float y0, float y1, float w) {
      if (y1 > y0 && w > 0) rect(-w, side > 0 ? y0 : -y1, w, side > 0 ? y1 : -y0, ui::solid(ink));
    };
    if (from >= h) return part(from, to, h);
    part(from, std::min(h, to), closed(gap) ? 0 : from);
    part(h, to, h);
  }

  void cross(float gap, float length, float width) const {
    for (const int k : {-1, 1}) {
      level(k, gap, length, width);
      upright(k, gap, length, width);
    }
  }

  // A dot `across` units wide. At 2 px it is a square: a soft edge would dim all of it.
  void dot(float across) const {
    const float least = half > 0 ? 1.0f : 2.0f;
    const float d = std::max(least, across * thick * u);
    const bool square = d < 2.5f;
    const float r = (square ? least : d) / 2 + rim;
    rect(-r, -r, r, r, ui::solid(ink), square ? 0 : r);
  }

  // The lone dot opened: a ring `width` units wide round a hole as wide as the gap.
  void hole(float width) const {
    const float w = width * thick * u;
    dl.arc({cx, cy}, std::max(open * u, outline) + w / 2, w + 2 * rim, 0, 2 * kPi, ui::solid(ink));
  }

  // A ring's part round the 3-unit dot in its middle, never closer to it than both their rims,
  // `span` radians either side of `mid` (0 at twelve o'clock, clockwise).
  void arc(float radius, float width, float mid, float span) const {
    const float w = std::max(thick < 1 ? 1.0f : 1.5f, width * thick * u);
    const float r = std::max((radius + open) * u, 1.5f * thick * u + w / 2 + 2 * outline + 1);
    const float more = span < kPi ? rim / r : 0;
    dl.arc({cx, cy}, r, w + 2 * rim, mid - span - more, mid + span + more, ui::solid(ink));
  }

  // The chevron: its tip at the centre, or under it by the gap (never over it), its legs falling at
  // 45 degrees, their ends upright.
  void chevron(float reach, float width) const {
    const float top = cy + std::round(std::max(open, 0.0f) * u);
    const float out = whole(reach) + half + rim, up = rim * std::sqrt(2.0f);
    const float deep = std::max(thick < 1 ? 1.2f : 2.4f, width * thick * u) * std::sqrt(2.0f) + up;
    for (const float side : {-1.0f, 1.0f}) {
      const ui::Vec2 leg[] = {{cx, top - up},
                              {cx + side * out, top + out - up},
                              {cx + side * out, top + out + deep},
                              {cx, top + deep}};
      dl.polygon(leg, ui::solid(ink));
    }
  }

  // A wedge toward (dx, dy): a point at the inner end, `width` units across at the outer.
  void needle(int dx, int dy, float gap, float length, float width) const {
    const float from = start(gap), to = end(gap, length);
    const float tip = 0.35f * thick + rim, base = std::max(0.5f, width * thick * u / 2) + rim;
    const auto at = [&](float along, float across) {
      return dx != 0 ? ui::Vec2{cx + static_cast<float>(dx) * along, cy + across}
                     : ui::Vec2{cx + across, cy + static_cast<float>(dy) * along};
    };
    const ui::Vec2 wedge[] = {at(from, -tip), at(to, -base), at(to, base), at(from, tip)};
    dl.polygon(wedge, ui::solid(ink));
  }

  // A level stroke to `side`, solid for its inner 35 % and faded to nothing at its end.
  void fading(int side, float gap, float length, float width) const {
    const float from = start(gap), to = end(gap, length) - rim, h = half_width(width) + rim;
    const float near = side < 0 && closed(gap) ? -half : from;  // the left one has the middle pixel
    const ui::Color none = ui::with_alpha(ink, 0);
    const float solid = (from + rim + 0.35f * whole(length) - near) / (to - near);
    const ui::Stop stops[] = {{0, ink}, {solid, ink}, {1, none}};
    const bool right = side > 0;
    const ui::Paint fade = ui::linear(right ? 0 : to - near, 0, right ? to - near : 0, 0, stops, 3);
    rect(right ? near : -to, -h, right ? to : -near, h, fade);
  }
};

void draw_parts(const Pen& p, int32_t style) {
  switch (style) {
    case 1:
      // Opened, the dot is a ring round a hole as wide.
      if (p.open > 0)
        p.hole(2);
      else
        p.dot(4);
      break;
    case 2:
      p.cross(4, 6, 2);
      break;
    case 3:
      p.cross(6, 5, 2);
      if (!p.closed(6)) p.dot(2);
      break;
    case 4:
      p.level(-1, 4, 7, 2);
      p.level(1, 4, 7, 2);
      p.upright(1, 4, 7, 2);
      break;
    case 5:
      p.arc(10, 1.5f, 0, kPi);
      p.dot(3);
      break;
    case 6:
      for (int k = 0; k < 4; ++k) p.arc(11, 1.8f, kPi / 4 + static_cast<float>(k) * kPi / 2, 0.42f);
      p.dot(3);
      break;
    case 7:
      p.arc(13, 1.8f, kPi / 2, 0.62f);
      p.arc(13, 1.8f, 3 * kPi / 2, 0.62f);
      p.dot(3);
      break;
    case 8:
      p.chevron(8, 2);
      break;
    case 9:
      for (const int k : {-1, 1}) {
        p.needle(k, 0, 5, 9, 4);
        p.needle(0, k, 5, 9, 4);
      }
      break;
    case 10:
      p.fading(-1, 6, 20, 2);
      p.fading(1, 6, 20, 2);
      p.upright(1, 6, 5, 2);
      if (!p.closed(6)) p.dot(2);
      break;
    default:
      break;
  }
}

}  // namespace

std::string_view crosshair_style_name(int32_t style) {
  static constexpr std::string_view names[] = {
      "Dot",         "Open cross", "Cross and dot", "T",       "Ring",
      "Broken ring", "Side arcs",  "Chevron",       "Needles", "Horizon",
  };
  static_assert(std::size(names) == kCrosshairStyles);
  return style >= 1 && style <= kCrosshairStyles ? names[style - 1] : std::string_view{};
}

void draw_crosshair_style(ui::DrawList& dl, const CrosshairSettings& s, ui::Color tint, float x,
                          float y, float lines) {
  const float alpha = tint.a * static_cast<float>(std::clamp(s.alpha, 0.0, 1.0));
  if (s.style < 1 || s.style > kCrosshairStyles || alpha <= 0 || lines <= 0) return;
  const float u = lines / 1080 *
                  static_cast<float>(std::clamp(s.size, kCrosshairSizeLeast, kCrosshairSizeMost));
  const auto thick =
      static_cast<float>(std::clamp(s.thickness, kCrosshairThinnest, kCrosshairThickest));
  const auto outline = static_cast<float>(std::clamp(s.outline, 0.0, kCrosshairOutlineMost));
  // Thinner than its own, a stroke (or the lone dot) of an odd number of pixels stands on a pixel.
  const float stroke = std::max(1.0f, std::round((s.style == 1 ? 4.0f : 2.0f) * thick * u));
  const float half = thick < 1 && std::fmod(stroke, 2.0f) == 1 ? 0.5f : 0;
  const float rim = outline > 0 ? std::max(1.0f, std::round(0.8f * u * outline)) : 0;
  Pen pen{.dl = dl,
          .cx = std::round(x) + half,
          .cy = std::round(y) + half,
          .half = half,
          .u = u,
          .open = static_cast<float>(std::clamp(s.gap, kCrosshairGapLeast, kCrosshairGapMost)),
          .thick = thick,
          .outline = rim,
          .rim = rim,
          .ink = {0, 0, 0, 0.5f * alpha}};
  if (rim > 0) draw_parts(pen, s.style);
  pen.rim = 0;
  pen.ink = ui::with_alpha(tint, alpha);
  draw_parts(pen, s.style);
}

}  // namespace ge::hud
