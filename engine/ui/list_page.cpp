// The page of rows laid out and drawn with the letters a game lends; the look at one row is
// list_page_look.cpp's.
//
// ge:summary The list page: the pen that fits words, columns that leave, the panel beside or under
// ge:keywords ui list-page column-widths fitted-text and-n-more keys-wrap letters-lent fault-list
// ge:skill ui
// ge:test tests/ui_list_page_test.cpp
#include "ui/list_page.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/font.hpp"
#include "ui/list_page_parts.hpp"

namespace ge::ui {
namespace {

constexpr std::string_view kDots = "..";
constexpr std::string_view kBetweenKeys = "   ";
constexpr float kGap = 2.0f, kLeastGap = 1.0f;  // between columns, in figures' widths
constexpr float kLeastName = 4;                 // letters of a cut name, before its dots
constexpr float kLeastRest = 12;                // what the column that rests asks for
constexpr float kListBeside = 46;  // the list's own room before a panel stands beside it
// In a window wider than tall lines are dearer than width: both give way before the panel goes
// under. The panel's least still holds a name, the score and the deaths.
constexpr float kListNarrow = 44, kSideNarrow = 28.5f;
constexpr size_t kRowsKept = 5;      // the list keeps these over a panel under it
constexpr float kFewLines = 14;      // a window with fewer is tight
constexpr float kLeastSearch = 26;   // the search box beside the buttons
constexpr float kLeastPanel = 6.0f;  // lines a panel under the list is worth having for

bool goes_on(std::string_view t, size_t at) {
  return at < t.size() && (static_cast<unsigned char>(t[at]) & 0xC0) == 0x80;
}

}  // namespace

std::string PagePen::shown(std::string_view text) const {
  return letters.shown ? letters.shown(text) : std::string(text);
}

std::string PagePen::fitted(std::string_view text, float width, bool keep_end) const {
  std::string t = shown(text);
  if (letters.width(t) <= width) return t;
  const float room = width - letters.width(kDots);
  if (room <= 0) return {};
  // The most letters that fit, found by halving: a letter more is never narrower.
  size_t fits = 0, no = t.size();
  while (no - fits > 1) {
    const size_t mid = fits + (no - fits) / 2;
    const std::string_view part =
        keep_end ? std::string_view(t).substr(t.size() - mid) : std::string_view(t).substr(0, mid);
    (letters.width(part) <= room ? fits : no) = mid;
  }
  if (keep_end) {
    size_t from = t.size() - fits;
    while (goes_on(t, from)) from++;
    return std::string(kDots) + t.substr(from);
  }
  while (fits > 0 && goes_on(t, fits)) fits--;
  while (fits > 0 && t[fits - 1] == ' ') fits--;
  return t.substr(0, fits).append(kDots);
}

float PagePen::words(Vec2 at, float width, std::string_view text, LetterRole role, Align align,
                     bool keep_end) {
  std::string t = fitted(text, width, keep_end);
  if (t.empty()) return 0;
  const float wide = letters.width(t);
  if (align == Align::right) at.x += width - wide;
  if (align == Align::center) at.x += (width - wide) / 2;
  letters.words(out, at, t, role);
  placed_.push_back({{at.x, at.y, wide, letters.high}, std::move(t)});
  return wide;
}

float PagePen::title(Vec2 at, float width, std::string_view text) {
  std::string t = shown(text);
  while (!t.empty() && letters.title_width(t) > width) {
    do t.pop_back();
    while (!t.empty() && goes_on(shown(text), t.size()));
  }
  if (t.empty()) return 0;
  const float wide = letters.title_width(t);
  letters.name(out, at, t);
  placed_.push_back({{at.x, at.y, wide, letters.title}, std::move(t)});
  return wide;
}

size_t PagePen::lines(const Rect& box, const std::vector<Line>& all) {
  const auto room = static_cast<size_t>(std::max(0.0f, std::floor(box.h / letters.line)));
  if (room == 0) return 0;
  const size_t drawn = all.size() <= room ? all.size() : room - 1;
  float y = box.y;
  for (size_t i = 0; i < drawn; i++, y += letters.line) {
    const Line& l = all[i];
    const float right = std::min(letters.width(shown(l.right)), box.w * 0.6f);
    if (right > 0) words({box.x + box.w - right, y}, right, l.right, l.role, Align::right);
    words({box.x, y}, box.w - right - (right > 0 ? em : 0), l.left, l.role);
  }
  if (drawn < all.size())
    words({box.x, y}, box.w, "and " + std::to_string(all.size() - drawn) + " more",
          LetterRole::faded);
  return drawn;
}

std::vector<std::string> PagePen::faults() const {
  std::vector<std::string> all;
  constexpr float kSlack = 0.5f;
  for (size_t i = 0; i < placed_.size(); i++) {
    const Rect& a = placed_[i].at;
    if (a.x < frame.x - kSlack || a.y < frame.y - kSlack || a.right() > frame.right() + kSlack ||
        a.bottom() > frame.bottom() + kSlack)
      all.push_back("\"" + placed_[i].text + "\" is outside the window");
    for (size_t k = i + 1; k < placed_.size(); k++) {
      const Rect both = intersect(a, placed_[k].at);
      if (both.w > kSlack && both.h > kSlack)
        all.push_back("\"" + placed_[k].text + "\" is over \"" + placed_[i].text + "\"");
    }
  }
  return all;
}

float page_margin(const PagePen& pen) {
  const float across = std::min(pen.frame.w, pen.frame.h) * 0.045f;
  return std::max(pen.letters.high * 0.5f, across);
}

namespace {
// One line of keys: each in its own ink, what it does faded after it.
void key_line(PagePen& pen, const Rect& line, const std::vector<std::string_view>& keys) {
  float x = line.x;
  for (const std::string_view key : keys) {
    const size_t gap = std::min(key.find(' '), key.size());
    const std::string_view name = key.substr(0, gap);
    if (x > line.x) x += pen.letters.width(kBetweenKeys);
    x += pen.words({x, line.y}, line.right() - x, name, LetterRole::key);
    if (gap == key.size()) continue;
    x += pen.letters.width(" ");
    x += pen.words({x, line.y}, line.right() - x, key.substr(gap + 1), LetterRole::faded);
  }
}

float key_width(const PagePen& pen, std::string_view key) {
  const size_t gap = std::min(key.find(' '), key.size());
  const float name = pen.letters.width(pen.shown(key.substr(0, gap)));
  if (gap == key.size()) return name;
  return name + pen.letters.width(" ") + pen.letters.width(pen.shown(key.substr(gap + 1)));
}
}  // namespace

Rect draw_page_keys(PagePen& pen, const Rect& box, const std::vector<std::string>& keys) {
  const PageLetters& l = pen.letters;
  Rect in = box;
  const float corners = l.corner_left + l.corner_right;
  const bool above = corners > box.w * 0.5f;
  if (above) {
    in.h -= l.corner_high;
  } else {
    in.x += l.corner_left;
    in.w -= corners;
  }
  std::vector<std::vector<std::string_view>> rows;
  float used = 0;
  for (const std::string& key : keys) {
    if (key.empty()) continue;
    const float wide = key_width(pen, key), more = l.width(kBetweenKeys) + wide;
    if (rows.empty() || used + more > in.w) {
      rows.emplace_back();
      used = wide;
    } else {
      used += more;
    }
    rows.back().push_back(key);
  }
  float y = in.bottom() - l.high - l.line * static_cast<float>(rows.size());
  for (size_t i = 0; i < rows.size(); i++)
    key_line(pen, {in.x, y + l.line * static_cast<float>(i + 1), in.w, l.high}, rows[i]);
  if (!rows.empty()) y -= l.line * 0.3f;
  if (!above && corners > 0) y = std::min(y, box.bottom() - l.corner_high - l.high);
  return {in.x, y, in.w, l.high};
}

namespace {
// Two names with `between`: the shorter stays whole while the longer keeps a few letters.
std::string both(const PagePen& pen, const std::string& text, const std::string& between,
                 float width) {
  const size_t mid = text.find(between);
  if (mid == std::string::npos || pen.letters.width(pen.shown(text)) <= width) return text;
  const std::string a = text.substr(0, mid), b = text.substr(mid + between.size());
  const float room = width - pen.letters.width(between), wa = pen.letters.width(pen.shown(a)),
              wb = pen.letters.width(pen.shown(b));
  const float least = kLeastName * pen.em + pen.letters.width(kDots);
  const bool one = std::min(wa, wb) <= std::max(room / 2, room - least);
  const float for_a = !one ? room / 2 : wa <= wb ? wa : room - wb;
  return pen.fitted(a, for_a) + between + pen.fitted(b, room - for_a);
}
}  // namespace

PageTable::PageTable(const PagePen& pen, const std::vector<PageColumn>& columns,
                     const std::vector<PageRow>& rows, float width) {
  float gap = pen.em * kGap;
  for (size_t c = 0; c < columns.size(); c++) {
    float w = pen.letters.width(pen.shown(pen.told(columns[c].head)));
    for (const PageRow& r : rows)
      if (c < r.cells.size()) w = std::max(w, pen.letters.width(pen.shown(r.cells[c])));
    if (columns[c].most > 0 && !columns[c].rests) w = std::min(w, columns[c].most * pen.em);
    slots_.push_back({c, 0, w});
  }
  const auto rest = [&](const Slot& s) { return columns[s.column].rests; };
  const auto asked = [&] {
    float all = -gap;
    for (const Slot& s : slots_)
      all += gap + (rest(s) ? std::min(s.wide, kLeastRest * pen.em) : s.wide);
    return all;
  };
  while (slots_.size() > 1 && asked() > width) {
    size_t leaves = slots_.size();
    for (size_t i = 0; i < slots_.size(); i++)
      if (!rest(slots_[i]) && (leaves == slots_.size() || columns[slots_[i].column].goes >=
                                                              columns[slots_[leaves].column].goes))
        leaves = i;
    if (leaves == slots_.size()) break;
    no_room_.push_back(columns[slots_[leaves].column].id);
    slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(leaves));
  }
  // The columns move closer before the one that rests is cut.
  if (slots_.size() > 1) {
    float words = 0;
    for (const Slot& s : slots_) words += s.wide;
    gap = std::clamp((width - words) / static_cast<float>(slots_.size() - 1), pen.em * kLeastGap,
                     gap);
  }
  // What is left goes to the column that rests, or stays after the last.
  float others = -gap;
  for (const Slot& s : slots_) others += gap + (rest(s) ? 0 : s.wide);
  float x = 0;
  for (Slot& s : slots_) {
    if (rest(s) || slots_.size() == 1) s.wide = std::max(0.0f, width - (rest(s) ? others : 0));
    s.x = x;
    x += s.wide + gap;
  }
}

