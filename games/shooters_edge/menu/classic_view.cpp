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

#include "shooters_edge/menu/page_room.hpp"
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
ClassicColumns columns_of(const ClassicLayout& l, const ui::Page& page, const ui::Item& it) {
  if (l.pages != nullptr && l.pages->columns != nullptr) {
    const ClassicColumns own = l.pages->columns(page.id, it);
    if (own.line_x > 0 || own.value_x != ClassicColumns{}.value_x) return own;
  }
  // A page whose choices stand in columns of their own has all its rows there on the modern menu.
  if (l.modern && l.pages != nullptr && l.pages->columns != nullptr) {
    const ClassicColumns own = l.pages->columns(page.id, {.kind = ui::ItemKind::choice});
    if (own.value_x != ClassicColumns{}.value_x) return own;
  }
  // The modern menu's names are longer, its sliders shorter with their number beside them.
  if (l.modern) return {.label_end = 200, .cursor_x = 204, .value_x = 216, .value_chars = 14};
  return {};
}

// The glyphs a row's label holds on a layout: right-aligned to `end`, clear of the plaque.
size_t label_chars(const ClassicLayout& l, float end = kLabelEnd) {
  if (l.label_left <= 0) return kLabelChars;
  const auto room = static_cast<size_t>(std::max(0.0f, (end - l.label_left) / 8));
  return std::min(kLabelChars, room);
}
constexpr int kSliderCells = 10, kModernCells = 6;
constexpr float kModernFoot = 178;  // the modern menu's rows end here, the hint's lines under them
// The glyphs the modern menu's value has beside it: a slider's number stands right of its bar.
size_t modern_room(const ui::Item& it) {
  return it.kind == ui::ItemKind::text                     ? 64
         : it.kind == ui::ItemKind::slider && !it.disabled ? 4
                                                           : 14;
}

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

bool heading_row(const ui::Item& it) {
  return it.kind == ui::ItemKind::label && it.id.starts_with("head_");
}

std::string modern_value(const ui::Item& it) { return ui::item_value(it, "On", "Off"); }

