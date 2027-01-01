// Quake II's pages in their own places (q2_menu_look.hpp says where each thing stands).
//
// ge:summary Quake II's menu pages drawn in their own places, banners, rows, credits and quit
// ge:keywords q2-menu quake-ii menu look layout banner rows cursor credits quit dither fade
// ge:skill ui
// ge:test tests/shooters_edge_q2_menu_look_test.cpp
#include "shooters_edge/games/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/menu/question_page.hpp"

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
    {.page = "gameflags",
     .x = 0,
     .y = 0,
     .centred = true,
     .column = Column::right,
     .banner = false},
    {.page = "hostmore", .x = 0, .y = 0, .centred = true, .column = Column::right, .banner = false},
    {.page = "downloads",
     .x = 0,
     .y = 0,
     .centred = true,
     .column = Column::right,
     .title = 6 * kGlyph,
     .banner = false},
};

// A page of the modern menu's: under its banner, a page's names and values from 16 px right of the
// middle; its rows end over the two lines of the focused row's hint.
constexpr Place kModernPlace{
    .page = {}, .x = 16, .y = -70, .centred = true, .column = Column::right};
constexpr float kModernTop = -70, kModernFoot = 96;  // from the middle
// The modern pages the game's own layouts still draw.
constexpr std::string_view kOwnLayouts[] = {"host",   "hostmore",  "gameflags",     "load",
                                            "save",   "addresses", "moreaddresses", "setup",
                                            "single", "multi"};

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
    case ui::ItemKind::choice: {  // in the game's small letters, as all its picks read
      std::string v =
          it.choices.empty() ? std::string() : it.choices[static_cast<size_t>(it.choice)];
      for (char& c : v)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
      return v;
    }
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
    img.rgba.assign(size_t{kTile} * kTile * 4, 0);
    for (int y = 0; y < kTile; y++)
      for (int x = 0; x < kTile; x++)
        if ((x & 3) != ((y & 1) << 1))
          img.rgba[(static_cast<size_t>(y) * kTile + static_cast<size_t>(x)) * 4 + 3] = 255;
    return img;
  }();
  const float step = kTile * l.scale;
  const int rows = static_cast<int>(std::ceil(h / step)),
            cols = static_cast<int>(std::ceil(w / step));
  for (int r = 0; r < rows; r++)
    for (int c = 0; c < cols; c++) {
      ui::Box b;
      b.rect = {static_cast<float>(c) * step, static_cast<float>(r) * step, step, step};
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

int focus_of(const ui::Page& page) {
  int focused = page.focus;
  for (size_t i = 0; focused < 0 && i < page.items.size(); i++)
    if (page.items[i].stop()) focused = static_cast<int>(i);
  return focused;
}

// A modern page's rows as the mode shows them, each `y` classic px under the first; a heading has a
// little room over it.
struct ModernRows {
  struct Row {
    size_t item;
    float y;
  };
  std::vector<Row> rows;
  size_t focus = 0;  // the focused one, in `rows`
  float tall = 0;
};
ModernRows modern_rows(const ui::Menu& menu) {
  constexpr float kHeadingGap = 4;
  const ui::Page& page = menu.top();
  const int focused = focus_of(page);
  ModernRows out;
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (hidden(it) || !menu.shown(page, i)) continue;
    if (heading_row(it) && !out.rows.empty()) out.tall += kHeadingGap;
    if (static_cast<int>(i) == focused) out.focus = out.rows.size();
    out.rows.push_back({i, out.tall});
    out.tall += kRowStep;
  }
  return out;
}

