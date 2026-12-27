// DEMOS in the modern menu's look (demos_page.hpp): the search box, SELECT FOLDER and the place in
// a row, the recordings under them, the selected one's board beside the list (under it on a tall
// screen), what it is and the keys at the foot; and the folders' list.
//
// ge:summary DEMOS in the modern look: search box, folder and place, the list, the board beside it
// ge:keywords menu modern demos draw search-box select-folder board-panel folders-list footer
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "shooter/match_timeline.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "shooters_edge/menu/score_modern.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::classic::plain_text;
using ge::replay::RecordingFacts;

std::string fit(const ui::Font& font, std::string_view text, float size, float width) {
  const size_t n = font.fit(text, size, width);
  if (n >= text.size()) return std::string(text);
  const size_t m = font.fit(text, size, std::max(0.0f, width - font.advance("...", size)));
  return std::string(text.substr(0, m)) + "...";
}

// Text cut from the left: a path's own name, a search's last words.
std::string fit_left(const ui::Font& font, std::string_view text, float size, float width) {
  if (font.advance(text, size) <= width) return std::string(text);
  const float room = std::max(0.0f, width - font.advance("...", size));
  size_t from = 0;
  while (from < text.size() && font.advance(text.substr(from), size) > room) from++;
  return "..." + std::string(text.substr(from));
}

std::string upper(std::string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return s;
}

struct Kit {
  ui::DrawList& dl;
  const ui::MenuStyle& style;
  const ui::Font& bold;
  const ui::Font& small;
  float s = 1, word = 0;

  float base(const ui::Rect& r) const { return r.y + r.h * 0.5f + word * 0.36f; }
};

// The selected recording's board in `box`: a line a team, then the players, as many as fit.
void board_panel(const Kit& k, const ui::Rect& box, const Scoreboard& b, const RecordingFacts& f) {
  k.dl.rect(box, k.style.slab, k.style.radius * k.s);
  const float pad = 14 * k.s, line = k.word * 1.55f, right = box.right() - pad;
  float y = box.y + pad + k.word;
  const auto row = [&](const ui::Font& font, const std::string& name, const std::string& score,
                       ui::Color c) {
    const float w = font.advance(score, k.word);
    k.dl.text(font, k.word, box.x + pad, y, fit(font, name, k.word, right - box.x - pad - w - pad),
              c);
    k.dl.text(font, k.word, right, y, score, c, ui::Align::right);
    y += line;
  };
  if (f.teamplay && !f.teams.empty()) {
    for (const auto& t : f.teams) {
      if (y > box.bottom() - pad) return;
      row(k.bold, plain_text(t.name), std::to_string(t.score), k.style.text);
    }
    y += line * 0.3f;
  }
  const std::vector<size_t> order = score_order(b);
  for (size_t i = 0; i < order.size(); i++) {
    const bool last = y + line > box.bottom() - pad;
    if (y > box.bottom() - pad) return;
    if (last && i + 1 < order.size()) {
      row(k.small, "and " + std::to_string(order.size() - i) + " more", "", k.style.text_dim);
      return;
    }
    const ScoreRow& r = b.rows[order[i]];
    const std::string team = f.teamplay && !r.team.empty() ? "  " + plain_text(r.team) : "";
    row(k.small, plain_text(r.name) + team, r.spectator ? "WATCHED" : std::to_string(r.score),
        r.spectator ? k.style.text_dim : k.style.text);
  }
}