void PageTable::draw(PagePen& pen, const std::vector<PageColumn>& columns, Vec2 at,
                     const PageRow& row, LetterRole role) const {
  if (!row.whole.empty()) {
    pen.words(at, width(), row.whole, role);
    return;
  }
  for (const Slot& s : slots_) {
    if (s.column >= row.cells.size()) continue;
    const PageColumn& c = columns[s.column];
    const std::string& cell = row.cells[s.column];
    pen.words({at.x + s.x, at.y}, s.wide, c.pair.empty() ? cell : both(pen, cell, c.pair, s.wide),
              role, c.right ? Align::right : Align::left);
    if (!c.rests || row.aside.empty()) continue;
    const float used = pen.letters.width(pen.shown(cell)) + pen.em * kGap;
    if (used + pen.letters.width(pen.shown(row.aside)) <= s.wide)
      pen.words({at.x + s.x + used, at.y}, s.wide - used, row.aside,
                role == LetterRole::value ? LetterRole::faded : role, Align::right);
  }
}

void PageTable::draw_heads(PagePen& pen, const std::vector<PageColumn>& columns, Vec2 at) const {
  for (const Slot& s : slots_)
    pen.words({at.x + s.x, at.y}, s.wide, pen.told(columns[s.column].head), LetterRole::plain,
              columns[s.column].right ? Align::right : Align::left);
}

