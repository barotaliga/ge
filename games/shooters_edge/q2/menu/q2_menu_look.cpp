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
// the middle, unless `centred` (the rows' height halved above the middle); `step` px from a row to
// the next; `status` the line on the window's foot; `title` where a page's own title row (a label
// with words) ends, from `x`; `banner` false for a page the game drew no banner over.
enum class Column : uint8_t { left, right };  // a row written from the left, or a setting's name
struct Place {
  std::string_view page;
  float x, y;
  bool centred;
  Column column;
  float step = kRowStep;
  std::string_view status = {};
  float title = 0;
  bool banner = true;
};
constexpr Place kPlaces[] = {
    {"single", 0, 0, true, Column::left},
    {"multi", -64, 0, true, Column::left},
    {"load", -120, -58, false, Column::left},
    {"save", -120, -58, false, Column::left},
    {"options", 0, -58, false, Column::right},
    {"video", -kGlyph, 0, true, Column::right},
    {"keys", 0, 0, true, Column::right, kRowStep - 1, "enter to change, backspace to clear"},
    {.page = "downloads",
     .x = 0,
     .y = 0,
     .centred = true,
     .column = Column::right,
     .title = 6 * kGlyph,
     .banner = false},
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

// The bar along the window's foot a status line stands on: black with none, else the palette's
// dark grey under the line, centred.
void foot(const ClassicPen& pen, std::string_view status) {
  ui::DrawList& dl = pen.dl;
  const float w = static_cast<float>(dl.width()), h = static_cast<float>(dl.height());
  const float tall = kGlyph * pen.l.scale;
  dl.rect({0, h - tall, w, tall}, status.empty() ? ui::hex(0x000000) : pen.art.colour(4));
  if (status.empty()) return;
  const float x = std::floor((w / 2 - pen.l.x) / pen.l.scale) -
                  kGlyph * std::floor(static_cast<float>(status.size()) / 2);
  pen.text(status, x, (h - tall - pen.l.y) / pen.l.scale, false);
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
  float rows = 0;
  for (const ui::Item& it : page.items)
    if (!hidden(it)) rows += 1;
  const float height = rows > 0 ? (rows - 1) * p.step + kRowStep : 0;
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
    y += p.step;
    if (gap(it)) continue;
    if (it.kind == ui::ItemKind::label) {  // the page's own title, in the second set
      text_to(pen, it.text, x + p.title, row, true, 1);
      continue;
    }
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

// PLAYER SETUP: the name in its box at the top, then each spin under its own title down the left
// of the figure, 24 px apart, the figure turning in a text box to the right of the middle; a row
// we add (the figure's weapon) takes the blank place before CONNECT SPEED.
constexpr float kSetupX = -95, kSetupY = -97;   // the page's corner from the middle
constexpr float kSpinTop = 70, kSpinStep = 24;  // the first spin's row, the step to the next
constexpr float kSpinValue = -40, kSpinCursor = -48;
constexpr std::string_view kSetupSpins[] = {"model", "figskin", "hand", "figweapon", "rate"};
constexpr float kFigureTop = -72, kFigureW = 144, kFigureH = 168;  // the figure's view

// The text box of the glyph sheet's frame pieces round `cols` x `rows` cells, its corner at (x, y).
void text_box(const ClassicPen& pen, float x, float y, int cols, int rows) {
  for (int r = -1; r <= rows; r++)
    for (int c = -1; c <= cols; c++) {
      const int across = c < 0 ? 0 : c == cols ? 2 : 1, down = r < 0 ? 0 : r == rows ? 2 : 1;
      pen.glyph(static_cast<uint8_t>(1 + across + 3 * down), x + kGlyph * static_cast<float>(c + 1),
                y + kGlyph * static_cast<float>(r + 1));
    }
}

// A typed row: its name read from the right of the column, the field's frame and the words in it
// (a row typed in the console carries them after its name and two spaces).
float field(const ClassicPen& pen, const ui::Item& it, float x, float y, bool focus, bool blink) {
  constexpr size_t kShown = 20;
  const size_t cut = it.text.find("  ");
  const std::string name = it.text.substr(0, cut);
  const std::string entry =
      !it.entry.empty() || cut == std::string::npos ? it.entry : it.text.substr(cut + 2);
  text_to(pen, name, x - 2 * kGlyph, y, true, 1);
  pen.glyph(18, x + 2 * kGlyph, y - 4);
  pen.glyph(24, x + 2 * kGlyph, y + 4);
  for (size_t i = 0; i < kShown; i++) {
    pen.glyph(19, x + kGlyph * static_cast<float>(i + 3), y - 4);
    pen.glyph(25, x + kGlyph * static_cast<float>(i + 3), y + 4);
  }
  pen.glyph(20, x + kGlyph * (kShown + 3), y - 4);
  pen.glyph(26, x + kGlyph * (kShown + 3), y + 4);
  const std::string shown = entry.size() > kShown ? entry.substr(entry.size() - kShown) : entry;
  pen.text(shown, x + 3 * kGlyph, y, false);
  if (focus) pen.glyph(blink ? 11 : ' ', x + kGlyph * static_cast<float>(shown.size() + 3), y);
  return kGlyph * (kShown + 4);
}

void draw_setup(const ClassicPen& pen, const ui::Page& page, double t,
                std::vector<ui::Rect>* hits) {
  const float x = kMidX + kSetupX, top = kMidY + kSetupY;
  const bool blink = static_cast<int64_t>(t * 4) % 2 != 0;
  int focused = page.focus;
  for (size_t i = 0; focused < 0 && i < page.items.size(); i++)
    if (page.items[i].stop()) focused = static_cast<int>(i);
  float last = top + kSpinTop;
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    const bool focus = static_cast<int>(i) == focused;
    const float o = it.disabled ? 0.5f : 1;
    ui::Rect box;
    if (it.id == "name") {
      const float w = field(pen, it, x, top, focus, blink);
      box = pen.at(x - 6 * kGlyph, top, 6 * kGlyph + w, kGlyph);
    } else if (const auto at = std::find(std::begin(kSetupSpins), std::end(kSetupSpins), it.id);
               at != std::end(kSetupSpins)) {
      const float y = top + kSpinTop + kSpinStep * static_cast<float>(at - std::begin(kSetupSpins));
      last = y;
      // The title ends at the column's left by its own length, as the game's titles stand.
      text_to(pen, it.text, x - 6 * kGlyph + kGlyph * static_cast<float>(it.text.size()),
              y - kRowStep, true, o);
      const std::string v = value_of(it);
      pen.text(v, x + kSpinValue, y, false, o);
      if (focus) pen.glyph(blink ? 13 : 12, x + kSpinCursor, y);
      box = pen.at(x + kSpinCursor, y, kGlyph * static_cast<float>(v.size() + 1), kGlyph);
    } else if (it.kind == ui::ItemKind::action) {  // DOWNLOAD OPTIONS, written from the left
      const float y = last + 2 * kRowStep;
      pen.text(it.text, x - 5 * kGlyph, y, false, o);
      if (focus) pen.glyph(blink ? 13 : 12, x - 6 * kGlyph, y);
      box = pen.at(x - 6 * kGlyph, y, kGlyph * static_cast<float>(it.text.size() + 1), kGlyph);
    }
    if (hits != nullptr) (*hits)[i] = box;
  }
  text_box(pen, kMidX - kGlyph, kMidY + kFigureTop - 5, static_cast<int>(kFigureW / kGlyph),
           static_cast<int>(kFigureH / kGlyph));
}

ui::Rect setup_figure(const ClassicArt& art, const ClassicPageFrame& f) {
  const ClassicLayout l = classic_screen(art, f.width, f.height);
  return {l.x + kMidX * l.scale, l.y + (kMidY + kFigureTop) * l.scale, kFigureW * l.scale,
          kFigureH * l.scale};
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
  const bool credits = page.id == "credits", setup = page.id == "setup";
  const ui::Image* quit = page.id == "quit" ? art.find("quit") : nullptr;
  if ((p == nullptr && !credits && !setup && quit == nullptr) || art.glyphs.empty()) return false;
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
  if (setup) {
    draw_setup(pen, page, f.t, hits);
    foot(pen, {});
    return true;
  }
  if (const ui::Image* banner = p->banner ? art.find(banner_of(page.id)) : nullptr;
      banner != nullptr)
    pen.picture(banner, std::floor(kMidX - art.width_of(*banner) / 2), kMidY - kBannerRise);
  draw_rows(pen, page, *p, f.t, hits);
  foot(pen, p->status);
  return true;
}

}  // namespace

const ClassicPages& q2_classic_pages() {
  static const ClassicPages pages{.draw = draw, .figure = setup_figure};
  return pages;
}

}  // namespace shooters_edge::menu
