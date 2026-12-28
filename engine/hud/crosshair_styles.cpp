// The ten crosshair styles as shapes. Sizes are in units of a 1080-line screen's pixel (`u` times
// the size setting); each part is kept as a shape and drawn twice, every dark rim of the style
// first and the light parts over them, so no rim darkens a neighbour.
//
// Straight strokes are whole pixels: an even width, since the centre lies between two pixels, and
// whole gaps and lengths, so they carry no soft edge. Curves, slants and dots over 2 px antialias.
//
// ge:summary The ten crosshair styles (r_crosshair) drawn as shapes: strokes, dots, arcs, wedges
// ge:keywords crosshair r_crosshair crosshair-style reticle dot cross ring chevron needles horizon
// ge:keywords rim pixel-exact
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
  float cx, cy;  // the centre, a corner between pixels
  float u;       // px a unit
  float rim;     // px the parts are grown by in this pass
  ui::Color ink;

  float whole(float units) const { return std::max(1.0f, std::round(units * u)); }
  // The nearest even number of pixels, 2 or more.
  float even(float units) const { return std::max(2.0f, 2 * std::round(units * u / 2)); }

  void rect(float x0, float y0, float x1, float y1, const ui::Paint& fill, float radius = 0) const {
    ui::Box b;
    b.rect = {cx + x0, cy + y0, x1 - x0, y1 - y0};
    b.radius = radius;
    b.fill = fill;
    dl.box(b);
  }

  // A stroke from the centre toward (dx, dy), one of the four ways.
  void stroke(int dx, int dy, float gap, float length, float width) const {
    const float from = whole(gap) - rim, to = whole(gap) + whole(length) + rim;
    const float h = even(width) / 2 + rim;
    if (dx != 0)
      rect(dx > 0 ? from : -to, -h, dx > 0 ? to : -from, h, ui::solid(ink));
    else
      rect(-h, dy > 0 ? from : -to, h, dy > 0 ? to : -from, ui::solid(ink));
  }

  void cross(float gap, float length, float width) const {
    for (const int k : {-1, 1}) {
      stroke(k, 0, gap, length, width);
      stroke(0, k, gap, length, width);
    }
  }

  // A dot `across` units wide. At 2 px it is a square: a soft edge would dim all of it.
  void dot(float across) const {
    const float d = std::max(2.0f, across * u);
    const bool square = d < 2.5f;
    const float r = (square ? 1 : d / 2) + rim;
    rect(-r, -r, r, r, ui::solid(ink), square ? 0 : r);
  }

  // A ring's part `half` radians either side of `mid` (0 at twelve o'clock, clockwise).
  void arc(float radius, float width, float mid, float half) const {
    const float r = radius * u, w = std::max(1.5f, width * u);
    const float more = half < kPi ? rim / r : 0;
    dl.arc({cx, cy}, r, w + 2 * rim, mid - half - more, mid + half + more, ui::solid(ink));
  }

  // The chevron: its tip at the centre, its legs falling at 45 degrees, their ends upright.
  void chevron(float reach, float width) const {
    const float out = whole(reach) + rim, up = rim * std::sqrt(2.0f);
    const float thick = std::max(2.4f, width * u) * std::sqrt(2.0f) + up;
    for (const float side : {-1.0f, 1.0f}) {
      const ui::Vec2 leg[] = {{cx, cy - up},
                              {cx + side * out, cy + out - up},
                              {cx + side * out, cy + out + thick},
                              {cx, cy + thick}};
      dl.polygon(leg, ui::solid(ink));
    }
  }

  // A wedge toward (dx, dy): a point at the inner end, `width` units across at the outer.
  void needle(int dx, int dy, float gap, float length, float width) const {
    const float from = whole(gap) - rim, to = whole(gap) + whole(length) + rim;
    const float tip = 0.35f + rim, base = width * u / 2 + rim;
    const auto at = [&](float along, float across) {
      return dx != 0 ? ui::Vec2{cx + static_cast<float>(dx) * along, cy + across}
                     : ui::Vec2{cx + across, cy + static_cast<float>(dy) * along};
    };
    const ui::Vec2 wedge[] = {at(from, -tip), at(to, -base), at(to, base), at(from, tip)};
    dl.polygon(wedge, ui::solid(ink));
  }

  // A level stroke to `side`, solid for its inner 35 % and faded to nothing at its end.
  void fading(int side, float gap, float length, float width) const {
    const float g = whole(gap), len = whole(length), h = even(width) / 2 + rim;
    const float from = g - rim, to = g + len;
    const ui::Color none = ui::with_alpha(ink, 0);
    const ui::Stop stops[] = {{0, ink}, {(rim + 0.35f * len) / (to - from), ink}, {1, none}};
    const bool right = side > 0;
    const ui::Paint fade = ui::linear(right ? 0 : to - from, 0, right ? to - from : 0, 0, stops, 3);
    rect(right ? from : -to, -h, right ? to : -from, h, fade);
  }
};

void draw_parts(const Pen& p, int32_t style) {
  switch (style) {
    case 1:
      p.dot(4);
      break;
    case 2:
      p.cross(4, 6, 2);
      break;
    case 3:
      p.cross(6, 5, 2);
      p.dot(2);
      break;
    case 4:
      p.stroke(-1, 0, 4, 7, 2);
      p.stroke(1, 0, 4, 7, 2);
      p.stroke(0, 1, 4, 7, 2);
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
      p.stroke(0, 1, 6, 5, 2);
      p.dot(2);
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
  const float u = lines / 1080 * static_cast<float>(std::clamp(s.size, 0.1, 9.0));
  Pen pen{.dl = dl,
          .cx = std::round(x),
          .cy = std::round(y),
          .u = u,
          .rim = std::max(1.0f, std::round(0.8f * u)),
          .ink = {0, 0, 0, 0.5f * alpha}};
  draw_parts(pen, s.style);
  pen.rim = 0;
  pen.ink = ui::with_alpha(tint, alpha);
  draw_parts(pen, s.style);
}

}  // namespace ge::hud