// The selected recording's moments or players in `box`.
void picks_panel(const Kit& k, const ui::Rect& box, float tall, DemosPage& page,
                 std::vector<ui::Rect>& cells) {
  const float s = k.s, pad = 14 * s;
  k.dl.rect(box, k.style.slab, k.style.radius * s);
  k.dl.text(k.bold, k.word, box.x + pad, box.y + tall * 0.5f + k.word * 0.36f,
            fit(k.bold, upper(page.panel_title()), k.word, box.w - 2 * pad), k.style.text_dim);
  const std::vector<DemosPanelRow>& rows = page.panel_rows();
  if (const std::string note = page.panel_note(); !note.empty())
    k.dl.text(k.small, k.word, box.x + pad, box.y + tall * 1.5f,
              fit(k.small, note, k.word, box.w - 2 * pad), k.style.text_dim);
  float top = box.y + tall;
  if (const ge::shooter::MatchStory* m = page.timeline(); m != nullptr && box.h > 9 * tall) {
    float at = box.x + pad;
    const float base = top + k.word;
    for (size_t i = 0; i < m->sides.size(); i++) {  // whose line is whose
      const std::string words =
          m->sides[i].name + " " + std::to_string(m->sides[i].scores.back().score);
      const float wide = k.word + 6 * s + k.small.advance(words, k.word);
      if (at + wide > box.right() - pad) break;
      k.dl.rect({at, base - k.word * 0.75f, k.word * 0.75f, k.word * 0.75f},
                ge::shooter::side_color(*m, i), 2 * s);
      k.dl.text(k.small, k.word, at + k.word + 2 * s, base, words, k.style.text);
      at += wide + 14 * s;
    }
    const float high = std::min(5 * tall, box.h * 0.3f);
    page.draw_match(k.dl, {box.x + pad, base + 8 * s, box.w - 2 * pad, high},
                    std::max(1.0f, 1.2f * s));
    top = base + 8 * s + high + 10 * s;
  }
  const int fits = std::max(1, static_cast<int>((box.bottom() - top - pad) / tall));
  const int first = page.panel_row(fits);
  const float at_w = k.small.advance("00:00", k.word);
  for (int i = first; i < static_cast<int>(rows.size()) && i < first + fits; i++) {
    const DemosPanelRow& r = rows[static_cast<size_t>(i)];
    const ui::Rect cell{box.x + 6 * s, top + tall * static_cast<float>(i - first), box.w - 12 * s,
                        tall - 4 * s};
    const bool on = i == page.panel_selected();
    cells.push_back(cell);
    if (on) k.dl.rect(cell, k.style.accent, k.style.radius * s);
    const ui::Color dim = on ? k.style.text_focus : k.style.text_dim;
    const float x = cell.x + 8 * s, right = cell.right() - 8 * s, y = k.base(cell);
    k.dl.text(k.small, k.word, x + at_w, y, r.at, dim, ui::Align::right);
    const float words_x = x + at_w + 10 * s;
    const std::string words = fit(k.small, r.words, k.word, right - words_x);
    k.dl.text(k.small, k.word, words_x, y, words, on ? k.style.text_focus : k.style.text);
    const float who_w = right - words_x - k.small.advance(words, k.word) - 10 * s;
    if (who_w > 3 * k.word)
      k.dl.text(k.small, k.word, right, y, fit(k.small, r.who, k.word, who_w), dim,
                ui::Align::right);
  }
}

}  // namespace