// The rows of a modern page (`kModernPlace`): a heading in the second set, as many rows round the
// focus as the page holds.
void draw_modern(const ClassicPen& pen, const ui::Page& page, const ModernRows& all, double t,
                 std::vector<ui::Rect>* hits) {
  const std::vector<ModernRows::Row>& rows = all.rows;
  const size_t focus_row = all.focus;
  const float down = all.tall;
  const bool blink = static_cast<int64_t>(t * 4) % 2 != 0;
  const int focused = focus_of(page);
  if (rows.empty()) return;
  const float room = kModernFoot - kModernTop + pen.l.more_down;
  size_t first = 0;
  if (down > room) {
    first = focus_row;
    while (first > 0 && rows[focus_row].y - rows[first - 1].y <= std::floor(room / 2)) first--;
    while (first > 0 && down - rows[first - 1].y <= room) first--;
  }
  const float tall = std::min(down, room);
  const float top = kMidY + kModernTop + std::floor((room - tall) / 2) - rows[first].y;
  const float x = kMidX + kModernPlace.x;
  for (size_t r = first; r < rows.size(); r++) {
    const ui::Item& it = page.items[rows[r].item];
    const float y = top + rows[r].y;
    if (rows[r].y + kRowStep - rows[first].y > room) break;
    if (it.kind == ui::ItemKind::label) {
      if (heading_row(it))
        text_to(pen, it.text, x - 2 * kGlyph, y, true, 1);
      else
        pen.text(it.text, std::floor(kMidX - kGlyph * static_cast<float>(it.text.size()) / 2), y,
                 true);
      continue;
    }
    const float o = it.disabled ? 0.5f : 1;
    text_to(pen, it.text, x - 2 * kGlyph, y, false, o);
    const float vx = x + 2 * kGlyph;
    std::string v = modern_value(it);
    float to = vx;
    if (it.kind == ui::ItemKind::slider && !it.disabled) to = vx + slider(pen, it, vx, y, o);
    if (static_cast<int>(rows[r].item) == focused) {
      pen.glyph(blink ? 13 : 12, x, y);
      if (it.kind == ui::ItemKind::text && blink) v += static_cast<char>(11);
    }
    pen.text(v, to, y, false, o);
    to += kGlyph * static_cast<float>(v.size());
    const float from = x - kGlyph - kGlyph * static_cast<float>(it.text.size());
    if (hits != nullptr) (*hits)[rows[r].item] = pen.at(from, y, to - from, kGlyph);
  }
}

