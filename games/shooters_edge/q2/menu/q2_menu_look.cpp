// Quake II's pages in their own places (q2_menu_look.hpp says where each thing stands).
//
// ge:summary Quake II's menu pages drawn in their own places, banners, rows, credits and quit
// ge:keywords q2-menu quake-ii menu look layout banner rows cursor credits quit dither fade
// ge:skill ui
// ge:test tests/shooters_edge_q2_menu_look_test.cpp
#include "shooters_edge/q2/menu/q2_menu_look.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

// The window's middle on the classic screen (classic_view.hpp's 320 x 200 coordinates, Quake II's
// 240 px screen starting 20 px above them).
constexpr float kMidX = 160, kMidY = 100;
constexpr float kBannerRise = 110;  // the banner's top above the middle
constexpr float kRowStep = 10;      // a row's height, a blank row's too
constexpr float kGlyph = 8;
constexpr float kScrollSpeed = 25;  // the credits' climb, classic px a second

// Where a page's rows start: `x` from the middle, the cursor's column; `y` the first row's top from
// the middle, unless `centred` (the rows' height halved above the middle).
enum class Column : uint8_t { left, right };  // a row written from the left, or a setting's name
struct Place {
  std::string_view page;
  float x, y;
  bool centred;
  Column column;
};
constexpr Place kPlaces[] = {
    {"single", 0, 0, true, Column::left},
    {"multi", -64, 0, true, Column::left},
    {"load", -120, -58, false, Column::left},
    {"save", -120, -58, false, Column::left},
};

const Place* place_of(std::string_view page) {
  for (const Place& p : kPlaces)
    if (p.page == page) return &p;
  return nullptr;
}

bool gap(const ui::Item& it) { return it.kind == ui::ItemKind::label && it.text.empty(); }
bool hidden(const ui::Item& it) { return it.kind == ui::ItemKind::back; }

std::string value_of(const ui::Item& it) {
  switch (it.kind) {
    case ui::ItemKind::toggle:
      return it.on ? "yes" : "no";
    case ui::ItemKind::choice:
      return it.choices.empty() ? std::string() : it.choices[static_cast<size_t>(it.choice)];
    case ui::ItemKind::text:
      return it.entry;
    default:
      return {};
  }
}

// The game faded under the menu: three pixels in four black, in a pattern that shifts by two every
// other line (the software renderer), or an even 80 % black.
void fade(ui::DrawList& dl, const ClassicLayout& l, bool soft) {
  const float w = static_cast<float>(dl.width()), h = static_cast<float>(dl.height());
  if (!soft) {
    dl.rect({0, 0, w, h}, ui::hex(0x000000, 0.8f));
    return;
  }
  constexpr int kTile = 64;
  static const ui::Image tile = [] {
    ui::Image img;
    img.width = img.height = kTile;
    img.rgba.assign(static_cast<size_t>(kTile * kTile * 4), 0);
    for (int y = 0; y < kTile; y++)
      for (int x = 0; x < kTile; x++)
        if ((x & 3) != ((y & 1) << 1)) img.rgba[static_cast<size_t>((y * kTile + x) * 4 + 3)] = 255;
    return img;
  }();
  const float step = kTile * l.scale;
  for (float y = 0; y < h; y += step)
    for (float x = 0; x < w; x += step) {
      ui::Box b;
      b.rect = {x, y, step, step};
      b.image = &tile;
      b.uv = {0, 0, kTile, kTile};
      b.nearest = true;
      b.feather = 0;
      dl.box(b);
    }
}

// The bar along the window's foot a status line stands on: black with none.
void foot(ui::DrawList& dl, const ClassicLayout& l) {
  const float h = static_cast<float>(dl.height()), tall = kGlyph * l.scale;
  dl.rect({0, h - tall, static_cast<float>(dl.width()), tall}, ui::hex(0x000000));
}

// Text with its last letter's cell starting at `x` (a setting's name, read from the right).
void text_to(const ClassicPen& pen, std::string_view s, float x, float y, bool alt, float o) {
  pen.text(s, x - kGlyph * static_cast<float>(s.size() - 1), y, alt, o);
}

// The slider: its ends and bar from `x`, the knob at the value's share of ten cells.
float slider(const ClassicPen& pen, const ui::Item& it, float x, float y, float o) {
  constexpr int kCells = 10;
  pen.glyph(128, x, y, o);
  for (int i = 0; i < kCells; i++) pen.glyph(129, x + kGlyph * static_cast<float>(i + 1), y, o);
  pen.glyph(130, x + kGlyph * (kCells + 1), y, o);
  const double span = it.max - it.min;
  const float share =
      span > 0 ? static_cast<float>(std::clamp((it.value - it.min) / span, 0.0, 1.0)) : 0;
  pen.glyph(131, std::floor(x + kGlyph + (kCells - 1) * kGlyph * share), y, o);
  return kGlyph * (kCells + 2);
}