void draw_page_rule(PagePen& pen, const Rect& line) {
  if (pen.letters.rule)
    pen.letters.rule(pen.out, line);
  else
    pen.out.rect(line, {1, 1, 1, 0.3f});
}

LetterRole row_role(const PageRow& row, bool picked) {
  return picked || row.lit ? LetterRole::lit : row.faded ? LetterRole::faded : LetterRole::value;
}

namespace {
constexpr float kHeadsHigh = 1.2f;  // lines
}

size_t PagePen::table_fits(const Rect& box, bool heads) const {
  const float high = box.h - (heads ? kHeadsHigh * letters.line : 0);
  return static_cast<size_t>(std::max(0.0f, std::floor(high / letters.line + 0.01f)));
}

std::vector<Rect> PagePen::table(const Rect& box, const std::vector<PageColumn>& columns,
                                 const std::vector<PageRow>& rows, size_t first, size_t picked,
                                 bool heads) {
  std::vector<Rect> at;
  const float pad = em * 0.6f, line = letters.line;
  const PageTable table(*this, columns, rows, box.w - 2 * pad);
  float y = box.y;
  if (heads && box.h >= line) {
    table.draw_heads(*this, columns, {box.x + pad, y});
    y += kHeadsHigh * line;
  }
  const size_t end = std::min(rows.size(), first + table_fits(box, heads));
  for (size_t i = first; i < end; i++, y += line) {
    at.push_back({box.x, y, box.w, line});
    if (i == picked) letters.mark(out, at.back());
    table.draw(*this, columns, {box.x + pad, y + (line - letters.high) / 2}, rows[i],
               row_role(rows[i], i == picked));
    if (rows[i].rule && i + 1 < end)
      draw_page_rule(*this, {box.x + pad, at.back().bottom() - 0.5f, box.w - 2 * pad, 1});
  }
  return at;
}

