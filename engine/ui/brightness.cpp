// The brightness test picture drawn, and the menu row that shows it.
//
// ge:summary Draws the brightness test picture: two fields of marks, a grey scale, a dim passage
// ge:keywords ui brightness gamma test-picture draw marks grey-scale passage
// ge:skill ui render
// ge:test tests/ui_brightness_test.cpp
#include "ui/brightness.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/menu.hpp"

namespace ge::ui {

namespace {

struct Brush {
  DrawList& dl;
  const BrightnessTone& tone;
  float opacity;

  // A colour as the game would show it.
  Color shown(float r, float g, float b) const {
    float rgb[3] = {r, g, b};
    if (tone) tone(rgb);
    return {rgb[0], rgb[1], rgb[2], opacity};
  }
  Color grey(float level) const { return shown(level, level, level); }
  // On whole pixels, so neighbours meet with no seam.
  void fill(const Rect& r, const Color& c) const {
    const float x = std::round(r.x), y = std::round(r.y);
    Box box;
    box.rect = {x, y, std::round(r.right()) - x, std::round(r.bottom()) - y};
    box.fill = solid(c);
    dl.box(box);
  }
};

// One field of marks, the faintest at its left with a pointer under it.
void field(const Brush& b, const Rect& r, float ground, const std::array<float, 4>& marks) {
  b.fill(r, b.grey(ground));
  const float pitch = r.w / static_cast<float>(marks.size());
  const float side = std::min(pitch * 0.62f, r.h * 0.5f);
  const float top = r.y + (r.h - side) * 0.42f;
  for (size_t i = 0; i < marks.size(); ++i) {
    const float x = r.x + (static_cast<float>(i) + 0.5f) * pitch - side / 2;
    Box mark;
    mark.rect = {x, top, side, side};
    mark.radius = side * 0.12f;
    mark.fill = solid(b.grey(marks[i]));
    b.dl.box(mark);
  }
  // The pointer is the menu's, not the picture's: the same grey at every setting.
  const float x = r.x + 0.5f * pitch, y = top + side * 1.18f, h = side * 0.16f;
  const Vec2 tip[3] = {{x, y}, {x + h, y + h}, {x - h, y + h}};
  b.dl.polygon(tip, solid({0.5f, 0.5f, 0.5f, b.opacity}));
}

// A passage seen down its length, each stretch lighter toward the lit end: what the setting does
// to a place in a game. Two posts stand in its darkest stretch.
void passage(const Brush& b, const Rect& r) {
  constexpr int kStretches = 6;
  constexpr float kDark = 0.035f, kGrow = 1.72f;
  const Vec2 end{r.x + r.w * 0.5f, r.y + r.h * 0.46f};
  const auto opening = [&](int i) {
    const float s = 1.0f / (1.0f + 0.62f * static_cast<float>(i));
    return Rect{end.x + (r.x - end.x) * s, end.y + (r.y - end.y) * s, r.w * s, r.h * s};
  };
  float level = kDark;
  for (int i = 0; i < kStretches; ++i, level *= kGrow) {
    const Rect o = opening(i), n = opening(i + 1);
    b.fill(o, b.shown(level, level * 0.86f, level * 0.70f));  // the walls
    const Vec2 floor[4] = {
        {n.x, n.bottom()}, {n.right(), n.bottom()}, {o.right(), o.bottom()}, {o.x, o.bottom()}};
    b.dl.polygon(floor, solid(b.shown(level * 0.72f, level * 0.66f, level * 0.60f)));
    const Vec2 roof[4] = {{o.x, o.y}, {o.right(), o.y}, {n.right(), n.y}, {n.x, n.y}};
    b.dl.polygon(roof, solid(b.shown(level * 0.50f, level * 0.46f, level * 0.44f)));
  }
  b.fill(opening(kStretches), b.shown(0.98f, 0.90f, 0.74f));
  for (const float x : {0.13f, 0.81f})
    b.fill({r.x + r.w * x, r.y + r.h * 0.16f, r.w * 0.06f, r.h * 0.74f},
           b.shown(kDark * 1.9f, kDark * 1.7f, kDark * 1.5f));
}

}  // namespace

void draw_brightness(DrawList& dl, const Rect& place, const BrightnessTone& tone, float opacity) {
  const Brush b{dl, tone, opacity};
  const float marks = place.h * 0.38f, scale = place.h * 0.12f;
  field(b, {place.x, place.y, place.w / 2, marks}, 0, kBlackMarks);
  field(b, {place.x + place.w / 2, place.y, place.w / 2, marks}, 1, kWhiteMarks);
  constexpr int kGreys = 16;
  for (int i = 0; i < kGreys; ++i) {
    const auto at = static_cast<float>(i);
    b.fill({place.x + place.w * at / kGreys, place.y + marks, place.w / kGreys, scale},
           b.grey(at / (kGreys - 1)));
  }
  passage(b, {place.x, place.y + marks + scale, place.w, place.h - marks - scale});
}

void brightness_row(Item& row, BrightnessTone tone, const std::string& held) {
  row.disabled = !held.empty();
  row.why = held;
  row.hint = kBrightnessLine;
  row.paints = [tone = std::move(tone)](DrawList& dl, const Rect& place, float opacity) {
    draw_brightness(dl, place, tone, opacity);
  };
}

}  // namespace ge::ui