// The focused row's hint over the window's foot, in two lines at most.
void modern_hint(const ClassicPen& pen, const ui::Page& page) {
  float y = kMidY + kModernFoot + pen.l.more_down + 4;
  for (const std::string& line : hint_lines(page, line_chars(pen.l))) {
    pen.text(line, std::floor(kMidX - kGlyph * static_cast<float>(line.size()) / 2), y, false);
    y += kGlyph + 1;
  }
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

// A typed row: its name read from the right of the column (none on a row without one), the
// field's frame `shown` cells long, and the words in it.
float field(const ClassicPen& pen, std::string_view name, const std::string& entry, float x,
            float y, size_t shown, bool focus, bool blink) {
  if (!name.empty()) text_to(pen, name, x - 2 * kGlyph, y, true, 1);
  pen.glyph(18, x + 2 * kGlyph, y - 4);
  pen.glyph(24, x + 2 * kGlyph, y + 4);
  for (size_t i = 0; i < shown; i++) {
    pen.glyph(19, x + kGlyph * static_cast<float>(i + 3), y - 4);
    pen.glyph(25, x + kGlyph * static_cast<float>(i + 3), y + 4);
  }
  pen.glyph(20, x + kGlyph * static_cast<float>(shown + 3), y - 4);
  pen.glyph(26, x + kGlyph * static_cast<float>(shown + 3), y + 4);
  const std::string words = entry.size() > shown ? entry.substr(entry.size() - shown) : entry;
  pen.text(words, x + 3 * kGlyph, y, false);
  if (focus) pen.glyph(blink ? 11 : ' ', x + kGlyph * static_cast<float>(words.size() + 3), y);
  return kGlyph * static_cast<float>(shown + 4);
}

// A row's name and the words of its field: a text item's typed words, a choice's pick, or for a
// row typed in the console the words after its name and two spaces.
std::pair<std::string, std::string> name_and_words(const ui::Item& it) {
  if (it.kind == ui::ItemKind::text) return {it.text, it.entry};
  if (it.kind == ui::ItemKind::choice) return {it.text, value_of(it)};
  const size_t cut = it.text.find("  ");
  if (cut == std::string::npos) return {it.text, {}};
  return {it.text.substr(0, cut), it.text.substr(cut + 2)};
}

constexpr int kClearColour = 2;   // the software renderer's fill under a view with no world
constexpr float kClearBelow = 4;  // the view drawn that much taller than its box

// A picture at its own pixels (a skin's icon, never enhanced) with its corner at (x, y).
void own_pixels(const ClassicPen& pen, const ui::Image* img, float x, float y) {
  if (img == nullptr) return;
  ui::Box b;
  b.rect = pen.at(x, y, static_cast<float>(img->width), static_cast<float>(img->height));
  b.image = img;
  b.uv = {0, 0, static_cast<float>(img->width), static_cast<float>(img->height)};
  b.nearest = true;
  b.feather = 0;
  pen.dl.box(b);
}

void draw_setup(const ClassicPen& pen, const ui::Menu& menu, double t, bool soft,
                std::vector<ui::Rect>* hits) {
  const ui::Page& page = menu.top();
  const float x = kMidX + kSetupX, top = kMidY + kSetupY;
  const bool blink = static_cast<int64_t>(t * 4) % 2 != 0;
  int focused = page.focus;
  for (size_t i = 0; focused < 0 && i < page.items.size(); i++)
    if (page.items[i].stop()) focused = static_cast<int>(i);
  float last = top + kSpinTop, extra = 2 * kRowStep;
  for (size_t k = 0; k < std::size(kSetupSpins); k++)
    if (page.find(kSetupSpins[k]) != nullptr)
      last = top + kSpinTop + kSpinStep * static_cast<float>(k);
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (hidden(it) || !menu.shown(page, i)) continue;
    const bool focus = static_cast<int>(i) == focused;
    const float o = it.disabled ? 0.5f : 1;
    ui::Rect box;
    if (it.id == "name") {
      const auto [name, words] = name_and_words(it);
      const float w = field(pen, name, words, x, top, 20, focus, blink);
      box = pen.at(x - 6 * kGlyph, top, 6 * kGlyph + w, kGlyph);
    } else if (const auto at = std::find(std::begin(kSetupSpins), std::end(kSetupSpins), it.id);
               at != std::end(kSetupSpins)) {
      const float y = top + kSpinTop + kSpinStep * static_cast<float>(at - std::begin(kSetupSpins));
      // The title ends at the column's left by its own length, as the game's titles stand.
      text_to(pen, it.text, x - 6 * kGlyph + kGlyph * static_cast<float>(it.text.size()),
              y - kRowStep, true, o);
      const std::string v = value_of(it);
      pen.text(v, x + kSpinValue, y, false, o);
      if (focus) pen.glyph(blink ? 13 : 12, x + kSpinCursor, y);
      box = pen.at(x + kSpinCursor, y, kGlyph * static_cast<float>(v.size() + 1), kGlyph);
    } else if (it.kind != ui::ItemKind::label) {  // DOWNLOAD OPTIONS, written from the left
      const float y = last + extra;               // (the modern menu's others under it)
      extra += kRowStep;
      const std::string v = value_of(it);
      pen.text(it.text, x - 5 * kGlyph, y, !v.empty(), o);
      if (!v.empty())
        pen.text(v, x - 4 * kGlyph + kGlyph * static_cast<float>(it.text.size()), y, false, o);
      if (focus) pen.glyph(blink ? 13 : 12, x - 6 * kGlyph, y);
      box = pen.at(x - 6 * kGlyph, y, kGlyph * static_cast<float>(it.text.size() + 1), kGlyph);
    }
    if (hits != nullptr) (*hits)[i] = box;
  }
  text_box(pen, kMidX - kGlyph, kMidY + kFigureTop - 5, static_cast<int>(kFigureW / kGlyph),
           static_cast<int>(kFigureH / kGlyph));
  // The figure's view: in the software look the renderer's fill over the box first (the view runs
  // a little past the box's foot); the skin's icon left of the column, level with the view's top.
  if (soft)
    pen.dl.rect(pen.at(kMidX, kMidY + kFigureTop, kFigureW, kFigureH + kClearBelow),
                pen.art.colour(kClearColour));
  if (const ui::Item* skin = page.find("figskin"))
    own_pixels(pen, skin->picture, x - 5 * kGlyph, kMidY + kFigureTop);
}