namespace {

void put_field(PagePen& pen, const Rect& box, bool on) {
  if (pen.letters.field)
    pen.letters.field(pen.out, box, on);
  else
    pen.out.rect(box, {0, 0, 0, on ? 0.6f : 0.4f});
}

void put_search(PagePen& pen, const Rect& box, const ListPage& page) {
  put_field(pen, box, page.typing);
  const float pad = pen.em * 0.6f, y = box.y + (box.h - pen.letters.high) / 2;
  const float room = box.w - 2 * pad - pen.em;
  const bool none = page.typed.empty();
  const float used = none && page.typing
                         ? 0
                         : pen.words({box.x + pad, y}, room, none ? page.hint : page.typed,
                                     none ? LetterRole::faded : LetterRole::value, Align::left,
                                     page.typing && !none);
  if (page.typing && page.caret)
    pen.out.rect(
        {box.x + pad + used + pen.em * 0.12f, y, std::max(1.0f, pen.em * 0.14f), pen.letters.high},
        {1, 1, 1, 0.9f});
}

// The buttons beside a search box cut short for them, or in lines under it. The y under both.
float put_buttons(PagePen& pen, const ListPage& page, PageBoxes& boxes, bool tight) {
  const Rect all = boxes.search;
  float y = all.bottom();
  if (page.buttons.empty()) return y;
  const float pad = pen.em, gap = pen.em * 0.6f;
  std::vector<float> wide;
  float together = 0;
  for (const PageButton& b : page.buttons) {
    wide.push_back(std::min(all.w, pen.letters.width(pen.shown(b.words)) + 2 * pad));
    together += wide.back() + gap;
  }
  const bool beside = page.search && all.w - together >= kLeastSearch * pen.em;
  if (!beside && tight) return y;
  if (beside) boxes.search.w -= together;
  float x = beside ? boxes.search.right() + gap : all.x;
  float at = beside ? all.y : page.search ? y + pen.letters.line * 0.3f : all.y;
  for (size_t i = 0; i < wide.size(); i++) {
    if (x > all.x && x + wide[i] > all.right() + 0.5f) {
      x = all.x;
      at += all.h + pen.letters.line * 0.3f;
    }
    const Rect box{x, at, wide[i], all.h};
    boxes.buttons.push_back(box);
    if (page.buttons[i].on)
      pen.letters.mark(pen.out, box);
    else
      put_field(pen, box, false);
    pen.words({x + pad, at + (box.h - pen.letters.high) / 2}, box.w - 2 * pad + 0.5f,
              page.buttons[i].words, page.buttons[i].on ? LetterRole::lit : LetterRole::plain);
    x += wide[i] + gap;
  }
  return at + all.h;
}

// Where the rows and the panel stand under the heads.
struct Areas {
  Rect list, side;
};
Areas areas(const PagePen& pen, const ListPage& page, const Rect& all) {
  const float line = pen.letters.line;
  float gap = pen.em * 2.5f;
  if (!page.side) return {all, {}};
  const float wide = page.side_wide * pen.em;
  const float narrow = std::min(wide, kSideNarrow * pen.em);
  const bool roomy = all.w >= wide + gap + kListBeside * pen.em;
  if (!roomy) gap = pen.em * 1.5f;
  if (roomy || (pen.frame.w > pen.frame.h && all.w >= narrow + gap + kListNarrow * pen.em)) {
    // On a very wide window the panel grows with it, to twice what it asked for.
    const float side = roomy ? std::clamp(all.w * 0.36f, wide, 2 * wide)
                             : std::clamp(all.w - gap - kListBeside * pen.em, narrow, wide);
    return {{all.x, all.y, all.w - side - gap, all.h},
            {all.right() - side, all.y - line * 1.2f, side, all.h + line * 1.2f}};
  }
  const float rows = std::floor(all.h / line),
              least = static_cast<float>(kRowsKept) + kLeastPanel + 1;
  if (rows < least && !page.side_needed) return {all, {}};
  const float kept = rows < least ? std::clamp(rows - 4, 1.0f, 2.0f) : std::floor(rows * 0.52f);
  const float top = all.y + (kept + 0.8f) * line;
  return {{all.x, all.y, all.w, kept * line}, {all.x, top, all.w, all.bottom() - top}};
}

size_t first_of(const ListPage& page, size_t fits) {
  const size_t last = page.rows > fits ? page.rows - fits : 0;
  if (page.first) return std::min(page.first(fits), last);
  return std::min(page.picked > fits / 2 ? page.picked - fits / 2 : 0, last);
}

// As many of the keys as one line holds, the last one, the way back, always among them.
std::vector<std::string> one_line(const PagePen& pen, const std::vector<std::string>& keys,
                                  float width) {
  if (keys.empty()) return {};
  const float gap = pen.letters.width(kBetweenKeys);
  float used = key_width(pen, keys.back());
  size_t many = 0;
  while (many + 1 < keys.size() && used + gap + key_width(pen, keys[many]) <= width)
    used += gap + key_width(pen, keys[many++]);
  std::vector<std::string> out(keys.begin(), keys.begin() + static_cast<std::ptrdiff_t>(many));
  out.push_back(keys.back());
  return out;
}

}  // namespace

