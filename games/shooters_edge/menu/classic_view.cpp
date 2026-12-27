// The main menu laid out and drawn in the classic look (classic_view.hpp).
//
// ge:summary Lays out and draws the main menu on the classic 320x200 screen in the pack's pictures
// ge:keywords menu classic layout draw strip glyphs cursor slider text-box help dim carved-letters
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/classic_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/menu/question_page.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

constexpr int kScreenW = 320, kScreenH = 200;
constexpr float kRowTop = 32;
constexpr float kLabelEnd = ClassicColumns{}.label_end;
constexpr size_t kLabelChars = 22;

// A row's columns: the game's own where it sets a row apart (`ClassicPages::columns`), else the
// menu's.
ClassicColumns columns_of(const ClassicPages* pages, const ui::Page& page, const ui::Item& it) {
  if (pages != nullptr && pages->columns != nullptr) return pages->columns(page.id, it);
  return {};
}

// The glyphs a row's label holds on a layout: right-aligned to `end`, clear of the plaque.
size_t label_chars(const ClassicLayout& l, float end = kLabelEnd) {
  if (l.label_left <= 0) return kLabelChars;
  const auto room = static_cast<size_t>(std::max(0.0f, (end - l.label_left) / 8));
  return std::min(kLabelChars, room);
}
constexpr int kSliderCells = 10;

}  // namespace

// "MOUSE SPEED" as the classic menu wrote it: "Mouse speed".
std::string sentence(std::string_view s) {
  std::string out(s);
  bool first = true;
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z' && !first) c = static_cast<char>(c - 'A' + 'a');
    if (c != ' ') first = false;
  }
  return out;
}

bool carve_word(const ClassicPen& pen, std::string_view id, float x, float y, bool lit) {
  const ClassicPages* pages = pen.art.pages;
  return pages != nullptr && pages->word != nullptr && pages->word(pen, id, x, y, lit);
}

float carved_width(const ClassicArt& art, std::string_view id) {
  const ClassicPages* pages = art.pages;
  return pages != nullptr && pages->word_width != nullptr ? pages->word_width(art, id) : 0;
}

namespace {

bool drawn(const ui::Item& it) { return !(it.kind == ui::ItemKind::back && it.disabled); }

// The game's box when `page` is the quit page asking a question of several lines (a label of
// several lines), else null.
const ClassicQuestion* question_of(const ClassicPages* pages, const ui::Page& page) {
  if (pages == nullptr || pages->question == nullptr || page.id != "quit") return nullptr;
  for (const ui::Item& it : page.items)
    if (it.kind == ui::ItemKind::label && it.text.find('\n') != std::string::npos)
      return pages->question;
  return nullptr;
}

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

std::string value_of(const ui::Item& it) {
  switch (it.kind) {
    case ui::ItemKind::toggle:
      return it.on ? "on" : "off";
    case ui::ItemKind::choice:
      return it.choices.empty() ? std::string() : lower(it.choices[static_cast<size_t>(it.choice)]);
    case ui::ItemKind::text:
      return it.entry;
    default:
      return {};
  }
}

}  // namespace

int help_pages(const ClassicArt& art) {
  return art.pages != nullptr && art.pages->help_pages != nullptr ? art.pages->help_pages(art) : 0;
}

ClassicLayout classic_screen(int width, int height, float tall, float want, float share) {
  const float fit = std::max(1.0f, std::floor(std::min(static_cast<float>(width) / kScreenW,
                                                       static_cast<float>(height) / tall)));
  ClassicLayout l;
  l.scale = want > 0 ? std::max(1.0f, want) : std::max(1.0f, std::round(fit * share));
  l.x = std::floor((static_cast<float>(width) - kScreenW * l.scale) / 2);
  l.y = std::floor((static_cast<float>(height) - tall * l.scale) / 2) +
        (tall - kScreenH) / 2 * l.scale;
  return l;
}

ClassicLayout classic_screen_on_foot(int width, int height, float want) {
  ClassicLayout l = classic_screen(width, height, kScreenH, want, 1);
  l.y = static_cast<float>(height) - kScreenH * l.scale;
  return l;
}