void draw_rows(const ClassicPen& pen, const ui::Page& page, const Place& p, double t,
               std::vector<ui::Rect>* hits) {
  float height = 0;
  for (const ui::Item& it : page.items)
    if (!hidden(it)) height += kRowStep;
  const float x = kMidX + p.x;
  float y = p.centred ? kMidY - std::floor(height / 2) : kMidY + p.y;
  const bool blink = static_cast<int64_t>(t * 4) % 2 != 0;
  // The cursor on the first row a player can pick until the page has a focus of its own.
  int focused = page.focus;
  for (size_t i = 0; focused < 0 && i < page.items.size(); i++)
    if (page.items[i].stop()) focused = static_cast<int>(i);
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (hidden(it)) continue;
    const float row = y;
    y += kRowStep;
    if (gap(it)) continue;
    // A row the game greys is a setting; a row written from the left is never greyed (an empty
    // save slot reads <EMPTY> in white).
    const float o = it.disabled && p.column == Column::right ? 0.5f : 1;
    const bool focus = static_cast<int>(i) == focused;
    float from = 0, to = 0;
    if (p.column == Column::left) {
      pen.text(it.text, x - 2 * kGlyph, row, false, o);
      if (focus) pen.glyph(blink ? 13 : 12, x - 3 * kGlyph, row);
      from = x - 3 * kGlyph;
      to = x - 2 * kGlyph + kGlyph * static_cast<float>(it.text.size());
    } else {
      const bool setting = it.kind != ui::ItemKind::action;
      text_to(pen, it.text, x - 2 * kGlyph, row, setting, o);
      from = x - kGlyph - kGlyph * static_cast<float>(it.text.size());
      to = x;
      if (it.kind == ui::ItemKind::slider) {
        to = x + 2 * kGlyph + slider(pen, it, x + 2 * kGlyph, row, o);
      } else if (setting) {
        const std::string v = value_of(it);
        pen.text(v, x + 2 * kGlyph, row, false, o);
        to = x + 2 * kGlyph + kGlyph * static_cast<float>(v.size());
      }
      if (focus) pen.glyph(blink ? 13 : 12, x, row);
    }
    if (hits != nullptr) (*hits)[i] = pen.at(from, row, to - from, kGlyph);
  }
}

// The window's foot on the classic screen, classic px down from its top.
float window_foot(const ClassicLayout& l, int height) {
  return (static_cast<float>(height) - l.y) / l.scale;
}

void draw_credits(const ClassicPen& pen, const ClassicPageFrame& f) {
  const std::span<const std::string_view> lines = q2_credits();
  const float bottom = window_foot(pen.l, f.height), top = -pen.l.y / pen.l.scale;
  const float run = bottom - top + kRowStep * static_cast<float>(lines.size());
  const float climbed = std::fmod(static_cast<float>(f.shown) * kScrollSpeed, run);
  float y = bottom - climbed;
  for (std::string_view line : lines) {
    const bool heading = !line.empty() && line[0] == '+';
    if (heading) line.remove_prefix(1);
    if (y > top - kGlyph && y < bottom)
      pen.text(line, std::floor(kMidX - kGlyph * static_cast<float>(line.size()) / 2), y, heading);
    y += kRowStep;
  }
}

bool draw(ui::DrawList& dl, const ui::Menu& menu, const ClassicArt& art, const ClassicPageFrame& f,
          std::vector<ui::Rect>* hits) {
  const ui::Page& page = menu.top();
  const Place* p = place_of(page.id);
  const bool credits = page.id == "credits";
  const ui::Image* quit = page.id == "quit" ? art.find("quit") : nullptr;
  if ((p == nullptr && !credits && quit == nullptr) || art.glyphs.empty()) return false;
  const ClassicLayout l = classic_screen(art, f.width, f.height);
  const ClassicPen pen{dl, art, l};
  fade(dl, l, f.soft);
  if (hits != nullptr) hits->assign(page.items.size(), {});
  if (quit != nullptr) {
    pen.picture(quit, std::floor(kMidX - art.width_of(*quit) / 2),
                std::floor(kMidY - art.height_of(*quit) / 2));
    return true;
  }
  if (credits) {
    draw_credits(pen, f);
    return true;
  }
  if (const ui::Image* banner = art.find(banner_of(page.id)); banner != nullptr)
    pen.picture(banner, std::floor(kMidX - art.width_of(*banner) / 2), kMidY - kBannerRise);
  draw_rows(pen, page, *p, f.t, hits);
  foot(dl, l);
  return true;
}

}  // namespace

const ClassicPages& q2_classic_pages() {
  static const ClassicPages pages{.draw = draw};
  return pages;
}

}  // namespace shooters_edge::menu
