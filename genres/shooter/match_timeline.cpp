// A match's timeline drawn (match_timeline.hpp).
//
// ge:summary Draws a recording's score lines, power bars and highlight ticks
// ge:keywords timeline draw_timeline side_color score-graph power-bars
// ge:skill shooter ui
// ge:test tests/shooter_match_story_test.cpp
#include "shooter/match_timeline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include "core/search_words.hpp"

namespace ge::shooter {

namespace ui = ge::ui;

namespace {

struct Named {
  std::string_view name;
  uint32_t color;
};
constexpr std::array<Named, 4> kTeams{
    {{"red", 0xe0523f}, {"blue", 0x4f8df0}, {"green", 0x63b85a}, {"yellow", 0xe8c93a}}};
constexpr std::array<uint32_t, 4> kPlaces{0xf0a63c, 0x58b4d8, 0x8fc65a, 0xc987d6};

ui::Color power_color(std::string_view what) {
  if (what.starts_with("quad")) return ui::hex(0x6a78ff);
  if (what.starts_with("pent") || what.starts_with("invul")) return ui::hex(0xe03c32);
  return ui::hex(0xd8d060);
}

}  // namespace

ui::Color side_color(const MatchStory& s, size_t side) {
  const std::string name = ge::core::plain_letters(s.sides[side].name);
  for (const Named& t : kTeams)
    if (name == t.name) return ui::hex(t.color);
  return ui::hex(kPlaces[side % kPlaces.size()]);
}

bool has_timeline(const MatchStory& s) {
  return s.length_s > 0 &&
         std::ranges::any_of(s.sides, [](const StorySide& x) { return x.scores.size() > 1; });
}

void draw_timeline(ui::DrawList& list, const ui::Rect& box, const MatchStory& s, double lit_s,
                   float unit) {
  list.rect(box, ui::hex(0x000000, 0.5f));
  if (!has_timeline(s)) return;
  const float bar = std::max(2 * unit, std::floor(box.h * 0.05f));
  const float tick = 2 * unit;
  const auto rows = static_cast<float>(s.sides.size());
  const float bars = s.powers.empty() ? 0 : rows * (bar + unit) + unit;
  const ui::Rect graph{box.x, box.y + 2 * unit, box.w, box.h - bars - tick - 5 * unit};
  int least = 0, most = 1;
  for (const StorySide& side : s.sides)
    for (const StoryScore& p : side.scores) {
      least = std::min(least, p.score);
      most = std::max(most, p.score);
    }
  const auto x_of = [&](double at) {
    return box.x + box.w * static_cast<float>(std::clamp(at / s.length_s, 0.0, 1.0));
  };
  const auto y_of = [&](int score) {
    return graph.bottom() -
           graph.h * static_cast<float>(score - least) / static_cast<float>(most - least);
  };
  if (lit_s >= 0) list.rect({x_of(lit_s) - unit / 2, box.y, unit, box.h}, ui::hex(0xffffff, 0.7f));
  for (size_t i = s.sides.size(); i-- > 0;) {  // the best on top
    const ui::Color c = side_color(s, i);
    const std::vector<StoryScore>& p = s.sides[i].scores;
    for (size_t k = 0; k < p.size(); k++) {
      const float x = x_of(p[k].at_s), y = y_of(p[k].score);
      const float to = k + 1 < p.size() ? x_of(p[k + 1].at_s) : box.right();
      list.rect({x, y - unit, std::max(unit, to - x), 1.5f * unit}, c);
      if (k + 1 < p.size()) {
        const float next = y_of(p[k + 1].score);
        list.rect({to - unit, std::min(y, next) - unit, 1.5f * unit, std::abs(next - y) + unit}, c);
      }
    }
  }
  const float bars_top = graph.bottom() + 2 * unit;
  for (const StoryPower& p : s.powers) {
    if (p.side < 0) continue;
    const float x = x_of(p.from_s), y = bars_top + static_cast<float>(p.side) * (bar + unit);
    list.rect({x, y, std::max(2 * unit, x_of(p.to_s) - x), bar}, power_color(p.what));
  }
  for (const StoryMoment& m : s.moments)
    list.rect({x_of(m.at_s) - unit / 2, box.bottom() - tick, 1.5f * unit, tick},
              ui::hex(0xffffff, 0.55f));
}

}  // namespace ge::shooter