std::vector<std::string> hint_lines(const ui::Page& page, size_t chars) {
  std::vector<std::string> out;
  if (page.focus < 0 || static_cast<size_t>(page.focus) >= page.items.size()) return out;
  std::string_view left = page.items[static_cast<size_t>(page.focus)].hint;
  while (!left.empty() && out.size() < 2) {
    size_t take = left.size();
    if (take > chars) {
      take = left.rfind(' ', chars);
      if (take == std::string_view::npos || take == 0) take = chars;
    }
    out.emplace_back(left.substr(0, take));
    left.remove_prefix(std::min(left.size(), take + (take < left.size() && left[take] == ' ')));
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

// A page that is a question in its box.
bool boxed(std::string_view page) {
  return page == "quit" || page == "newgame" || page == kQuestionBox;
}

// A window's question in the quit question's box (question_page.hpp): as wide and as tall as its
// lines need, never smaller than a quit joke's, about the middle of the screen.
ClassicQuestion box_of(const ui::Page& page) {
  size_t widest = 24;
  int lines = 0;
  for (const ui::Item& it : page.items) {
    if (it.kind != ui::ItemKind::label || it.id == "gap") continue;
    widest = std::max(widest, it.text.size());
    lines++;
  }
  ClassicQuestion q{.columns = static_cast<int>((widest + 1) / 2 * 2), .lines = lines, .gap = 16};
  q.x = std::floor((kScreenW - 8 * static_cast<float>(q.columns + 2)) / 2);
  q.y = std::max(8.0f, 76 - 4 * static_cast<float>(lines - 4));
  return q;
}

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

ClassicLayout classic_page_screen(const ClassicArt& art, int width, int height, float needs) {
  const float tall = art.screen_height(), share = art.size.clamped();
  const float full = classic_screen(width, height, tall, 0, 1).scale;
  const float want =
      art.scale > 0 || share >= 1 ? art.scale : std::max(1.0f, std::round(full * share));
  ClassicLayout l = classic_screen(width, height, tall, want, 1);
  ui::MenuSize size = art.size;
  size.fill = size.fill && art.modern;  // the game's own pages have their own places
  // A smaller menu has the whole window, the edges a size in whole steps leaves over too.
  const float fits =
      std::min(static_cast<float>(width) / kScreenW, static_cast<float>(height) / tall);
  const PageRoom room = page_room(height, share < 1 ? std::max(full, fits) : full, l.scale,
                                  kScreenW, tall, std::ceil(std::max(needs, 0.0f)), size);
  l.more_down = std::floor(room.down + 0.01f);
  l.more_across = std::floor(room.across);
  l.y -= std::floor(room.lift + 0.01f) * l.scale;
  return l;
}

ClassicLayout classic_screen(const ClassicArt& art, int width, int height) {
  return classic_page_screen(art, width, height, 0);
}

namespace {

// A page longer than the screen's rows shows the ones round the focus, moved up so the first of
// them stands at the top; the rows above and below are not drawn (and not pointed at).
void scroll_rows(const ui::Page& page, ClassicLayout& l, float bottom) {
  std::vector<size_t> shown;
  size_t focus = 0;
  for (size_t i = 0; i < page.items.size(); i++) {
    if (l.items[i].w <= 0) continue;
    if (static_cast<int>(i) == page.focus) focus = shown.size();
    shown.push_back(i);
  }
  const auto box = [&](size_t k) -> ui::Rect& { return l.items[shown[k]]; };
  const float room = (bottom - kRowTop) * l.scale;
  if (shown.empty() || box(shown.size() - 1).bottom() - box(0).y <= room) return;
  // The rows round the focus: as many over it as fill half the room, the last row at the foot.
  size_t first = focus;
  while (first > 0 && box(focus).y - box(first - 1).y <= std::floor(room / 2)) first--;
  while (first > 0 && box(shown.size() - 1).bottom() - box(first - 1).y <= room) first--;
  const float top = box(first).y, up = top - (l.y + kRowTop * l.scale);
  for (size_t k = 0; k < shown.size(); k++) {
    ui::Rect& r = box(k);
    if (k < first || r.bottom() - top > room)
      r = {};
    else
      r.y -= up;
  }
}

}  // namespace

ClassicLayout layout_classic(const ui::Menu& menu, const ClassicArt& art, int width, int height) {
  const ui::Page& page = menu.top();
  const bool asks = boxed(page.id);
  const auto apart = [&art](const ui::Item& it, float row) {  // a heading stands apart
    return art.modern && heading_row(it) && row > kRowTop ? 4.0f : 0.0f;
  };
  float foot = kRowTop;  // where the rows end, all of them drawn
  if (!asks)
    for (size_t i = 0; i < page.items.size(); i++)
      if (drawn(page.items[i]) && menu.shown(page, i)) foot += 8 + apart(page.items[i], foot);
  ClassicLayout l = classic_page_screen(art, width, height, asks ? 0 : foot - kModernFoot);
  l.items.assign(page.items.size(), {});
  l.bands.assign(page.items.size(), -1);
  l.pages = art.pages;
  l.modern = art.modern;
  const bool quit = asks;  // a question in its box
  const ClassicQuestion* q = question_of(art.pages, page);
  const bool window_asks = page.id == kQuestionBox;
  const ClassicQuestion box = window_asks ? box_of(page) : ClassicQuestion{};
  float row = window_asks ? box.y + 8 : q != nullptr ? q->y + 8 : quit ? 84 : kRowTop;
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (!drawn(it) || !menu.shown(page, i)) continue;
    if (window_asks && it.id == "gap") {  // the answers stand under the box
      row += box.gap;
      continue;
    }
    if (!asks) row += apart(it, row);
    l.items[i] = {l.x + 16 * l.scale, l.y + row * l.scale, (kScreenW - 32) * l.scale, 8 * l.scale};
    row += 8;
    // The game's quit question of several lines: its lines in the box, the answers `gap` under.
    if (q != nullptr && it.kind == ui::ItemKind::label && it.text.find('\n') != std::string::npos) {
      l.items[i].h = 8 * static_cast<float>(q->lines) * l.scale;
      row += 8 * static_cast<float>(q->lines - 1) + q->gap;
    }
  }
  if (!quit) scroll_rows(page, l, l.modern ? kModernFoot + l.more_down : kScreenH);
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
    const ClassicColumns cols = columns_of(layout, page, it);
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
    if (layout.modern ? modern_value(it).size() > modern_room(it)
                      : it.kind != ui::ItemKind::text && value_of(it).size() > cols.value_chars)
      out.push_back("page '" + page.id + "', row '" + it.id + "': the value \"" +
                    (layout.modern ? modern_value(it) : value_of(it)) + "\" is wider than its " +
                    std::to_string(cols.value_chars) + " glyphs; shorten its choice");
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
  // The modern menu's rows and hint fill the page: the figure stands right of the values, where
  // the window is wide enough.
  constexpr float kBeside = 284, kLeast = 72;
  if (const float room = kScreenW + l.x / l.scale - kBeside; l.modern && room >= kLeast) {
    const float w = std::min(kWide, room - 4),
                foot = kModernFoot + l.more_down - (colours ? kSwatches + 2 : 0);
    box.figure = {l.x + kBeside * l.scale, l.y + kRowTop * l.scale, w * l.scale,
                  (foot - kRowTop) * l.scale};
    if (colours)
      box.swatches = {box.figure.x, l.y + (foot + 2) * l.scale, w * l.scale, kSwatches * l.scale};
    return box;
  }
  box.figure = {l.x + x * l.scale, l.y + top * l.scale, kWide * l.scale,
                std::max(0.0f, bottom - top) * l.scale};
  if (colours)
    box.swatches = {l.x + x * l.scale, l.y + (bottom + 2) * l.scale, kWide * l.scale,
                    kSwatches * l.scale};
  return box;
}

void classic_title(const ClassicPen& pen, const ClassicTitle& t) {
  if (t.page == kQuestionBox) return;  // the box alone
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
  if (boxed(t.page) || t.words.empty()) return;  // the question in its box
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
  } else if (page.id == kQuestionBox) {
    const ClassicQuestion box = box_of(page);
    pen.box(box.x, box.y, box.columns, box.lines);
  } else if (boxed(page.id)) {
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
      if (page.id == kQuestionBox) {  // as a quit joke's lines, gold
        pen.text(it.text, std::floor((kScreenW - 8 * static_cast<float>(it.text.size())) / 2), y,
                 true);
        continue;
      }
      // The window's question names folders: their letters stand as they are.
      const std::string s = QuestionPage::owns(page.id) ? it.text : sentence(it.text);
      if (l.modern) {  // a heading over the names' column, in the other letters
        const float end = columns_of(l, page, it).label_end;
        const float x = heading_row(it)
                            ? end - 8 * static_cast<float>(it.text.size())
                            : std::floor((kScreenW - 8 * static_cast<float>(s.size())) / 2);
        pen.text(it.text, x, y, false);
        continue;
      }
      pen.text(s, std::floor((kScreenW - 8 * static_cast<float>(s.size())) / 2), y, rows_alt(art));
      continue;
    }
    std::string label = l.modern ? it.text : sentence(it.text);
    const ClassicColumns cols = columns_of(l, page, it);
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
    if (boxed(page.id)) {
      // The answers centred in the box, the cursor before the focused one.
      const float x = std::floor((kScreenW - 8 * static_cast<float>(label.size())) / 2);
      pen.text(label, x, y, true, alpha);
      if (static_cast<int>(i) == page.focus)
        pen.glyph(static_cast<uint8_t>(12 + (static_cast<int>(std::floor(t * 4)) & 1)), x - 16, y);
      continue;
    }
    pen.text(label, cols.label_end - 8 * static_cast<float>(label.size()), y, true, alpha);
    if (it.kind == ui::ItemKind::slider && !(l.modern && it.disabled)) {
      const int cells = l.modern ? kModernCells : kSliderCells;
      const double span = it.max - it.min;
      const double f = span > 0 ? std::clamp((it.value - it.min) / span, 0.0, 1.0) : 0;
      pen.glyph(128, cols.value_x, y, alpha);
      for (int c = 0; c < cells; c++)
        pen.glyph(129, cols.value_x + 8 * static_cast<float>(c + 1), y, alpha);
      pen.glyph(130, cols.value_x + 8 * static_cast<float>(cells + 1), y, alpha);
      pen.glyph(131, cols.value_x + 8 + static_cast<float>(std::lround(f * (cells - 1) * 8)), y,
                alpha);
      if (l.modern)
        pen.text(modern_value(it), cols.value_x + 8 * static_cast<float>(cells + 2), y,
                 rows_alt(art), alpha);
    } else {
      std::string v = l.modern ? modern_value(it) : value_of(it);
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
  if (!l.modern || boxed(page.id)) return;
  // The line about the focused row, on the screen's foot.
  float y = kModernFoot + l.more_down + 3;
  for (const std::string& line : hint_lines(page, line_chars(l))) {
    pen.text(line, std::floor((kScreenW - 8 * static_cast<float>(line.size())) / 2), y, false);
    y += 9;
  }
}

}  // namespace shooters_edge::menu