// START SERVER, centred on its rows as the game had them: two picks 20 px apart (the map, the
// rules), four typed boxes 18 px apart from 36 px (the limits, the players, the name), then the
// actions 20 px apart from 108 px written from 24 px right of the column; the page's middle on the
// actions' first two rows. A row we add (more...) follows the actions.
enum class HostKind : uint8_t { pick, box, act };
struct HostLook {
  std::string_view id;
  HostKind kind;
  size_t shown = 0;  // a box's cells
};
constexpr size_t kNumberCells = 3, kNameCells = 12;
constexpr HostLook kHostLook[] = {
    {"map", HostKind::pick},
    {"deathmatch", HostKind::pick},
    {"timelimit", HostKind::box, kNumberCells},
    {"fraglimit", HostKind::box, kNumberCells},
    {"maxclients", HostKind::box, kNumberCells},
    {"sv_hostname", HostKind::box, kNameCells},
    {"dmflags", HostKind::act},
    {"start", HostKind::act},
    {"more", HostKind::act},
};
constexpr float kPickStep = 20, kBoxTop = 36, kBoxStep = 18, kActStep = 20, kActX = 24;
constexpr int kHostActs = 2;  // the actions the game had, which the page is centred on

// A row's top from the page's top, by its kind and its place among its kind.
float host_row_y(HostKind kind, int nth) {
  const float act_top = kBoxTop + kBoxStep * 4;
  switch (kind) {
    case HostKind::pick:
      return kPickStep * static_cast<float>(nth);
    case HostKind::box:
      return kBoxTop + kBoxStep * static_cast<float>(nth);
    case HostKind::act:
      return act_top + kActStep * static_cast<float>(nth);
  }
  return 0;
}

std::string_view draw_host(const ClassicPen& pen, const ui::Page& page, double t,
                           std::vector<ui::Rect>* hits) {
  const float height = host_row_y(HostKind::act, kHostActs - 1) + kRowStep;
  const float x = kMidX, top = kMidY - std::floor(height / 2);
  const bool blink = static_cast<int64_t>(t * 4) % 2 != 0;
  const int focused = focus_of(page);
  int nth[3] = {0, 0, 0};
  std::string_view status;
  for (const HostLook& look : kHostLook) {
    const int k = nth[static_cast<int>(look.kind)]++;
    const auto at = std::find_if(page.items.begin(), page.items.end(),
                                 [&look](const ui::Item& it) { return it.id == look.id; });
    if (at == page.items.end()) continue;
    const ui::Item& it = *at;
    const size_t i = static_cast<size_t>(at - page.items.begin());
    const bool focus = static_cast<int>(i) == focused;
    const float y = top + host_row_y(look.kind, k);
    const float o = it.disabled ? 0.5f : 1;
    ui::Rect box;
    if (look.kind == HostKind::box) {
      auto [name, words] = name_and_words(it);
      if (words == "none") words = "0";  // no limit, as the game's box reads it
      const float w = field(pen, name, words, x, y, look.shown, focus, blink);
      box = pen.at(x - kGlyph * static_cast<float>(name.size() + 1), y,
                   kGlyph * static_cast<float>(name.size() + 1) + w, kGlyph);
      if (focus && look.shown == kNumberCells && it.id != "maxclients") status = "0 = no limit";
    } else if (look.kind == HostKind::pick) {
      text_to(pen, it.text, x - 2 * kGlyph, y, true, o);
      std::string v = value_of(it);
      if (!it.hint.empty() && it.id == "map") {  // the map's title, its file's name under it
        pen.text(it.hint, x + 2 * kGlyph, y, false, o);
        for (char& c : v)
          if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        pen.text(v, x + 2 * kGlyph, y + kRowStep, false, o);
        if (it.hint.size() > v.size()) v = it.hint;
      } else {
        pen.text(v, x + 2 * kGlyph, y, false, o);
      }
      if (focus) pen.glyph(blink ? 13 : 12, x, y);
      box = pen.at(x - kGlyph * static_cast<float>(it.text.size() + 1), y,
                   kGlyph * static_cast<float>(it.text.size() + v.size() + 3), kGlyph);
    } else {
      pen.text(it.text, x + kActX - kGlyph, y, false, o);
      if (focus) pen.glyph(blink ? 13 : 12, x, y);
      box = pen.at(x, y, kActX - kGlyph + kGlyph * static_cast<float>(it.text.size()), kGlyph);
    }
    if (hits != nullptr) (*hits)[i] = box;
  }
  return status;
}

// The ADDRESS BOOK: a typed box 30 cells long a server, 18 px apart, from 142 px left of the
// middle and 58 px above it, with no name; a row we add (more...) under the last.
constexpr float kBookX = -142, kBookY = -58, kBookStep = 18;
constexpr size_t kBookCells = 30;

