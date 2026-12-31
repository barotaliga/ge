// The parts the games' boards for the hub share (hub_board.hpp).
//
// ge:summary The hub's boards' shared parts: a drawn list read back as items, a sheet cut to size
// ge:keywords hub scoreboard board-sheet sheet_of_list cut_sheet says_minutes
// ge:skill net ui
// ge:test tests/shooters_edge_hub_board_test.cpp
#include "shooters_edge/client/hud/hub_board.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace hub = ge::hub;

namespace {

uint32_t rgb_of(const ge::ui::Color& c) {
  const auto byte = [](float v) {
    return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255));
  };
  return byte(c.r) << 16 | byte(c.g) << 8 | byte(c.b);
}

bool same(float a, float b) { return std::fabs(a - b) < 0.01f; }

float width_of(const hub::BoardItem& i) {
  return i.kind == hub::BoardItem::Kind::letters ? i.w * static_cast<float>(i.text.size()) : i.w;
}

}  // namespace

bool says_minutes(const ge::net::Status& s) {
  return std::any_of(s.players.begin(), s.players.end(),
                     [](const ge::net::StatusPlayer& p) { return p.minutes > 0; });
}

void cut_sheet(hub::BoardSheet& s, float margin, float least) {
  if (s.items.empty()) return;
  float left = s.items[0].x, top = s.items[0].y, right = left, bottom = top;
  for (const hub::BoardItem& i : s.items) {
    left = std::min(left, i.x);
    top = std::min(top, i.y);
    right = std::max(right, i.x + width_of(i));
    bottom = std::max(bottom, i.y + i.h);
  }
  const float wide = std::max(least, right - left + 2 * margin);
  const float in = std::floor((wide - (right - left)) / 2);
  for (hub::BoardItem& i : s.items) {
    i.x += in - left;
    i.y += margin - top;
  }
  s.width = static_cast<int>(std::ceil(wide));
  s.height = static_cast<int>(std::ceil(bottom - top + 2 * margin));
}

void sheet_of_list(const ge::ui::DrawList& list, const ge::ui::Image& glyphs,
                   const std::map<const ge::ui::Image*, std::string>& names, hub::BoardSheet& out) {
  using Kind = hub::BoardItem::Kind;
  bool open = false;  // the last item is a line of text the next cell may join
  for (const ge::ui::Cmd& cmd : list.cmds()) {
    if (cmd.kind != ge::ui::CmdKind::box) continue;
    const ge::ui::Box& b = cmd.box;
    if (b.image == &glyphs) {
      const float cell = static_cast<float>(glyphs.width) / 16;
      const int code = static_cast<int>(b.uv.y / cell) * 16 + static_cast<int>(b.uv.x / cell);
      if (open) {
        hub::BoardItem& line = out.items.back();
        const float next = line.x + width_of(line);
        const bool spaced = same(b.rect.x, next + line.w);
        if (same(b.rect.y, line.y) && same(b.rect.w, line.w) && (spaced || same(b.rect.x, next))) {
          if (spaced) line.text += ' ';
          line.text += static_cast<char>(code);
          continue;
        }
      }
      hub::BoardItem i;
      i.kind = Kind::letters;
      i.x = b.rect.x, i.y = b.rect.y, i.w = b.rect.w, i.h = b.rect.h;
      i.text = std::string(1, static_cast<char>(code));
      out.items.push_back(std::move(i));
      open = true;
      continue;
    }
    open = false;
    hub::BoardItem i;
    i.x = b.rect.x, i.y = b.rect.y, i.w = b.rect.w, i.h = b.rect.h;
    i.alpha = b.opacity;
    if (b.image == nullptr) {
      i.kind = Kind::fill;
      i.rgb = rgb_of(b.fill.stops[0].color);
      i.alpha *= b.fill.stops[0].color.a;
    } else {
      const auto name = names.find(b.image);
      if (name == names.end()) continue;
      i.kind = Kind::picture;
      i.text = name->second;
    }
    out.items.push_back(std::move(i));
  }
}

}  // namespace shooters_edge::client
