// The keys overlay drawn (keys_overlay.hpp): the cross, the wide keys, the other buttons, the
// path box.
//
// ge:summary The keys overlay drawn: key caps, wrapped buttons, the path box
// ge:keywords keys-overlay key-cap wasd buttons mouse-path
// ge:skill replay
// ge:test tests/hud_keys_overlay_test.cpp
#include "hud/keys_overlay.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string_view>

namespace ge::hud {

namespace {

// The overlay's measures for one key height.
struct Grid {
  float size = 0;
  float gap = 0;
  float step = 0;
  explicit Grid(float s) : size(s), gap(0.12f * s), step(s + 0.12f * s) {}
  float corner() const { return 0.18f * size; }
  float label_px() const { return 0.55f * size; }
};

// A label centred across `r`, sitting halfway down it by the face's ascent.
void centred_label(ui::DrawList& out, const Face& face, float px, ui::Rect r, std::string_view text,
                   ui::Color c) {
  const float baseline = r.y + 0.5f * (r.h + ascent(face, px));
  draw_text(out, face, px, r.x + 0.5f * r.w, baseline, text, c, ui::Align::center);
}

// A filled rounded rectangle.
void rounded(ui::DrawList& out, ui::Rect r, float corner, ui::Color c) {
  ui::Box b;
  b.rect = r;
  b.radius = corner;
  b.fill = ui::solid(c);
  out.box(b);
}

// One key cap; a key that is down is drawn in ink with a dark label.
void cap(ui::DrawList& out, const Style& st, const Grid& g, ui::Rect r, std::string_view label,
         bool down) {
  rounded(out, r, g.corner(), down ? st.ink : st.plate);
  centred_label(out, st.caption_face, g.label_px(), r, label, down ? st.shadow : st.caption);
}

// The extra keys from `top`, a row at most six steps wide; the top of the row after them.
float extra_rows(ui::DrawList& out, const Style& st, const Grid& g, float left, float top,
                 std::span<const ExtraKey> extras) {
  float x = left, y = top;
  for (const ExtraKey& k : extras) {
    const float text = text_width(st.caption_face, g.label_px(), k.label);
    const float w = std::max(g.size, text + 0.4f * g.size);
    const bool row_has_keys = x > left;
    if (row_has_keys && x + w > left + 6 * g.step) {
      x = left;
      y += g.step;
    }
    cap(out, st, g, {x, y, w, g.size}, k.label, k.down);
    x += w + g.gap;
  }
  return extras.empty() ? top : y + g.step;
}

// The trace moved so its last point is the origin, then scaled to fit `half` each way.
std::vector<ui::Vec2> trace_to_fit(std::span<const ui::Vec2> trace, bool counts, float half) {
  float reach = counts ? 40.0f : 8.0f;
  for (const ui::Vec2& q : trace) reach = std::max(reach, std::max(std::abs(q.x), std::abs(q.y)));
  const float k = half / reach;
  const ui::Vec2 end = trace.back();
  std::vector<ui::Vec2> moved(trace.begin(), trace.end());
  for (ui::Vec2& q : moved) q = {k * (q.x - end.x), k * (q.y - end.y)};
  return moved;
}

void trace_line(ui::DrawList& out, const Style& st, const Grid& g, ui::Vec2 middle, float half,
                const KeysPicture& p) {
  if (p.trace.size() < 2) return;
  std::vector<ui::Vec2> line = trace_to_fit(p.trace, p.trace_in_counts, half);
  for (ui::Vec2& q : line) q = {q.x + middle.x, q.y + middle.y};
  out.polyline(line, std::max(1.5f, 0.08f * g.size), st.caption);
}

// The aim square right of the keys; its bottom.
float aim_square(ui::DrawList& out, const Style& st, const Grid& g, ui::Vec2 at,
                 const KeysPicture& p) {
  const float side = 2 * g.step + g.size;
  const ui::Rect sq{at.x + 3 * g.step + g.gap, at.y, side, side};
  rounded(out, sq, g.corner(), st.plate);
  const ui::Vec2 middle{sq.x + 0.5f * side, sq.y + 0.5f * side};
  trace_line(out, st, g, middle, 0.5f * side - 0.3f * g.size, p);
  const float dot = 0.2f * g.size;
  rounded(out, {middle.x - 0.5f * dot, middle.y - 0.5f * dot, dot, dot}, 0.5f * dot, st.accent);
  const float px = 0.4f * g.size;
  draw_text(out, st.caption_face, px, middle.x, sq.bottom() - 0.4f * px,
            p.trace_in_counts ? "MOUSE" : "VIEW", st.caption, ui::Align::center);
  return sq.bottom();
}

}  // namespace

float draw_keys(ui::DrawList& out, const Style& style, ui::Vec2 at, float size,
                const KeysPicture& pic) {
  const Grid g(size);
  // Column and row of each cross key, in the picture's order: W, D, S, A.
  constexpr std::array<std::array<float, 2>, 4> kPlace{{{1, 0}, {2, 1}, {1, 1}, {0, 1}}};
  constexpr std::array<std::string_view, 4> kLabel{"W", "D", "S", "A"};
  for (const size_t k : {size_t{0}, size_t{3}, size_t{2}, size_t{1}}) {
    const ui::Rect r{at.x + kPlace[k][0] * g.step, at.y + kPlace[k][1] * g.step, size, size};
    cap(out, style, g, r, kLabel[k], pic.cross[k]);
  }
  const float wide = 1.5f * size + 0.5f * g.gap;
  const float pair_y = at.y + 2 * g.step;
  cap(out, style, g, {at.x, pair_y, wide, size}, "JUMP", pic.jump);
  cap(out, style, g, {at.x + wide + g.gap, pair_y, wide, size}, "FIRE", pic.fire);
  const float rows_end = extra_rows(out, style, g, at.x, pair_y + g.step, pic.extras);
  const float square_end = aim_square(out, style, g, at, pic);
  return std::max(rows_end, square_end) - at.y;
}

}  // namespace ge::hud
