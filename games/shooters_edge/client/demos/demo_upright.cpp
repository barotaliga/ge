// An upright demo video's small screens (demo_upright.hpp).
//
// ge:summary An upright demo video's small screens placed and drawn, and its lines broken
// ge:keywords upright vertical phone demo-video clear-part wrap stand_in phone_screens
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_upright_test.cpp
#include "shooters_edge/client/demos/demo_upright.hpp"

#include <algorithm>
#include <cmath>

#include "capture/phone.hpp"

namespace shooters_edge::client {

namespace {

namespace cap = ge::capture;
namespace ui = ge::ui;

// At 1080 across: a classic status bar is 320 wide and its letters 8, which these make 800 and 24.
constexpr double kHudScale = 2.5, kWordsScale = 3;

PhoneScreen screen_at(int width, int height, double right, double scale) {
  const double grow = scale * width / cap::kPhoneWidth;
  const double left = cap::kCovered.side * width;
  const double top = cap::clear_y(0) * height, foot = cap::clear_y(1) * height;
  PhoneScreen s;
  s.scale = static_cast<float>(grow);
  s.width = static_cast<int>(((1 - right) * width - left) / grow);
  s.height = static_cast<int>((foot - top) / grow);
  s.x = static_cast<float>(left);
  s.y = static_cast<float>(foot - s.height * grow);  // on the covered foot
  return s;
}

ui::Paint grown(ui::Paint p, float k) {
  p.from_x *= k, p.from_y *= k, p.to_x *= k, p.to_y *= k, p.radius *= k;
  return p;
}

// One pixel of softness stays one; more is a blur, as large as the rest.
float soft(float feather, float k) { return feather > 1 ? feather * k : feather; }

ui::Insets grown(const ui::Insets& i, float k) {
  return {i.left * k, i.top * k, i.right * k, i.bottom * k};
}

// Letters as they show: a colour mark (a caret and the character after it) takes no room.
size_t mark_at(std::string_view text, size_t i) {
  return text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^' ? 2 : 0;
}

}  // namespace

PhoneScreens phone_screens(int width, int height) {
  if (!cap::upright(width, height)) {
    const PhoneScreen whole{.width = width, .height = height};
    return {whole, whole};
  }
  // The bar stands in the lower half, where the buttons are; the words in the upper.
  return {screen_at(width, height, cap::kCovered.buttons, kHudScale),
          screen_at(width, height, cap::kCovered.side, kWordsScale)};
}

ui::Vec2 middle_from(const PhoneScreen& s, int width, int height) {
  const auto off = [&](int whole, float at, int own) {
    return (static_cast<float>(whole) / 2 - at) / s.scale - static_cast<float>(own) / 2;
  };
  return {off(width, s.x, s.width), off(height, s.y, s.height)};
}

void stand_in(const ui::DrawList& from, const PhoneScreen& s, ui::DrawList& out) {
  const float k = s.scale;
  const auto at = [&](ui::Vec2 p) { return ui::Vec2{s.x + p.x * k, s.y + p.y * k}; };
  const auto moved = [&](const ui::Rect& r) {
    const ui::Vec2 p = at({r.x, r.y});
    return ui::Rect{p.x, p.y, r.w * k, r.h * k};
  };
  const ui::Rect whole{0, 0, static_cast<float>(out.width()), static_cast<float>(out.height())};
  const auto w = static_cast<float>(from.width()), h = static_cast<float>(from.height());
  std::vector<ui::Vec2> points;
  for (const ui::Cmd& c : from.cmds()) {
    const bool fills = c.kind == ui::CmdKind::box && c.box.rotation == 0 && c.box.rect.x <= 0 &&
                       c.box.rect.y <= 0 && c.box.rect.right() >= w && c.box.rect.bottom() >= h;
    out.push_clip(fills ? whole : moved(c.clip));
    switch (c.kind) {
      case ui::CmdKind::box: {
        ui::Box b = c.box;
        if (b.slice_to.empty()) b.slice_to = b.slice;
        b.slice_to = grown(b.slice_to, k);
        b.rect = fills ? whole : moved(b.rect);
        b.fill = grown(b.fill, k);
        b.radius *= k, b.border *= k;
        b.feather = soft(b.feather, k);
        if (b.pivot) b.pivot = ui::Vec2{b.pivot->x * k, b.pivot->y * k};
        out.box(b);
        break;
      }
      case ui::CmdKind::text: {
        const ui::Vec2 p = at({c.text.x, c.text.baseline});
        out.text(*c.text.font, c.text.size * k, p.x, p.y, c.text.text, c.text.color,
                 ui::Align::left, c.text.tracking * k);
        break;
      }
      case ui::CmdKind::segment:
        out.line(at(c.segment.a), at(c.segment.b), c.segment.half * 2 * k, c.segment.color,
                 soft(c.segment.feather, k), c.segment.opacity);
        break;
      case ui::CmdKind::arc:
        out.arc(at(c.arc.centre), c.arc.radius * k, c.arc.half * 2 * k, c.arc.from, c.arc.to,
                grown(c.arc.fill, k), c.arc.round, soft(c.arc.feather, k), c.arc.opacity);
        break;
      case ui::CmdKind::polygon:
        points.clear();
        for (uint32_t i = 0; i < c.polygon.count; i++)
          points.push_back(at(from.points()[c.polygon.first + i].at));
        out.polygon(points, grown(c.polygon.fill, k), soft(c.polygon.feather, k),
                    c.polygon.opacity);
        break;
    }
    out.pop_clip();
  }
}

size_t phone_columns(const PhoneScreen& s) {
  const int px = ge::classic::caption_size(s.height);  // as wide as tall, a margin at either side
  return static_cast<size_t>(std::max(1, s.width / px - 2));
}

std::vector<std::string> wrap_text(std::string_view text, size_t columns, size_t rows) {
  std::vector<std::string> out;
  bool more = false;
  size_t from = 0;
  while (from <= text.size()) {
    size_t end = text.find('\n', from);
    if (end == std::string_view::npos) end = text.size();
    size_t i = from;
    do {  // a row from `i`: as far as it holds, back to its last space when the line goes on
      size_t to = i, space = i, shown = 0;
      while (to < end) {
        if (const size_t mark = mark_at(text, to); mark > 0) {
          to += mark;
          continue;
        }
        if (shown == columns) break;
        if (text[to] == ' ') space = to;
        shown++, to++;
      }
      const bool goes_on = to < end;
      if (goes_on && text[to] != ' ' && space > i) to = space;
      if (out.size() == rows) {
        more = true;
        break;
      }
      out.emplace_back(text.substr(i, to - i));
      i = to;
      while (goes_on && i < end && text[i] == ' ') i++;
    } while (i < end);
    if (more) break;
    from = end + 1;
  }
  if (more) {
    std::string& last = out.back();
    if (columns > 3 && last.size() > columns - 3) last.resize(columns - 3);
    last += "...";
  }
  return out;
}

std::vector<ge::classic::CaptionLine> wrap_lines(const std::vector<ge::classic::CaptionLine>& lines,
                                                 size_t columns) {
  std::vector<ge::classic::CaptionLine> out;
  for (const ge::classic::CaptionLine& l : lines)
    for (std::string& row : wrap_text(l.text, columns)) out.push_back({std::move(row), l.gold});
  return out;
}

std::vector<ge::classic::CaptionLine> wrap_newest(std::vector<ge::classic::CaptionLine> lines,
                                                  size_t columns, size_t rows) {
  std::vector<ge::classic::CaptionLine> out = wrap_lines(lines, columns);
  while (out.size() > rows && lines.size() > 1) {
    lines.erase(lines.begin());
    out = wrap_lines(lines, columns);
  }
  return out;
}

std::string phone_centre(std::string_view text, const PhoneScreen& s) {
  constexpr size_t kRows = 12;
  std::string out;
  for (const std::string& row : wrap_text(text, phone_columns(s), kRows)) {
    if (!out.empty()) out += '\n';
    out += row;
  }
  return out;
}

}  // namespace shooters_edge::client