ClassicLayout classic_screen(int width, int height) {
  return classic_screen(width, height, kScreenH, 0, 1);
}

ClassicLayout classic_screen(const ClassicArt& art, int width, int height) {
  return classic_screen(width, height, art.screen_height(), art.scale, 1);
}

namespace {

// A page longer than the screen's rows shows the ones round the focus, moved up so the last
// fits; the rows above and below are not drawn (and not pointed at).
void scroll_rows(const ui::Page& page, ClassicLayout& l, float top) {
  const auto fit = static_cast<int>((kScreenH - kRowTop) / 8);
  std::vector<size_t> shown;
  int focus_row = 0;
  for (size_t i = 0; i < page.items.size(); i++) {
    if (l.items[i].w <= 0) continue;
    if (static_cast<int>(i) == page.focus) focus_row = static_cast<int>(shown.size());
    shown.push_back(i);
  }
  const int n = static_cast<int>(shown.size());
  if (n <= fit) return;
  const int first = std::clamp(focus_row - fit / 2, 0, n - fit);
  for (int k = 0; k < n; k++) {
    ui::Rect& r = l.items[shown[static_cast<size_t>(k)]];
    if (k < first || k >= first + fit)
      r = {};
    else
      r.y = top + static_cast<float>((k - first) * 8) * l.scale;
  }
}

}  // namespace

ClassicLayout layout_classic(const ui::Menu& menu, const ClassicArt& art, int width, int height) {
  ClassicLayout l = classic_screen(art, width, height);
  const ui::Page& page = menu.top();
  l.items.assign(page.items.size(), {});
  l.bands.assign(page.items.size(), -1);
  l.pages = art.pages;
  const bool quit = page.id == "quit" || page.id == "newgame";  // a question in its box
  const ClassicQuestion* q = question_of(art.pages, page);
  float row = q != nullptr ? q->y + 8 : quit ? 84 : kRowTop;
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (!drawn(it)) continue;
    l.items[i] = {l.x + 16 * l.scale, l.y + row * l.scale, (kScreenW - 32) * l.scale, 8 * l.scale};
    row += 8;
    // The game's quit question of several lines: its lines in the box, the answers `gap` under.
    if (q != nullptr && it.kind == ui::ItemKind::label && it.text.find('\n') != std::string::npos) {
      l.items[i].h = 8 * static_cast<float>(q->lines) * l.scale;
      row += 8 * static_cast<float>(q->lines - 1) + q->gap;
    }
  }
  if (!quit) scroll_rows(page, l, kRowTop * l.scale + l.y);
  if (art.pages != nullptr && art.pages->label_left != nullptr)
    l.label_left = art.pages->label_left(art, page.id);
  return l;
}

std::vector<std::string> classic_problems(const ui::Menu& menu, const ClassicLayout& layout,
                                          int width, int height) {
  std::vector<std::string> out;
  const ui::Page& page = menu.top();
  const ui::Rect screen{0, 0, static_cast<float>(width), static_cast<float>(height)};
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    const ui::Rect& r = layout.items[i];
    if (r.w <= 0) continue;
    if (r.x < screen.x || r.y < screen.y || r.right() > screen.right() ||
        r.bottom() > screen.bottom())
      out.push_back("page '" + page.id + "', row '" + it.id + "' is off the screen");
    if (layout.strip) continue;
    const ClassicColumns cols = columns_of(layout.pages, page, it);
    const size_t cap = it.kind == ui::ItemKind::label ? 40
                       : cols.line_x > 0              ? cols.line_chars
                                                      : label_chars(layout, cols.label_end);
    size_t widest = 0;  // a label of several lines (the quit joke): its widest
    for (size_t at = 0; at <= it.text.size();) {
      const size_t end = std::min(it.text.find('\n', at), it.text.size());
      widest = std::max(widest, end - at);
      at = end + 1;
    }
    if (widest > cap)
      out.push_back("page '" + page.id + "', row '" + it.id + "': the label \"" + it.text +
                    "\" is wider than its " + std::to_string(cap) + " glyphs; shorten it");
    if (it.kind != ui::ItemKind::text && value_of(it).size() > cols.value_chars)
      out.push_back("page '" + page.id + "', row '" + it.id + "': the value \"" + value_of(it) +
                    "\" is wider than its " + std::to_string(cols.value_chars) +
                    " glyphs; shorten its choice");
  }
  return out;
}