PageBoxes draw_list_page(DrawList& out, const PageLetters& letters, const ListPage& page) {
  PagePen pen(out, letters, page.frame);
  PageBoxes boxes;
  const float m = page_margin(pen), line = letters.line;
  const Rect in{page.frame.x + m, page.frame.y + m, page.frame.w - 2 * m, page.frame.h - 2 * m};
  // A window of few lines keeps them for the rows: one line of keys, and the news in their place.
  const bool tight = in.h < line * kFewLines;
  const bool told = !page.news.empty();
  const float across = in.w - letters.corner_left - letters.corner_right;
  const Rect news =
      draw_page_keys(pen, in,
                     !tight ? page.keys
                     : told ? std::vector<std::string>{}
                            : one_line(pen, page.keys, across > in.w * 0.5f ? across : in.w));
  const float end = (tight && !told ? news.y + 1.3f * line : news.y) - line * 0.4f;

  // How the list stands goes beside the title where one line fits there, else under it.
  float y = in.y;
  const float used = pen.title({in.x, y}, in.w, pen.told(page.title));
  y += letters.title;
  const bool one = page.standing.size() == 1 &&
                   letters.width(pen.shown(page.standing[0])) <= in.w - used - 3 * pen.em;
  if (one)
    pen.words({in.x + used + 3 * pen.em, y - letters.high}, in.w - used - 3 * pen.em,
              page.standing[0], LetterRole::faded, Align::right);
  y += line * (tight ? 0.2f : 0.5f);
  for (const std::string& s : page.standing) {
    if (one || tight) break;
    pen.words({in.x, y}, in.w, s, LetterRole::faded);
    y += line;
  }
  boxes.search = {in.x, y, in.w, letters.high + line * 0.6f};
  const float under = put_buttons(pen, page, boxes, tight);
  if (page.search) put_search(pen, boxes.search, page);
  if (page.search || !boxes.buttons.empty()) y = under + line * 0.5f;
  if (!page.search) boxes.search = {};
  const float rows_from = y + line * 1.2f;
  const Areas at = areas(pen, page, {in.x, rows_from, in.w, std::max(0.0f, end - rows_from)});

  const auto fits = static_cast<size_t>(std::max(1.0f, std::floor(at.list.h / line)));
  boxes.first = first_of(page, fits);
  std::string part;
  if (page.rows > fits && !(tight && !told))
    part = std::to_string(boxes.first + 1) + "-" +
           std::to_string(std::min(page.rows, boxes.first + fits)) + " of " +
           std::to_string(page.rows);
  const float part_w = part.empty() ? 0 : letters.width(pen.shown(part)) + 2 * pen.em;
  if (!tight || told) {
    pen.words({news.x, news.y}, news.w - part_w, page.news, LetterRole::lit);
    pen.words({news.x, news.y}, news.w, part, LetterRole::faded, Align::right);
  }
  std::vector<PageRow> rows;
  for (size_t i = boxes.first; i < std::min(page.rows, boxes.first + fits); i++)
    rows.push_back(page.row(i));
  const float pad = pen.em * 0.6f;
  const PageTable table(pen, page.columns, rows, at.list.w - 2 * pad);
  boxes.no_room = table.no_room();
  if (page.rows > 0) table.draw_heads(pen, page.columns, {in.x + pad, y});
  for (const PageTable::Slot& s : table.slots())
    boxes.heads.push_back({page.columns[s.column].id, {in.x + pad + s.x, y, s.wide, line}});

  for (size_t i = 0; i < rows.size(); i++) {
    const Rect row{at.list.x, at.list.y + line * static_cast<float>(i), at.list.w, line};
    boxes.rows.push_back(row);
    const bool on = boxes.first + i == page.picked;
    if (on) letters.mark(out, row);
    table.draw(pen, page.columns, {row.x + pad, row.y + (line - letters.high) / 2}, rows[i],
               row_role(rows[i], on));
    if (rows[i].tied && i + 1 < rows.size())
      draw_page_rule(pen, {row.x, row.y + line * 0.5f, std::max(1.0f, pen.em * 0.2f), line});
    if (rows[i].rule && i + 1 < rows.size())
      draw_page_rule(pen, {row.x + pad, row.bottom() - 0.5f, row.w - 2 * pad, 1});
  }
  if (page.rows == 0)
    for (size_t i = 0; i < page.nothing.size() && i < fits; i++)
      pen.words({at.list.x + pad, at.list.y + line * (static_cast<float>(i) + 0.5f)},
                at.list.w - 2 * pad, page.nothing[i],
                i == 0 ? LetterRole::value : LetterRole::faded);
  if (page.side && at.side.h >= line) {
    boxes.side = at.side;
    page.side(pen, at.side);
  }
  if (page.check) boxes.faults = pen.faults();
  return boxes;
}

