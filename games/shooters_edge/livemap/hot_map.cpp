// A map's hot spots drawn from above (hot_map.hpp).
//
// ge:summary The hot map's picture: circles by weight, camp rings, liquid crosses, jump lines,
// ge:summary the legend; the liquid under a death read off the plate
// ge:keywords draw_hot_map name_liquids hot_map_spots circles legend camp jumps stay
// ge:skill map-design bots
// ge:test tests/shooters_edge_hot_map_test.cpp
#include "shooters_edge/livemap/hot_map.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>

#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace shooters_edge::livemap {

namespace {

namespace sb = ge::shooterbots;
namespace ui = ge::ui;
namespace ov = ge::overview;

constexpr ui::Color kDanger = ui::hex(0xff3b30);
constexpr ui::Color kAttack = ui::hex(0x2f8bff);
constexpr ui::Color kCamp = ui::hex(0xffd60a);
constexpr ui::Color kJump = ui::hex(0xff5fd7);
constexpr ui::Color kStay = ui::hex(0x35d07f);
constexpr ui::Color kInk = ui::hex(0x0b0d12);
constexpr float kJumpCell = 64;  // jumps between the same two cubes of this side are one line

ui::Color liquid_colour(const std::string& what) {
  if (what == "lava") return ui::hex(0xff8a00);
  if (what == "slime") return ui::hex(0x7be000);
  return ui::hex(0x5fd3ff);
}

const char* liquid_word(uint8_t kind) {
  return kind == ov::kLava ? "lava" : kind == ov::kSlime ? "slime" : "water";
}

void disc(ui::DrawList& dl, float x, float y, float r, ui::Color fill, float border = 0,
          ui::Color edge = {}) {
  ui::Box b;
  b.rect = {x - r, y - r, 2 * r, 2 * r};
  b.radius = r;
  b.fill = ui::solid(fill);
  b.border = border;
  b.border_color = edge;
  dl.box(b);
}

void ring(ui::DrawList& dl, float x, float y, float r, float width, ui::Color c) {
  disc(dl, x, y, r, {c.r, c.g, c.b, 0}, width, c);
}

}  // namespace

int name_liquids(sb::HotSpots& h, const Plate& plate) {
  int named = 0;
  for (sb::HotEvent& e : h.events) {
    if ((e.kind != sb::HotKind::death && e.kind != sb::HotKind::hurt) ||
        (e.what != "world" && e.what != "unknown"))
      continue;
    const float surface = plate.liquid_surface(e.at.x, e.at.y);
    if (surface <= ov::kNone || e.at.z - kFeetBelow > surface) continue;
    // The liquid's kind: the nearest of the plate's kept liquid pixels.
    const float px = plate.frame.px(e.at.x), py = plate.frame.py(e.at.y);
    float best = 12 * 12;
    int kind = -1;
    for (size_t i = 0; i < plate.water.size() && i < plate.water_kind.size(); i++) {
      const float dx = static_cast<float>(plate.water[i][0]) - px;
      const float dy = static_cast<float>(plate.water[i][1]) - py;
      if (dx * dx + dy * dy < best) best = dx * dx + dy * dy, kind = plate.water_kind[i];
    }
    if (kind < 0) continue;
    e.what = liquid_word(static_cast<uint8_t>(kind));
    named++;
  }
  return named;
}

std::vector<sb::HotSpot> hot_map_spots(const sb::HotSpots& h, sb::HotLayer layer,
                                       const HotMapView& v) {
  const std::vector<sb::HotPoint> points = sb::layer_points(h, layer);
  std::vector<sb::HotSpot> spots = sb::cluster_points(points, v.merge);
  if (v.rate) {
    sb::rate_spots(h, spots, v.merge, v.rate_least_s);
    std::erase_if(spots, [](const sb::HotSpot& s) { return !(s.rate > 0); });
  }
  return spots;
}

