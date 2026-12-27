// The drop-down console as a draw list (console.hpp).
//
// ge:summary Builds the console's draw list: panel, background, lines, input, hint, list, notify
// ge:keywords ui console draw drop-down panel notify suggestion hint cursor
// ge:keywords busy background-jobs draw_busy draw_bar
// ge:keywords con_scale foot download-bar remote-prompt wrap line-wrap long-line centre-print
// ge:skill ui console
// ge:test tests/ui_console_test.cpp
#include "ui/console.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <string_view>
#include <vector>

#include "charset/charset.hpp"
#include "ui/background.hpp"
#include "ui/charset_font.hpp"
#include "ui/font.hpp"
#include "ui/marked_text.hpp"

namespace ge::ui {
namespace {

namespace con = ge::console;

Color color_of(con::Rgb c, float alpha) {
  return hex((static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b, alpha);
}

std::string detail_of(const con::Suggestion& s) {
  std::string out = s.kind == con::Suggestion::Kind::cvar    ? "= " + s.detail
                    : s.kind == con::Suggestion::Kind::alias ? ": " + s.detail
                                                             : s.detail;
  if (!s.choices.empty()) out += "  (" + s.choices + ")";  // the few values it takes
  if (!s.note.empty()) out += (out.empty() ? "" : "  ") + s.note;
  return out;
}

// The text that fits `width` px, cut with "..." when it does not.
std::string fitted(const Font& f, float size, const std::string& text, float width) {
  if (f.advance(text, size) <= width + 0.5f) return text;  // half a pixel of float slack
  const float dots = f.advance("...", size);
  return text.substr(0, f.fit(text, size, std::max(0.0f, width - dots))) + "...";
}

// The colour codes a line carries (console/markup.hpp), as con_colorcodes reads them; drawn and
// measured through ui/marked_text.hpp, so wrapping, selection and clicks count only the letters.
con::CodeRules rules_of(const con::ConsoleView& view) {
  return con::code_rules(view.console().markup().color_codes);
}

// The cursor at `x` on the row from `top` (`row` tall, the text's baseline at `base`): the font's
// box glyph when it has one (ConsoleStyle::cursor_glyph), else a thin bar.
void draw_cursor(DrawList& list, const Font& font, int glyph, float size, float x, float top,
                 float row, float base, float s, Color color) {
  if (glyph > 0) {
    list.text(font, size, x, base, std::string(1, static_cast<char>(glyph)), color);
    return;
  }
  list.rect({x, top + 2 * s, 2 * s, row - 4 * s}, color);
}

// `text` wrapped to `width` px: each row's bytes [first, second), broken after the last space that
// fits (the space dropped), or where the width ends when a word is longer than the row. One row
// when it fits or there is no width to wrap to.
std::vector<std::pair<size_t, size_t>> wrapped(const Font& f, float size, std::string_view text,
                                               float width, const con::CodeRules& rules) {
  std::vector<std::pair<size_t, size_t>> rows;
  if (width <= 0 || marked_advance(f, size, text, rules) <= width + 0.5f) {
    rows.emplace_back(0, text.size());
    return rows;
  }
  size_t from = 0;
  while (from < text.size()) {
    size_t n = marked_fit(f, size, text.substr(from), width, rules);
    if (from + n >= text.size()) {
      rows.emplace_back(from, text.size());
      break;
    }
    if (n == 0) {  // not even a letter fits: one code point a row
      n = 1;
      while (from + n < text.size() && (static_cast<unsigned char>(text[from + n]) & 0xC0) == 0x80)
        ++n;
    }
    const size_t space = text.substr(from, n + 1).rfind(' ');
    const bool at_space = space != std::string_view::npos && space > 0;
    const size_t end = at_space ? from + space : from + n;
    rows.emplace_back(from, end);
    from = at_space ? end + 1 : end;
  }
  if (rows.empty()) rows.emplace_back(0, 0);
  return rows;
}

// One row of the scrollback as drawn: a line, and the bytes of its text on this row (a line too
// long for the panel wraps onto the rows under it).
struct Row {
  const con::ViewLine* line = nullptr;
  size_t from = 0, to = 0;
};

// The scrollback's page as drawn: the font, its size, where its rows are and which piece of which
// line is on each. `draw_console` draws by it and `console_spot` reads a point by it, so a click
// lands on the letter drawn there.
struct Page {
  const Font* font = nullptr;
  con::CodeRules rules;
  float text = 0, margin = 0, row = 0, ascent = 0, top = 0, bottom = 0;
  std::vector<Row> rows;
};

Page page_of(const con::ConsoleView& view, const ConsoleStyle& style, float w, float h) {
  Page p;
  const Font* named = style.font ? nullptr : charset_font(view.font());
  p.font = style.font ? style.font : named ? named : &ui_font(Weight::medium);
  p.rules = rules_of(view);
  const float s = h / 720.0f * static_cast<float>(view.text_scale());  // con_scale
  p.text = style.text_px * s;
  p.margin = style.margin_px * s;
  const VMetrics m = p.font->metrics(p.text);
  p.ascent = m.ascent;
  p.row = style.row_px * s * std::max(1.0f, (m.ascent + m.descent) / p.text);
  const float cover = std::round(static_cast<float>(view.cover()) * h);
  const float input_top = cover - p.margin - p.row;
  p.bottom = view.foot().empty() ? input_top : input_top - p.row;
  const int rows = std::max(1, static_cast<int>((p.bottom - p.margin) / p.row));
  // Each line at least a row, so the page's `rows` newest lines fill it; wrapped, the oldest rows
  // that do not fit fall off the top.
  for (const con::ViewLine* l : view.page(rows)) {
    const float stamp_w = l->stamp.empty() ? 0.0f : p.font->advance(l->stamp, p.text);
    for (const auto& [from, to] :
         wrapped(*p.font, p.text, l->text, w - 2 * p.margin - stamp_w, p.rules))
      p.rows.push_back({l, from, to});
  }
  if (p.rows.size() > static_cast<size_t>(rows)) p.rows.erase(p.rows.begin(), p.rows.end() - rows);
  p.top = p.bottom - static_cast<float>(p.rows.size()) * p.row;
  return p;
}

// Where a row of the panel's text goes.
struct Line {
  const Font* font = nullptr;
  float text = 0, row = 0, base = 0;  // the letters' size, the row's height, its baseline
  float top = 0;                      // the row's top
  Color track;                        // the bar's empty part
};

// A bar of `cells` letters of the sheet (its own pieces) or `width` px (rectangles), from `x`:
// filled to `share`, or, below 0, with a piece of it going to and fro by `time_s`. Returns its
// width.
float draw_bar(DrawList& list, const ConsoleStyle& style, const Line& at, float x, int cells,
               float width, double share, double time_s) {
  const double turn = std::fmod(time_s * 0.6, 2.0);  // there and back in a little over 3 s
  const auto to_and_fro = static_cast<float>(turn < 1 ? turn : 2 - turn);
  const auto done = static_cast<float>(std::clamp(share, 0.0, 1.0));
  if (style.bar_glyphs) {  // the sheet's own bar and its knob
    // U+0080..U+0083 (the bar's ends, its middle, its knob) as their UTF-8 bytes: a "\u0080"
    // is read through MSVC's narrow code page, which has no such characters.
    std::string bar = "\xC2\x80";
    for (int i = 0; i < cells; ++i) bar += "\xC2\x81";
    bar += "\xC2\x82";
    const float cell = at.font->advance("\xC2\x81", at.text);
    const float knob = share < 0 ? to_and_fro : done;
    list.text(*at.font, at.text, x, at.base, bar, style.input);
    list.text(*at.font, at.text, x + cell * (1 + knob * static_cast<float>(cells - 1)), at.base,
              "\xC2\x83", style.input);
    return cell * static_cast<float>(cells + 2);
  }
  const float y = at.top + at.row * 0.25f, h = at.row * 0.5f;
  list.rect({x, y, width, h}, at.track);
  if (share < 0)
    list.rect({x + width * 0.75f * to_and_fro, y, width * 0.25f, h}, style.edge);
  else
    list.rect({x, y, width * done, h}, style.edge);
  return width;
}

// What runs in the background, a row a job down from (right, top): the words, the bar, the share.
void draw_busy(DrawList& list, const ConsoleStyle& style, const Font& font, float text, float row,
               float ascent, float s, float right, float top, double time_s) {
  constexpr double kSoonDone = 0.5;  // s: a job this short is never listed
  constexpr size_t kMost = 4;
  if (style.busy == nullptr && !core::anyone_busy()) return;
  const std::vector<core::BusyRow> jobs =
      style.busy != nullptr ? *style.busy : core::busy_rows(kSoonDone);
  if (jobs.empty()) return;
  constexpr int kCells = 8;
  const float pad = 6 * s, gap = 10 * s;
  const float share_w = font.advance("100%", text);
  const float bar_w =
      style.bar_glyphs ? font.advance("\xC2\x81", text) * static_cast<float>(kCells + 2) : 110 * s;
  // The words get what is left of half the panel, the widest of them setting the plate's width.
  const float most_w = std::max(0.0f, right * 0.5f - bar_w - share_w - 2 * gap);
  const size_t shown = std::min(jobs.size(), kMost);
  std::vector<std::string> words;
  for (size_t i = 0; i < shown; ++i) words.push_back(fitted(font, text, jobs[i].words, most_w));
  const std::string more =
      jobs.size() > shown ? "+" + std::to_string(jobs.size() - shown) + " more" : std::string();
  float words_w = more.empty() ? 0.0f : font.advance(more, text);
  for (const std::string& w : words) words_w = std::max(words_w, font.advance(w, text));
  const float bar_x = right - share_w - gap - bar_w, words_x = bar_x - gap;
  const size_t rows = shown + (more.empty() ? 0 : 1);
  // A plate nothing shows through: a long line of the scrollback runs on under it.
  Color plate = style.list_fill;
  plate.a = 1;
  list.rect({words_x - words_w - pad, top - pad * 0.5f, right - words_x + words_w + 2 * pad,
             static_cast<float>(rows) * row + pad},
            plate, 3 * s);
  Line at{&font, text, row, 0, top, style.list_lit};
  for (size_t i = 0; i < shown; ++i, at.top += row) {
    at.base = at.top + (row + ascent) * 0.5f - 1 * s;
    list.text(font, text, words_x, at.base, words[i], style.input, Align::right);
    draw_bar(list, style, at, bar_x, kCells, bar_w, jobs[i].share, time_s);
    if (jobs[i].share < 0) continue;
    const int percent = static_cast<int>(std::clamp(jobs[i].share, 0.0, 1.0) * 100);
    list.text(font, text, right, at.base, std::to_string(percent) + "%", style.list_name,
              Align::right);
  }
  if (!more.empty())
    list.text(font, text, words_x, at.top + (row + ascent) * 0.5f - 1 * s, more, style.hint,
              Align::right);
}

}  // namespace

std::optional<con::TextSpot> console_spot(const con::ConsoleView& view, const ConsoleStyle& style,
                                          int width, int height, float x, float y) {
  if (view.cover() <= 0) return std::nullopt;
  const Page p = page_of(view, style, static_cast<float>(width), static_cast<float>(height));
  if (p.rows.empty()) return std::nullopt;
  // Above the page: its first row's start; below it (the input line): its last row's end.
  const int last = static_cast<int>(p.rows.size()) - 1;
  const int i = std::clamp(static_cast<int>(std::floor((y - p.top) / p.row)), 0, last);
  const Row& r = p.rows[static_cast<size_t>(i)];
  const con::ViewLine& l = *r.line;
  if (y >= p.bottom) return con::TextSpot{l.n, r.to};
  if (y < p.top) return con::TextSpot{l.n, r.from};
  // The letter under the point: the row's text that fits up to half a letter past it.
  const float half = 0.5f * p.font->advance("M", p.text);
  const float stamp_w = l.stamp.empty() ? 0.0f : p.font->advance(l.stamp, p.text);
  const std::string_view piece = std::string_view(l.text).substr(r.from, r.to - r.from);
  const size_t col =
      marked_fit(*p.font, p.text, piece, std::max(0.0f, x - p.margin - stamp_w + half), p.rules);
  return con::TextSpot{l.n, r.from + std::min(col, piece.size())};
}

void select_with_pointer(con::ConsoleView& view, const ConsoleStyle& style, int width, int height,
                         float x, float y, bool down, bool& held) {
  if (down) {
    if (const auto at = console_spot(view, style, width, height, x, y)) {
      if (!held) {
        if (y < static_cast<float>(view.cover()) * static_cast<float>(height))
          view.select_begin(*at);
        else
          view.select_clear();
      } else {
        view.select_to(*at);
      }
    }
  }
  held = down;
}

void draw_console_centre(DrawList& list, const con::ConsoleView& view, const ConsoleStyle& style,
                         std::string_view text, float top_share) {
  if (text.empty()) return;
  const Font* named = style.font ? nullptr : charset_font(view.font());
  const Font& font = style.font ? *style.font : named ? *named : ui_font(Weight::medium);
  const auto w = static_cast<float>(list.width());
  const auto h = static_cast<float>(list.height());
  // The notify lines' size and rows (draw_console below), so both read alike.
  const float s = h / 720.0f * static_cast<float>(view.text_scale());
  const float size = style.text_px * s;
  const VMetrics m = font.metrics(size);
  const float row = style.row_px * s * std::max(1.0f, (m.ascent + m.descent) / size);
  float y = std::round(h * top_share);
  const Color ink = style.kinds[static_cast<size_t>(con::LineKind::output)];
  const con::CodeRules rules = rules_of(view);
  for (size_t from = 0; from <= text.size();) {
    size_t end = text.find('\n', from);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view line = text.substr(from, end - from);
    // Whole pixels, so a pixel charset's cells land on the target's grid and stay sharp.
    const float x = std::round((w - marked_advance(font, size, line, rules)) * 0.5f);
    draw_marked(list, font, size, x, std::round(y + (row + m.ascent) * 0.5f - 1 * s), line, ink,
                rules);
    y += row;
    from = end + 1;
  }
}

void draw_console(DrawList& list, const con::ConsoleView& view, const ConsoleStyle& style,
                  const Image* image, double time_s) {
  // The style's font, else con_font's charset, else the UI font.
  const Font* named = style.font ? nullptr : charset_font(view.font());
  const Font& font = style.font ? *style.font : named ? *named : ui_font(Weight::medium);
  // The cursor's box: the style's glyph, else a charset's block (the UI font has none: a bar).
  const int cursor_glyph = style.cursor_glyph > 0 ? style.cursor_glyph
                           : named != nullptr     ? static_cast<int>(charset::Sym::block)
                                                  : 0;
  const auto w = static_cast<float>(list.width());
  const auto h = static_cast<float>(list.height());
  const float s = h / 720.0f * static_cast<float>(view.text_scale());  // con_scale
  const float text = style.text_px * s, margin = style.margin_px * s;
  const VMetrics m = font.metrics(text);
  const float ascent = m.ascent;
  // A pixel charset draws taller than asked (a whole multiple of its grid): its rows grow with it.
  const float row = style.row_px * s * std::max(1.0f, (m.ascent + m.descent) / text);
  const float cover = std::round(static_cast<float>(view.cover()) * h);

  if (cover <= 0) {
    // Closed: the notify lines, each on its band.
    float y = margin;
    const con::CodeRules rules = rules_of(view);
    for (const con::ViewLine* l : view.notify()) {
      // A line too long for the screen wraps onto the rows under it, each on its band.
      for (const auto& [from, to] : wrapped(font, text, l->text, w - 2 * margin - 8 * s, rules)) {
        const std::string piece = l->text.substr(from, to - from);
        const float tw = marked_advance(font, text, piece, rules);
        list.rect({margin - 4 * s, y, tw + 8 * s, row}, style.notify_band, 3 * s);
        draw_marked(list, font, text, margin, y + (row + ascent) * 0.5f - 1 * s, piece,
                    style.kinds[static_cast<size_t>(l->kind)], rules,
                    con::tint_after(std::string_view(l->text).substr(0, from), rules));
        y += row;
      }
    }
    // The chat line under them (a `messagemode`): its prompt in the route's colour, the text, the
    // cursor.
    if (view.chatting()) {
      const std::string prompt = std::string(view.chat_prompt()) + " ";
      const std::string& typed = view.chat_input();
      const float pw = font.advance(prompt, text);
      const float tw = font.advance(typed, text);
      list.rect({margin - 4 * s, y, pw + tw + 14 * s, row}, style.notify_band, 3 * s);
      const float base = y + (row + ascent) * 0.5f - 1 * s;
      const con::LineKind kind = view.chat_to() == con::ChatTo::team     ? con::LineKind::team
                                 : view.chat_to() == con::ChatTo::nearby ? con::LineKind::nearby
                                 : view.chat_to() == con::ChatTo::one    ? con::LineKind::whisper
                                                                         : con::LineKind::chat;
      list.text(font, text, margin, base, prompt, style.kinds[static_cast<size_t>(kind)]);
      list.text(font, text, margin + pw, base, typed, style.input);
      const bool lit = style.cursor_blink_s <= 0 ||
                       static_cast<long long>(std::floor(time_s / style.cursor_blink_s)) % 2 == 0;
      if (lit) {
        const float cx = margin + pw + font.advance(typed.substr(0, view.chat_cursor()), text);
        draw_cursor(list, font, cursor_glyph, text, cx, y, row, base, s, style.cursor);
      }
    }
    return;
  }

  // The panel: its colour at con_bgalpha, the image over it, the edge under it.
  const con::Background bg = view.background();
  const auto alpha = static_cast<float>(bg.alpha);
  const Rect panel{0, 0, w, cover};
  draw_background(list,
                  Background::gradient(180, color_of(bg.top, alpha), color_of(bg.bottom, alpha)),
                  panel, time_s);
  if (image != nullptr && !image->empty()) {
    Drift held;
    held.focus_from_y = held.focus_to_y = style.image_focus_y;
    Background pic = Background::image(*image, Fit::cover, held);
    pic.tint({1, 1, 1, alpha});
    draw_background(list, pic, panel, time_s);
  }
  if (style.edge_px > 0)
    list.rect({0, cover - style.edge_px * s, w, style.edge_px * s}, style.edge);

  // The lines, newest just over the input line, the page growing up from it.
  list.push_clip(panel);
  const float input_top = cover - margin - row;
  // The foot (what a game joining loads), on the row over the input line: a bar and its words.
  const bool footed = !view.foot().empty();
  if (footed) {
    // With a share: the file's name, the bar, then the share as a percentage after it.
    float fx = margin;
    const float base = input_top - row + ascent;
    list.text(font, text, fx, base, view.foot(), style.hint);
    if (view.foot_progress() >= 0) {
      const double clamped = std::clamp(view.foot_progress(), 0.0, 1.0);
      fx += font.advance(view.foot() + " ", text);
      fx += draw_bar(list, style, {&font, text, row, base, input_top - row, style.list_fill}, fx,
                     16, std::min(w * 0.3f, 240 * s), clamped, time_s);
      const int percent = static_cast<int>(clamped * 100);
      list.text(font, text, fx, base, " " + std::to_string(percent) + "%", style.hint);
    }
  }
  const Page page = page_of(view, style, w, h);  // the rows, a long line wrapped
  float y = page.top;
  const bool has_sel = view.has_selection();
  const con::TextSpot sel_a = view.selection_first(), sel_b = view.selection_last();
  Color stamp_colour = hex(0xaaaaaa);  // a line's time (console/view.hpp's stamps)
  colour_from_text(view.stamp_colour, stamp_colour);
  for (const Row& r : page.rows) {
    const con::ViewLine* l = r.line;
    // A stamped line: its time first, the text after it (its wrapped rows under the text).
    const float sx = l->stamp.empty() ? 0.0f : font.advance(l->stamp, text);
    if (sx > 0 && r.from == 0) list.text(font, text, margin, y + ascent, l->stamp, stamp_colour);
    const std::string_view piece = std::string_view(l->text).substr(r.from, r.to - r.from);
    if (has_sel && l->n >= sel_a.line && l->n <= sel_b.line) {
      // The selection behind its letters; a row it runs past ends a letter's width beyond.
      const size_t a = l->n == sel_a.line ? std::clamp(sel_a.column, r.from, r.to) : r.from;
      const size_t b = l->n == sel_b.line ? std::clamp(sel_b.column, r.from, r.to) : r.to;
      const float x0 =
          margin + sx + marked_advance(font, text, piece.substr(0, a - r.from), page.rules);
      float x1 = margin + sx + marked_advance(font, text, piece.substr(0, b - r.from), page.rules);
      if (l->n != sel_b.line || sel_b.column > r.to) x1 += 0.5f * font.advance("M", text);
      if (x1 > x0) list.rect({x0, y, x1 - x0, row}, style.selection);
    }
    draw_marked(list, font, text, margin + sx, y + ascent, piece,
                style.kinds[static_cast<size_t>(l->kind)], page.rules,
                con::tint_after(std::string_view(l->text).substr(0, r.from), page.rules));
    y += row;
  }

  // The input line: the prompt and text, the hint after it, the cursor, the scroll marker.
  const std::string prompt(view.prompt());  // `] `, or `# ` in remote mode
  const std::string shown = prompt + view.input();
  const float base = input_top + ascent;
  const float typed_w = list.text(font, text, margin, base, shown, style.input);
  const std::string hint = view.hint();
  if (!hint.empty()) list.text(font, text, margin + typed_w, base, hint, style.hint);
  const bool lit = style.cursor_blink_s <= 0 ||
                   static_cast<long long>(std::floor(time_s / style.cursor_blink_s)) % 2 == 0;
  if (lit) {
    const std::string before = prompt + view.input().substr(0, view.cursor());
    const float cx = margin + font.advance(before, text);
    draw_cursor(list, font, cursor_glyph, text, cx, input_top, row, base, s, style.cursor);
  }
  if (view.scroll() > 0) list.text(font, text, w - margin, base, "^ ^ ^", style.edge, Align::right);
  // The background jobs at the panel's top, sliding in and out with it.
  const auto drop = static_cast<float>(view.drop());
  const float above = !view.full() && drop > 0 && drop < 1 ? cover / drop - cover : 0.0f;
  draw_busy(list, style, font, text, row, ascent, s, w - margin, margin - above, time_s);
  list.pop_clip();

  // The suggestions, under the panel's edge from where the name starts.
  const std::vector<con::Suggestion> suggestions = view.suggestions();
  if (suggestions.empty()) return;
  float name_w = 0, detail_w = 0;
  for (const con::Suggestion& sg : suggestions) {
    name_w = std::max(name_w, font.advance(sg.name, text));
    detail_w = std::max(detail_w, font.advance(detail_of(sg), text));
  }
  const float pad = 6 * s, gap = 24 * s;
  const float x =
      margin +
      font.advance(std::string(view.prompt()) +
                       view.input().substr(0, std::min(view.input().size(), view.suggest_at())),
                   text) -
      pad;
  const float box_w = std::min(w - x - margin, name_w + gap + detail_w + 2 * pad);
  const float top = cover + 2 * s;
  list.rect({x, top, box_w, static_cast<float>(suggestions.size()) * row + 2 * pad},
            style.list_fill, 3 * s);
  float ry = top + pad;
  for (size_t i = 0; i < suggestions.size(); ++i) {
    const con::Suggestion& sg = suggestions[i];
    const bool selected = static_cast<int>(i) == view.selected();
    if (selected) list.rect({x, ry, box_w, row}, style.list_lit);
    const float rb = ry + (row + ascent) * 0.5f - 1 * s;
    list.text(font, text, x + pad, rb, sg.name, selected ? style.input : style.list_name);
    const float dx = x + pad + name_w + gap;
    list.text(font, text, dx, rb, fitted(font, text, detail_of(sg), x + box_w - pad - dx),
              style.list_detail);
    ry += row;
  }
}

}  // namespace ge::ui