std::vector<ColumnChoice> read_column_choice(std::string_view setting,
                                             const std::vector<PageColumn>& all) {
  std::vector<ColumnChoice> out;
  const auto known = [&](std::string_view id) {
    return std::any_of(all.begin(), all.end(), [&](const PageColumn& c) { return c.id == id; }) &&
           std::none_of(out.begin(), out.end(), [&](const ColumnChoice& c) { return c.id == id; });
  };
  while (!setting.empty()) {
    const size_t end = std::min(setting.find(' '), setting.size());
    if (const std::string_view id = setting.substr(0, end); known(id))
      out.push_back({std::string(id), true});
    setting.remove_prefix(std::min(end + 1, setting.size()));
  }
  const bool none = out.empty();  // nothing in it that is a column: every one, as the page has them
  for (const PageColumn& c : all)
    if (known(c.id)) out.push_back({c.id, none});
  return out;
}

std::string write_column_choice(const std::vector<ColumnChoice>& choice) {
  std::string all;
  for (const ColumnChoice& c : choice)
    if (c.shown) all.append(all.empty() ? "" : " ").append(c.id);
  return all;
}

std::vector<PageColumn> chosen_columns(const std::vector<ColumnChoice>& choice,
                                       const std::vector<PageColumn>& all) {
  std::vector<PageColumn> out;
  for (const ColumnChoice& c : choice)
    for (const PageColumn& column : all)
      if (c.shown && column.id == c.id) out.push_back(column);
  return out;
}