void draw_book(const ClassicPen& pen, const ui::Page& page, double t, std::vector<ui::Rect>* hits) {
  const float x = kMidX + kBookX;
  const bool blink = static_cast<int64_t>(t * 4) % 2 != 0;
  const int focused = focus_of(page);
  float y = kMidY + kBookY;
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (hidden(it)) continue;
    const bool focus = static_cast<int>(i) == focused;
    ui::Rect box;
    if (it.kind == ui::ItemKind::text) {
      const float w = field(pen, {}, it.entry, x, y, kBookCells, focus, blink);
      box = pen.at(x + 2 * kGlyph, y - 4, w - 2 * kGlyph, kRowStep + 6);
    } else {
      pen.text(it.text, x + 2 * kGlyph, y, false, it.disabled ? 0.5f : 1);
      if (focus) pen.glyph(blink ? 13 : 12, x, y);
      box = pen.at(x, y, kGlyph * static_cast<float>(it.text.size() + 2), kGlyph);
    }
    if (hits != nullptr) (*hits)[i] = box;
    y += kBookStep;
  }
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
  const bool book = page.id == "addresses" || page.id == "moreaddresses", serve = page.id == "host";
  const ui::Image* quit = page.id == "quit" ? art.find("quit") : nullptr;
  if ((page.id == "main" || (art.modern && page.id == "game")) &&
      art.of("q2")) {  // the root: a plate a row (q2_classic_root.cpp)
    const ClassicLayout l = q2_root_layout(menu, art, f.width, f.height);
    dl.rect({0, 0, static_cast<float>(dl.width()), static_cast<float>(dl.height())},
            ui::hex(0x000000, 0.6f));
    draw_q2_root(ClassicPen{dl, art, l}, page, f.t);
    if (hits != nullptr) *hits = l.items;
    return true;
  }
  const bool modern = art.modern && page.id != "quit" && page.id != "credits" &&
                      page.id != "newgame" && page.id != kQuestionBox &&
                      std::ranges::find(kOwnLayouts, page.id) == std::end(kOwnLayouts);
  if (modern && !art.glyphs.empty()) {
    const ModernRows rows = modern_rows(menu);
    const ClassicLayout l =
        classic_page_screen(art, f.width, f.height, rows.tall - (kModernFoot - kModernTop));
    const ClassicPen pen{dl, art, l};
    fade(dl, l, f.soft);
    if (hits != nullptr) hits->assign(page.items.size(), {});
    q2_classic_title(pen, {.page = page.id, .words = page.title});
    draw_modern(pen, page, rows, f.t, hits);
    modern_hint(pen, page);
    return true;
  }
  if ((p == nullptr && !credits && !setup && !book && !serve && quit == nullptr) ||
      art.glyphs.empty())
    return false;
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
    draw_setup(pen, menu, f.t, f.soft, hits);
    foot(pen, {});
    return true;
  }
  if (serve) {
    foot(pen, draw_host(pen, page, f.t, hits));
    return true;
  }
  if (book) {
    if (const ui::Image* banner = art.find(banner_of("addresses")); banner != nullptr)
      pen.picture(banner, std::floor(kMidX - art.width_of(*banner) / 2), kMidY - kBannerRise);
    draw_book(pen, page, f.t, hits);
    foot(pen, {});
    return true;
  }
  if (const ui::Image* banner = p->banner ? art.find(banner_of(page.id)) : nullptr;
      banner != nullptr)
    pen.picture(banner, std::floor(kMidX - art.width_of(*banner) / 2), kMidY - kBannerRise);
  draw_rows(pen, page, *p, f.t, hits);
  // DEATHMATCH FLAGS: the number its rows make, as the game showed it under them.
  const std::string flags =
      page.id == "gameflags" ? "dmflags = " + std::to_string(q2_dmflags(page)) : std::string();
  foot(pen, page.id == "gameflags" ? std::string_view(flags) : p->status);
  return true;
}

}  // namespace

const ClassicPages& q2_classic_pages() {
  static const ClassicPages pages{.draw = draw,
                                  .figure = setup_figure,
                                  .title = q2_classic_title,
                                  .word = q2_classic_word,
                                  .word_width = q2_classic_word_width,
                                  .roll_page = "credits"};
  return pages;
}

const OwnLook& q2_look() {
  static const OwnLook look{.load = nullptr,
                            .draw = nullptr,
                            .figure = nullptr,
                            .classic = &q2_classic_pages(),
                            .pointers = q2_pointers()};
  return look;
}

}  // namespace shooters_edge::menu
