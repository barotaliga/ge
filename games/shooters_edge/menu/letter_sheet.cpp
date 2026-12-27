// The sheet every whole-window list page writes on (letter_sheet.hpp).
//
// ge:summary Words cut to letter cells, the foot over its keys, the columns panel of a list page
// ge:keywords menu full-screen letters sheet cells foot keys pack cut columns-panel
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/letter_sheet.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::menu {

namespace ui = ge::ui;

std::string cut_text(std::string s, size_t n) {
  if (s.size() <= n) return s;
  s.resize(n);
  if (n > 4) s[n - 1] = s[n - 2] = '.';
  return s;
}

std::string cut_front(std::string s, size_t n) {
  if (s.size() <= n) return s;
  s.erase(0, s.size() - n);
  if (n > 4) s[0] = s[1] = '.';
  return s;
}

std::string pad_left(const std::string& s, size_t n) {
  return s.size() >= n ? s : std::string(n - s.size(), ' ') + s;
}

namespace {

constexpr std::string_view kHintGap = "   ";

// How much of a hint is the key it tells of ("t spectate": the t), with the space after it; 0 when
// it tells of none.
size_t key_of(std::string_view hint) {
  static constexpr std::string_view kNamed[] = {"enter",   "esc",        "space", "del",
                                                "up/down", "left/right", "tab"};
  const size_t end = std::min(hint.find(' '), hint.size());
  const bool key = end == 1 || std::ranges::find(kNamed, hint.substr(0, end)) != std::end(kNamed);
  return key ? std::min(end + 1, hint.size()) : 0;
}

}  // namespace

std::vector<std::string> pack_keys(std::span<const std::string_view> keys, size_t n) {
  std::vector<std::string> out(1);
  for (const std::string_view key : keys) {
    if (!out.back().empty() && out.back().size() + kHintGap.size() + key.size() > n)
      out.emplace_back();
    if (!out.back().empty()) out.back() += kHintGap;
    out.back() += key;
  }
  return out;
}

LetterSheet::LetterSheet(ui::DrawList& on, const LetterKit& kit, int w, int h)
    : list(on),
      k(kit),
      width(w),
      height(h),
      left(std::floor(2.5f * kit.w)),
      right(static_cast<float>(w) - left) {}

size_t LetterSheet::chars(float px) const {
  return static_cast<size_t>(std::max(0.0f, px / k.w + 0.01f));
}

void LetterSheet::to_right(const std::string& s, float x, float y, LetterInk ink) const {
  put(s, x - wide(s.size()), y, ink);
}

void LetterSheet::middle(const std::string& s, float y, LetterInk ink) const {
  put(s, std::floor((left + right - wide(s.size())) / 2), y, ink);
}

ui::Rect LetterSheet::row(float x, float y, float across, bool on) const {
  const ui::Rect r{x - 1.5f * k.w, y - (k.pitch - k.h) / 2, across + 2 * k.w, k.pitch};
  if (on) k.mark(r, x);
  return r;
}

float LetterSheet::title(std::string_view words) const {
  const float y = std::floor(k.pitch * 0.75f);
  k.title(words, left, y);
  return y + k.title_h + k.pitch * 0.75f;
}

float LetterSheet::foot(const std::string& says, bool news,
                        std::span<const std::string_view> keys) const {
  const float w = static_cast<float>(width);
  const bool sided = k.foot_side > 0 && inner() - 2 * k.foot_side >= wide(40);
  const float across = sided ? w - 2 * std::max(k.foot_side + k.w, left) : inner();
  const float x = std::floor((w - across) / 2);
  const size_t n = chars(across);
  const std::vector<std::string> lines = pack_keys(keys, n);
  const float top = std::floor(static_cast<float>(height) - (sided ? 0 : k.foot_h) -
                               k.pitch * (static_cast<float>(lines.size()) + 1.75f));
  const auto from = [&](size_t size) { return k.centred ? std::floor((w - wide(size)) / 2) : x; };
  const std::string told = cut_text(k.plain(says), n);
  put(told, from(told.size()), top, news ? LetterInk::lit : LetterInk::value);
  for (size_t i = 0; i < lines.size(); i++) {
    const std::string words = cut_text(lines[i], n);
    const float y = top + k.pitch * (1.25f + static_cast<float>(i));
    for (size_t at = 0; at < words.size();) {  // each hint: its key, then what it does
      const size_t end = std::min(words.find(kHintGap, at), words.size());
      const std::string_view hint = std::string_view(words).substr(at, end - at);
      const size_t key = key_of(hint);
      const float left_of = from(words.size()) + wide(at);
      put(k.plain(hint.substr(0, key)), left_of, y, LetterInk::value);
      if (key < hint.size())
        put(k.plain(hint.substr(key)), left_of + wide(key), y, LetterInk::label);
      at = end + kHintGap.size();
    }
  }
  return top;
}

ui::Rect LetterSheet::search_box(const std::string& words, bool typing, std::string_view hint,
                                 float x, float y, float across, double t) const {
  const ui::Rect box = row(x, y, across, typing);
  put(k.plain("search:"), x, y, typing ? LetterInk::lit : LetterInk::label);
  const float from = x + wide(8);
  const size_t n = std::max<size_t>(chars(across), 10) - 9;
  if (words.empty() && !typing) {
    put(cut_text(k.plain(hint), n), from, y, LetterInk::faded);
    return box;
  }
  const bool blink = typing && (static_cast<int>(std::floor(t * 4)) & 1) == 0;
  put(cut_front(k.plain(words), n) + (blink ? k.caret : ""), from, y, LetterInk::value);
  return box;
}

float LetterSheet::lines(std::span<const SheetLine> lines, float x, float y, float end, size_t n,
                         size_t told) const {
  for (size_t i = 0; i < lines.size() && y + k.h <= end; i++, y += k.pitch) {
    if (y + k.pitch + k.h > end && i + 1 < told) {
      const auto more = std::ranges::count_if(lines.subspan(i, told - i),
                                              [](const SheetLine& l) { return !l.words.empty(); });
      put(cut_text(k.plain("and " + std::to_string(more) + " more"), n), x, y, LetterInk::faded);
      return y + k.pitch;
    }
    if (!lines[i].words.empty()) put(lines[i].words, x, y, lines[i].ink);
  }
  return y;
}

ListRoom LetterSheet::room(float top, float bottom, bool needed) const {
  ListRoom r;
  const size_t across = chars(inner());
  r.beside = beside();
  r.top = top;
  r.rows = top + k.pitch * 1.25f;
  const size_t panel_n = std::clamp<size_t>(across * 38 / 100, 30, 46);
  float under = 0;
  if (r.beside) {
    const float side = wide(panel_n);
    r.w = wide(across - panel_n - 2);
    r.panel = {right - side, top - k.pitch * 0.5f, side + k.w, bottom - top + k.pitch * 0.5f};
  } else {
    r.w = inner();
    under = std::floor((bottom - top) * 0.42f);
    if (!needed && r.rows + 5.25f * k.pitch > bottom - under) under = 0;
    r.panel = {left - k.w, bottom - under, inner() + 2 * k.w, under};
  }
  r.chars = chars(r.w);
  const float end = bottom - under - k.pitch * 1.25f;
  r.fits = std::max(1, static_cast<int>((end - r.rows) / k.pitch));
  r.range = end + k.pitch * 0.25f;
  return r;
}

void LetterSheet::columns_panel(const ui::Rect& box, ListColumns& columns,
                                std::span<const PlacedColumn> placed,
                                std::vector<ui::Rect>& cells) const {
  list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + 2.5f * k.w;
  float y = box.y + k.pitch * 0.5f;
  put(k.plain("columns"), x, y, LetterInk::label);
  y += k.pitch * 1.75f;
  for (const ListColumnRow& c : columns.rows()) {
    const bool on = static_cast<int>(cells.size()) == columns.selected();
    const ui::Rect r{box.x + k.w, y - (k.pitch - k.h) / 2, box.w - 2 * k.w, k.pitch};
    if (on) k.mark(r, x);
    cells.push_back(r);
    put(k.plain(columns.name(c.column)), x, y,
        on        ? LetterInk::lit
        : c.shown ? LetterInk::value
                  : LetterInk::faded);
    const bool fits = std::ranges::find(placed, c.column, &PlacedColumn::column) != placed.end();
    if (!c.shown || !fits)
      to_right(k.plain(c.shown ? "no room" : "hidden"), r.right() - k.w, y, LetterInk::faded);
    y += k.pitch;
  }
}

float LetterSheet::behind_board(const ui::Image* picture) const {
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  list.rect({0, 0, w, h}, ui::hex(0x000000));
  if (picture != nullptr && !picture->empty()) {  // its middle, in the window's shape
    const float iw = static_cast<float>(picture->width), ih = static_cast<float>(picture->height);
    const float scale = std::min(iw / w, ih / h);
    ui::Box b;
    b.rect = {0, 0, w, h};
    b.image = picture;
    b.uv = {(iw - w * scale) / 2, (ih - h * scale) / 2, w * scale, h * scale};
    b.feather = 0;
    list.box(b);
  }
  const float band = k.title_h + 4 * k.pitch, low = 5 * k.pitch + k.foot_h;
  list.rect({0, 0, w, band}, ui::hex(0x000000, 0.6f));
  list.rect({0, h - low, w, low}, ui::hex(0x000000, 0.6f));
  return band;
}

}  // namespace shooters_edge::menu