std::vector<PagePen::Line> column_choice_lines(const std::vector<ColumnChoice>& choice,
                                               const std::vector<PageColumn>& all,
                                               const std::vector<std::string>& no_room,
                                               size_t picked) {
  std::vector<PagePen::Line> lines;
  for (size_t i = 0; i < choice.size(); i++) {
    const auto column = std::find_if(all.begin(), all.end(),
                                     [&](const PageColumn& c) { return c.id == choice[i].id; });
    const bool left = std::find(no_room.begin(), no_room.end(), choice[i].id) != no_room.end();
    lines.push_back({column == all.end() ? choice[i].id : column->head,
                     !choice[i].shown ? "HIDDEN"
                     : left           ? "NO ROOM"
                                      : "",
                     i == picked       ? LetterRole::lit
                     : choice[i].shown ? LetterRole::value
                                       : LetterRole::faded});
  }
  return lines;
}

PageLetters style_letters(const MenuStyle& style, float unit) {
  const Font* plain = style.small_font ? style.small_font : &ui_font(Weight::medium);
  const Font* bold = style.title_font ? style.title_font : &ui_font(Weight::semibold);
  const float size = std::max(unit, 0.6f) * style.small_size;
  const float big = std::max(unit, 0.6f) * style.title_size;
  const MenuStyle* s = &style;
  PageLetters l;
  l.high = size;
  l.line = size * 1.7f;
  l.title = big;
  l.width = [=](std::string_view t) { return plain->advance(t, size); };
  l.title_width = [=](std::string_view t) { return bold->advance(t, big); };
  l.words = [=](DrawList& out, Vec2 at, std::string_view t, LetterRole role) {
    const Color ink = role == LetterRole::lit     ? s->text_focus
                      : role == LetterRole::value ? s->text
                      : role == LetterRole::key   ? hex(0xffffff)
                                                  : s->text_dim;
    out.text(*plain, size, at.x, at.y + size * 0.82f, t, ink);
  };
  l.name = [=](DrawList& out, Vec2 at, std::string_view t) {
    out.text(*bold, big, at.x, at.y + big * 0.82f, t, s->text);
  };
  l.mark = [=](DrawList& out, const Rect& r) { out.rect(r, s->accent, s->radius * unit); };
  l.field = [=](DrawList& out, const Rect& r, bool on) {
    Box b;
    b.rect = r;
    b.radius = s->radius * unit;
    b.fill = solid(s->slab);
    b.border = on ? std::max(1.0f, 2 * unit) : 1;
    b.border_color = on ? s->accent_hi : s->slab_border;
    out.box(b);
  };
  l.rule = [=](DrawList& out, const Rect& r) { out.rect(r, s->track); };
  return l;
}

}  // namespace ge::ui