SetupFigureBox setup_figure_box(const ui::Page& page, const ClassicLayout& l,
                                const ClassicArt& art) {
  float below = kRowTop;
  bool colours = false;
  for (size_t i = 0; i < page.items.size() && i < l.items.size(); i++) {
    if (l.items[i].w > 0) below = std::max(below, (l.items[i].bottom() - l.y) / l.scale);
    colours = colours || page.items[i].id == "topcolor";
  }
  const float screen_h = art.screen_height();
  constexpr float kWide = 112, kSwatches = 16;  // 14 swatches of 8 px a row, two rows
  const float top = below + 6, bottom = screen_h - 4 - (colours ? kSwatches + 2 : 0);
  const float x = std::floor((kScreenW - kWide) / 2);
  SetupFigureBox box;
  box.figure = {l.x + x * l.scale, l.y + top * l.scale, kWide * l.scale,
                std::max(0.0f, bottom - top) * l.scale};
  if (colours)
    box.swatches = {l.x + x * l.scale, l.y + (bottom + 2) * l.scale, kWide * l.scale,
                    kSwatches * l.scale};
  return box;
}

void classic_title(const ClassicPen& pen, const ClassicTitle& t) {
  if (pen.art.pages != nullptr && pen.art.pages->title != nullptr)
    pen.art.pages->title(pen, t);
  else
    classic_shell_title(pen, t);
}

void classic_shell_title(const ClassicPen& pen, const ClassicTitle& t) {
  if (t.list) {
    // A look's own title picture made for this list page (`list_<page>`), else the words.
    if (const ui::Image* own = pen.art.find("list_" + std::string(t.page))) {
      pen.picture(own, std::floor((kScreenW - pen.art.width_of(*own)) / 2), 4);
      return;
    }
    pen.big_text(t.words, std::floor((kScreenW - 16 * static_cast<float>(t.words.size())) / 2), 6);
    return;
  }
  if (t.page == "quit" || t.page == "newgame" || t.words.empty())
    return;  // the question in its box
  const std::string s = sentence(t.words);
  pen.text(s, std::floor((kScreenW - 8 * static_cast<float>(s.size())) / 2), 12, true);
}