void DemosPage::draw(ui::DrawList& list, int width, int height, const ui::MenuStyle& style) {
  std::vector<ui::Rect> cells;
  std::vector<DemosButton> buttons;
  std::vector<std::string> problems;
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float s = std::min(w, h) / 720.0f, ts = std::max(s, 0.75f);
  const bool portrait = h > w;
  const Kit k{list,
              style,
              style.title_font ? *style.title_font : ui::ui_font(ui::Weight::semibold),
              style.small_font ? *style.small_font : ui::ui_font(ui::Weight::medium),
              s,
              style.small_size * ts};
  const ui::Font &bold = k.bold, &small = k.small;
  const float word = k.word, line = word * 1.6f, title = style.title_size * ts;
  const float margin = (portrait ? 24.0f : 48.0f) * s, inner = w - 2 * margin;
  list.rect({0, 0, w, h}, ui::hex(0x000000, 0.66f));
  if (board_up()) {
    draw_map(list, {0, 0, w, h}, DemosPage::kBoardDark, 0);
    draw_modern_board(list, width, height, *board(), board()->teamplay);
    list.text(small, word * 0.8f, w * 0.5f, h - 4 * s,
              fit(small, upper(played_on(*selection())) + "   SPACE OR ESC CLOSE   ENTER PLAY",
                  word * 0.8f, inner),
              style.text_dim, ui::Align::center);
    set_boxes({}, {}, {});
    return;
  }
  const float title_base = margin + title;
  list.text(bold, title, margin, title_base, in_folders() ? "DEMO FOLDERS" : "DEMOS", style.text,
            ui::Align::left, style.tracking);
  const float help_base = h - margin, facts_base = help_base - line * 1.3f;
  const float gap = 8 * s, row_h = std::max(word * 1.9f, 34 * s);
  const auto chip = [&](const ui::Rect& r, bool lit) {
    list.rect(r, lit ? style.accent : style.slab, style.radius * s);
  };
  const auto foot = [&](const std::string& facts, const std::string& help) {
    const bool said = !note().empty();
    const std::string& what = said ? note() : facts;
    list.text(small, word, margin, facts_base, fit(small, what, word, inner),
              said ? style.accent_hi : style.text_dim);
    list.text(small, word, margin, help_base, fit(small, help, word, inner), style.text_dim);
    if (small.advance(help, word) > inner && !portrait)
      problems.push_back("the keys are wider than the screen at " + std::to_string(width) + "x" +
                         std::to_string(height));
  };

  if (in_folders()) {
    const float top = title_base + line, tall = row_h * 1.5f;
    const int fits = std::max(1, static_cast<int>((facts_base - line * 1.5f - top) / tall));
    const int first = first_row(fits);
    for (int r = first; r < count() && r < first + fits; r++) {
      const DemoFolder& f = folders()[static_cast<size_t>(r)];
      const ui::Rect cell{margin, top + static_cast<float>(r - first) * tall, inner, tall - 4 * s};
      const bool on = r == selected();
      cells.push_back(cell);
      chip(cell, on);
      const ui::Color c = on ? style.text_focus : style.text;
      const float mid = cell.y + cell.h * 0.5f;
      if (f.path.empty()) {
        list.text(bold, word, cell.x + 12 * s, mid + word * 0.36f, f.name, c);
        continue;
      }
      list.text(bold, word, cell.x + 12 * s, mid - word * 0.25f,
                fit(bold, f.name, word, inner - 24 * s), c);
      list.text(small, word * 0.85f, cell.x + 12 * s, mid + word * 0.95f,
                fit_left(small, f.path, word * 0.85f, inner - 24 * s), on ? c : style.text_dim);
    }
    const DemoFolder& at = folders()[static_cast<size_t>(selected())];
    foot("Every demo in these folders, and in the folders inside them, is listed.",
         adding_                      ? "ENTER ADD IT   ESC LEAVE IT"
         : at.site && at.path.empty() ? "ENTER TYPE AN ADDRESS   ESC BACK"
         : at.site                    ? "DELETE REMOVE   ESC BACK"
         : at.path.empty()            ? "ENTER ADD FOLDER   ESC BACK"
         : at.own                     ? "ESC BACK"
                                      : "ENTER CHANGE FOLDER   DELETE REMOVE   ESC BACK");
    set_boxes(std::move(cells), {}, std::move(problems));
    return;
  }

  list.text(small, word, w - margin, title_base, upper(state_words()), style.text_dim,
            ui::Align::right);
  // The search box, SELECT FOLDER and the place.
  float y = title_base + line * 0.8f;
  const float bar_h = std::max(word * 2.0f, 34 * s);
  const std::string folder_word = "SELECT FOLDER";
  const std::string place = "<  " + upper(place_name()) + "  >";
  const float folder_w = bold.advance(folder_word, word) + 28 * s;
  const float place_w = std::min(inner * 0.5f, small.advance(place, word) + 28 * s);
  const float search_w = portrait ? inner : inner - folder_w - place_w - 2 * gap;
  const ui::Rect box{margin, y, search_w, bar_h};
  const bool typing = this->typing();
  chip(box, typing);
  buttons.push_back({box, DemosPress::search});
  const ui::Color box_text = typing ? style.text_focus : style.text;
  if (typed().empty() && !typing)
    list.text(small, word, box.x + 12 * s, k.base(box),
              fit(small, "Search: map, player, team, score, date", word, box.w - 24 * s),
              style.text_dim);
  else
    list.text(small, word, box.x + 12 * s, k.base(box),
              fit_left(small, (editing_ ? "Tags and note: " : "") + typed(), word, box.w - 32 * s) +
                  (typing ? "|" : ""),
              box_text);
  if (portrait) y += bar_h + gap;
  const ui::Rect folder{portrait ? margin : box.right() + gap, y, folder_w, bar_h};
  chip(folder, selected() == kFolders);
  list.text(bold, word, folder.x + 14 * s, k.base(folder), folder_word,
            selected() == kFolders ? style.text_focus : style.text);
  buttons.push_back({folder, DemosPress::folders});
  const ui::Rect where{folder.right() + gap, y, place_w, bar_h};
  chip(where, false);
  list.text(small, word, where.x + where.w * 0.5f, k.base(where),
            fit(small, place, word, where.w - 12 * s), style.text, ui::Align::center);
  buttons.push_back({{where.x, where.y, where.w / 2, where.h}, DemosPress::prev_place});
  buttons.push_back(
      {{where.x + where.w / 2, where.y, where.w / 2, where.h}, DemosPress::next_place});

  // The list, and the board's room beside or under it.
  const float top = y + bar_h + line * 1.1f, bottom = facts_base - line * 1.2f;
  const Scoreboard* b = board();
  const float side_w = portrait ? 0 : std::floor(inner * 0.3f);
  const float under_h = portrait ? std::floor((bottom - top) * 0.4f) : 0;
  const float list_w = portrait ? inner : inner - side_w - 2 * gap;
  const float list_bottom = bottom - (portrait ? under_h + gap : 0);
  const int fits = std::max(1, static_cast<int>((list_bottom - top) / row_h));
  const int first = first_row(fits);
  // The player's columns, who played having what the others leave; a tall screen has no room for
  // the date and the mode.
  struct Column {
    int what;
    float x, w;
  };
  std::vector<Column> across;
  float others = 0;
  for (const ListColumnRow& c : columns().rows()) {
    const bool wide = c.column == DemosColumn::date || c.column == DemosColumn::mode;
    if (!c.shown || (portrait && wide)) continue;
    const std::string_view widest = c.column == DemosColumn::date    ? "2008-08-28  "
                                    : c.column == DemosColumn::map   ? "aerowalk  "
                                    : c.column == DemosColumn::score ? "524-345  "
                                                                     : "8on8  ";
    const float cw = c.column == DemosColumn::who ? 0 : small.advance(widest, word) + 8 * s;
    across.push_back({c.column, 0, cw});
    others += cw;
  }
  const float cells_w = list_w - 24 * s;
  float col_x = margin + 12 * s;
  for (Column& c : across) {
    if (c.what == DemosColumn::who) c.w = std::max(word, cells_w - others);
    c.x = col_x;
    col_x += c.w;
    if (count() > 0)
      list.text(small, word * 0.85f, c.x, top - word * 0.35f,
                upper(std::string(columns().name(c.what))), style.text_dim);
  }
  if (count() > 0 && !in_columns() && !in_panel())
    buttons.push_back({{margin, top - word * 1.2f, list_w, word * 1.2f}, DemosPress::columns});
  for (int r = first; r < count() && r < first + fits; r++) {
    const DemoLine d = this->line(r);
    const ui::Rect cell{margin, top + static_cast<float>(r - first) * row_h, list_w, row_h - 4 * s};
    const bool on = r == selected();
    if (!in_columns() && !in_panel()) cells.push_back(cell);
    chip(cell, on);
    if (series_goes_on(r))  // joined to the next: one series
      list.rect({margin - 7 * s, cell.y + cell.h / 2, 2 * s, row_h}, style.accent);
    const ui::Color c = on                       ? style.text_focus
                        : d.refused || d.watched ? style.text_dim
                                                 : style.text;
    const ui::Color dim = on ? style.text_focus : style.text_dim;
    const float at = k.base(cell);
    bool named = false;
    for (const Column& col : across) {
      if (d.map.empty() && col.what != DemosColumn::date) {  // a file's name over the empty ones
        float end = cell.right() - 12 * s;
        for (const Column& after : across)
          if (after.what == DemosColumn::date && after.x > col.x) end = after.x - 8 * s;
        if (!std::exchange(named, true))
          list.text(small, word, col.x, at, fit(small, d.ended, word, end - col.x), c);
        continue;
      }
      const bool loud = col.what == DemosColumn::who || col.what == DemosColumn::score;
      const ui::Font& font = col.what == DemosColumn::who ? bold : small;
      list.text(font, word, col.x, at, fit(font, demos_cell(d, col.what), word, col.w - 8 * s),
                loud ? c : dim);
    }
  }
  if (count() == 0) {
    const float cy = top + line * 2;
    list.text(bold, title * 0.6f, margin + list_w * 0.5f, cy,
              search().empty() ? "NO DEMOS HERE YET" : "NO DEMO MATCHES", style.text,
              ui::Align::center, style.tracking);
    list.text(small, word, margin + list_w * 0.5f, cy + line * 1.4f,
              fit(small,
                  search().empty() ? "SELECT FOLDER adds the folders your demos are in."
                                   : "Fewer words find more.",
                  word, list_w),
              style.text_dim, ui::Align::center);
  }
  if (const std::string range = range_words(first, fits); !range.empty())
    list.text(small, word * 0.85f, margin + list_w, list_bottom + word * 0.95f, upper(range),
              style.text_dim, ui::Align::right);
  if (in_columns() || in_panel() || b != nullptr) {
    const ui::Rect panel =
        portrait ? ui::Rect{margin, bottom - under_h + line * 0.4f, inner, under_h - line * 0.4f}
                 : ui::Rect{margin + list_w + 2 * gap, top, side_w, bottom - top};
    if (in_columns()) {
      list.rect(panel, style.slab, style.radius * s);
      const float tall = std::min(row_h, panel.h / static_cast<float>(kDemosColumns + 1));
      list.text(bold, word, panel.x + 14 * s, panel.y + tall * 0.5f + word * 0.36f, "COLUMNS",
                style.text_dim);
      for (const ListColumnRow& c : columns().rows()) {
        const ui::Rect cell{panel.x + 6 * s, panel.y + tall * static_cast<float>(cells.size() + 1),
                            panel.w - 12 * s, tall - 4 * s};
        const bool on = static_cast<int>(cells.size()) == columns().selected();
        cells.push_back(cell);
        if (on) list.rect(cell, style.accent, style.radius * s);
        const ui::Color ink = on ? style.text_focus : c.shown ? style.text : style.text_dim;
        list.text(small, word, cell.x + 8 * s, k.base(cell),
                  upper(std::string(columns().name(c.column))), ink);
        const bool fits_in = std::ranges::find(across, c.column, &Column::what) != across.end();
        if (!c.shown || !fits_in)
          list.text(small, word, cell.right() - 8 * s, k.base(cell), c.shown ? "NO ROOM" : "HIDDEN",
                    ink, ui::Align::right);
      }
    } else if (in_panel()) {
      picks_panel(k, panel, std::min(row_h, panel.h / 4), *this, cells);
    } else {
      draw_map(list, panel, 0.45f, style.radius * s);
      board_panel(k, panel, *b, *selection());
      buttons.push_back({panel, DemosPress::board});
    }
  }
  std::string foot_keys;
  for (const std::string& key : keys(portrait))
    foot_keys += (foot_keys.empty() ? "" : "   ") + upper(key);
  foot(about(), foot_keys);
  if (top + row_h > list_bottom)
    problems.push_back("no row fits under the search at " + std::to_string(width) + "x" +
                       std::to_string(height));
  set_boxes(std::move(cells), std::move(buttons), std::move(problems));
}

}  // namespace shooters_edge::menu