ui::Image draw_hot_map(const Plate& plate, const sb::HotSpots& h, const HotMapView& v) {
  ui::Image img = plate.image;
  const ov::Frame& fr = plate.frame;
  const float unit = std::max(1.0f, static_cast<float>(std::max(img.width, img.height)) / 1000.0f);
  const float most_r = 34 * unit, least_r = 4 * unit;
  const ui::Font& font = ui::ui_font(ui::Weight::semibold);
  ui::DrawList dl;
  dl.begin(img.width, img.height);

  if (v.stay) {
    float most = 0;
    for (const sb::HotStay& s : h.stays) most = std::max(most, s.seconds);
    const float side = sb::kStayCell * static_cast<float>(fr.scale);
    for (const sb::HotStay& s : h.stays) {
      const float heat = most > 0 ? std::sqrt(s.seconds / most) : 0.0f;
      dl.rect({fr.px(s.at.x) - side / 2, fr.py(s.at.y) - side / 2, side, side},
              ui::with_alpha(kStay, 0.08f + 0.6f * heat));
    }
  }

  const auto circles = [&](sb::HotLayer layer, ui::Color c) {
    const std::vector<sb::HotSpot> spots = hot_map_spots(h, layer, v);
    float most = 0;
    for (const sb::HotSpot& s : spots) most = std::max(most, v.rate ? s.rate : s.weight);
    // The lightest first, so the heaviest circles and their numbers lie on top.
    for (size_t i = spots.size(); i-- > 0;) {
      const sb::HotSpot& s = spots[i];
      const float heat = most > 0 ? (v.rate ? s.rate : s.weight) / most : 0.0f;
      const float r = std::max(least_r, most_r * std::sqrt(heat));
      const float x = fr.px(s.at.x), y = fr.py(s.at.y);
      disc(dl, x, y, r, ui::with_alpha(c, 0.16f + 0.34f * heat), 1.5f * unit,
           ui::with_alpha(c, 0.55f + 0.45f * heat));
      if (layer == sb::HotLayer::attack && sb::is_camp(s))
        ring(dl, x, y, r + 3 * unit, 2.5f * unit, kCamp);
      if (static_cast<int>(i) < v.labels && r >= 9 * unit) {
        const float size = std::clamp(r * 0.8f, 11 * unit, 20 * unit);
        dl.text(font, size, x + unit, y + size * 0.36f + unit, std::to_string(i + 1),
                ui::with_alpha(kInk, 0.8f), ui::Align::center);
        dl.text(font, size, x, y + size * 0.36f, std::to_string(i + 1), {1, 1, 1, 1},
                ui::Align::center);
      }
    }
  };
  if (v.danger) circles(sb::HotLayer::danger, kDanger);
  if (v.attack) circles(sb::HotLayer::attack, kAttack);

  if (v.jumps) {
    // The jumps between the same two cubes, once.
    using Key = std::tuple<int, int, int, int, int, int>;
    struct Way {
      sb::HotEvent first;
      int count = 0;
    };
    std::map<Key, Way> ways;
    const auto cell = [](float a) { return static_cast<int>(std::floor(a / kJumpCell)); };
    for (const sb::HotEvent& e : h.events) {
      if (e.kind != sb::HotKind::jump) continue;
      Way& w = ways[{cell(e.from.x), cell(e.from.y), cell(e.from.z), cell(e.at.x), cell(e.at.y),
                     cell(e.at.z)}];
      if (w.count++ == 0) w.first = e;
    }
    for (const auto& [key, w] : ways) {
      const float ax = fr.px(w.first.from.x), ay = fr.py(w.first.from.y);
      const float bx = fr.px(w.first.at.x), by = fr.py(w.first.at.y);
      const float thick = unit * std::min(5.0f, 1.2f + 0.6f * static_cast<float>(w.count));
      dl.line({ax, ay}, {bx, by}, thick + 1.5f * unit, ui::with_alpha(kInk, 0.55f));
      dl.line({ax, ay}, {bx, by}, thick, kJump);
      disc(dl, ax, ay, 3.2f * unit, kJump, unit, kInk);
      disc(dl, bx, by, 4.2f * unit, {1, 1, 1, 1}, 1.6f * unit, kJump);
    }
  }

  if (v.liquid) {
    for (const char* liquid : {"lava", "slime", "water"}) {
      std::vector<sb::HotPoint> points;
      for (const sb::HotEvent& e : h.events)
        if (e.kind == sb::HotKind::death && e.what == liquid) points.push_back({e.at, 1, 0, true});
      const ui::Color c = liquid_colour(liquid);
      for (const sb::HotSpot& s : sb::cluster_points(points, v.merge)) {
        const float x = fr.px(s.at.x), y = fr.py(s.at.y);
        const float r =
            unit * std::min(16.0f, 5.0f + 2.0f * std::sqrt(static_cast<float>(s.count)));
        for (const float w : {3.6f, 2.0f}) {
          const ui::Color ink = w > 3 ? kInk : c;
          dl.line({x - r, y - r}, {x + r, y + r}, w * unit, ink);
          dl.line({x - r, y + r}, {x + r, y - r}, w * unit, ink);
        }
      }
    }
  }

  // The legend, bottom left.
  struct Row {
    ui::Color c;
    const char* words;
    bool on;
  };
  const Row rows[] = {
      {kDanger, v.rate ? "took damage, died (a minute spent)" : "took damage, died", v.danger},
      {kAttack, v.rate ? "dealt damage, killed (a minute spent)" : "dealt damage, killed",
       v.attack},
      {kCamp, "camping spot", v.attack},
      {liquid_colour("lava"), "died in lava, slime, water", v.liquid},
      {kJump, "rocket jump to its landing", v.jumps},
      {kStay, "time spent", v.stay},
  };
  int shown = 0;
  for (const Row& r : rows) shown += r.on ? 1 : 0;
  const float size = 13 * unit, line = size * 1.5f;
  const float box_w = 290 * unit, box_h = line * static_cast<float>(shown) + size;
  const float x0 = 10 * unit, y0 = static_cast<float>(img.height) - box_h - 10 * unit;
  dl.rect({x0, y0, box_w, box_h}, ui::with_alpha(kInk, 0.72f), 6 * unit);
  float y = y0 + size * 0.5f + line * 0.5f;
  for (const Row& r : rows) {
    if (!r.on) continue;
    disc(dl, x0 + size, y, size * 0.4f, r.c);
    dl.text(font, size, x0 + size * 2, y + size * 0.36f, r.words, {1, 1, 1, 0.95f});
    y += line;
  }

  ui::render(dl, img);
  img.revision++;
  return img;
}

}  // namespace shooters_edge::livemap