void draw_classic(ui::DrawList& dl, const ui::Menu& menu, const ClassicArt& art,
                  const ClassicLayout& l, double t, bool live_figure) {
  const ClassicPen pen{dl, art, l};
  dl.rect({0, 0, static_cast<float>(dl.width()), static_cast<float>(dl.height())},
          ui::hex(0x000000, 0.6f));
  const ui::Page& page = menu.top();
  classic_title(pen, {.page = page.id, .words = page.title});
  const auto local_y = [&](const ui::Rect& r) { return (r.y - l.y) / l.scale; };

  const ClassicQuestion* question = question_of(art.pages, page);
  if (question != nullptr) {
    pen.box(question->x, question->y, question->columns, question->lines);  // the game's own box
  } else if (page.id == "quit" || page.id == "newgame") {
    pen.box(56, 68, 24, 5);
  }
  // The setup page's figure in the shirt and pants its rows hold now, in its box under the rows.
  if (page.id == "setup" && art.pages != nullptr && art.pages->setup_still != nullptr &&
      !live_figure) {
    int top = -1, bottom = -1;
    float below = kRowTop;
    for (size_t i = 0; i < page.items.size(); i++) {
      const ui::Item& it = page.items[i];
      if (l.items[i].w > 0) below = std::max(below, local_y(l.items[i]) + 8);
      if (it.id == "topcolor" && !it.disabled) top = it.choice;
      if (it.id == "bottomcolor" && !it.disabled) bottom = it.choice;
    }
    if (top >= 0 && bottom >= 0) art.pages->setup_still(pen, top, bottom, below);
  }
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    const ui::Rect& r = l.items[i];
    if (r.w <= 0) continue;
    const float y = local_y(r);
    const float alpha = it.disabled ? 0.3f : 1.0f;
    if (it.kind == ui::ItemKind::label) {
      if (question != nullptr && it.text.find('\n') != std::string::npos) {
        float line_y = y;  // the question's lines, gold, as written
        for (size_t at = 0; at <= it.text.size();) {
          const size_t end = std::min(it.text.find('\n', at), it.text.size());
          pen.text(it.text.substr(at, end - at), question->x + 8, line_y, true);
          line_y += 8;
          at = end + 1;
        }
        continue;
      }
      // The window's question names folders: their letters stand as they are.
      const std::string s = QuestionPage::owns(page.id) ? it.text : sentence(it.text);
      pen.text(s, std::floor((kScreenW - 8 * static_cast<float>(s.size())) / 2), y, rows_alt(art));
      continue;
    }
    std::string label = sentence(it.text);
    const ClassicColumns cols = columns_of(art.pages, page, it);
    if (cols.line_x > 0) {  // a whole line as its text stands (a save's comment), then its cursor
      label = it.text;
      if (label.size() > cols.line_chars) label.resize(cols.line_chars);
      pen.text(label, cols.line_x, y, rows_alt(art), alpha);
      if (static_cast<int>(i) == page.focus)
        pen.glyph(static_cast<uint8_t>(12 + (static_cast<int>(std::floor(t * 4)) & 1)),
                  cols.cursor_x, y);
      continue;
    }
    if (const size_t most = label_chars(l, cols.label_end); label.size() > most) label.resize(most);
    if (page.id == "quit" || page.id == "newgame") {
      // The answers centred in the box, the cursor before the focused one.
      const float x = std::floor((kScreenW - 8 * static_cast<float>(label.size())) / 2);
      pen.text(label, x, y, true, alpha);
      if (static_cast<int>(i) == page.focus)
        pen.glyph(static_cast<uint8_t>(12 + (static_cast<int>(std::floor(t * 4)) & 1)), x - 16, y);
      continue;
    }
    pen.text(label, cols.label_end - 8 * static_cast<float>(label.size()), y, true, alpha);
    if (it.kind == ui::ItemKind::slider) {
      const double span = it.max - it.min;
      const double f = span > 0 ? std::clamp((it.value - it.min) / span, 0.0, 1.0) : 0;
      pen.glyph(128, cols.value_x, y, alpha);
      for (int c = 0; c < kSliderCells; c++)
        pen.glyph(129, cols.value_x + 8 * static_cast<float>(c + 1), y, alpha);
      pen.glyph(130, cols.value_x + 8 * (kSliderCells + 1), y, alpha);
      pen.glyph(131, cols.value_x + 8 + static_cast<float>(std::lround(f * (kSliderCells - 1) * 8)),
                y, alpha);
    } else {
      std::string v = value_of(it);
      const bool typing = it.kind == ui::ItemKind::text && static_cast<int>(i) == page.focus;
      const size_t room = cols.value_chars - (typing && cols.value_chars > 0 ? 1 : 0);
      if (v.size() > room) v = typing ? v.substr(v.size() - room) : v.substr(0, room);
      pen.text(v, cols.value_x, y, rows_alt(art), alpha);
      if (typing)  // the classic typing cursor after the last letter
        pen.glyph(static_cast<uint8_t>(10 + (static_cast<int>(std::floor(t * 4)) & 1)),
                  cols.value_x + 8 * static_cast<float>(v.size()), y);
    }
    if (static_cast<int>(i) == page.focus)
      pen.glyph(static_cast<uint8_t>(12 + (static_cast<int>(std::floor(t * 4)) & 1)), cols.cursor_x,
                y);
  }
}

}  // namespace shooters_edge::menu
