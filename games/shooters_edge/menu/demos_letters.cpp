// DEMOS over the whole window in a game's letters (demos_letters.hpp): everything stands on lines
// of `pitch` px and columns of a letter, so the list grows with the window instead of its letters.
//
// ge:summary Lays out DEMOS, its folders and its board over the whole window in letter cells
// ge:keywords menu demos full-screen letters layout columns board-panel teams folders footer-keys
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/demos_letters.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::replay::RecordingFacts;

constexpr int kBeside = 74;  // letters across from which the board stands beside the list

std::string cut(std::string s, size_t n) {
  if (s.size() <= n) return s;
  s.resize(n);
  if (n > 4) s[n - 1] = s[n - 2] = '.';
  return s;
}

// "one vs two" in `n` letters: the longer name gives way first, so that both are told.
std::string cut_who(const std::string& s, size_t n) {
  constexpr std::string_view kVs = " vs ";
  const size_t at = s.find(kVs);
  if (s.size() <= n || at == std::string::npos || n < 14) return cut(s, n);
  const std::string a = s.substr(0, at), b = s.substr(at + kVs.size());
  const size_t room = n - kVs.size(), half = room / 2;
  const size_t for_a = b.size() <= half ? room - b.size() : std::min(a.size(), room - half);
  return cut(a, for_a) + std::string(kVs) + cut(b, room - std::min(a.size(), for_a));
}

// The end of a text too long: what was typed last, a folder's own name.
std::string tail(std::string s, size_t n) {
  if (s.size() <= n) return s;
  s.erase(0, s.size() - n);
  if (n > 4) s[0] = s[1] = '.';
  return s;
}

std::string right(const std::string& s, size_t n) {
  return s.size() >= n ? s : std::string(n - s.size(), ' ') + s;
}

// `keys` packed into lines of at most `n` letters.
std::vector<std::string> packed(std::initializer_list<const char*> keys, size_t n) {
  std::vector<std::string> out(1);
  for (const std::string key : keys) {
    if (!out.back().empty() && out.back().size() + 3 + key.size() > n) out.emplace_back();
    if (!out.back().empty()) out.back() += "   ";
    out.back() += key;
  }
  return out;
}

struct Sheet {
  ui::DrawList& list;
  const DemosLetters& k;
  float left = 0, right = 0;  // px

  size_t chars(float px) const { return static_cast<size_t>(std::max(0.0f, px / k.w + 0.01f)); }
  float wide(size_t n) const { return k.w * static_cast<float>(n); }
  void put(const std::string& s, float x, float y, DemosInk ink) const { k.text(s, x, y, ink); }
  void to_right(const std::string& s, float x, float y, DemosInk ink) const {
    put(s, x - wide(s.size()), y, ink);
  }
  void middle(const std::string& s, float y, DemosInk ink) const {
    put(s, std::floor((left + right - wide(s.size())) / 2), y, ink);
  }
};

// One line of a board: a player's, a team's total, or the head.
std::string score_line(const Sheet& s, const ScoreRow& r, size_t n) {
  const std::string name = s.k.plain(r.name);
  if (r.spectator) return cut("      watching " + name, n);
  return cut(right(std::to_string(r.score), 5) + right(std::to_string(r.ping_ms), 5) +
                 right(std::to_string(r.minutes), 5) + " " + name,
             n);
}

struct BoardLine {
  std::string words;
  DemosInk ink = DemosInk::value;
};

// The board as lines of `n` letters: each team's total with its players under it, else every
// player, the best first; those who watched last.
std::vector<BoardLine> board_lines(const Sheet& s, const Scoreboard& b, const RecordingFacts& f,
                                   size_t n) {
  std::vector<BoardLine> out;
  const std::vector<size_t> order = score_order(b);
  std::vector<bool> told(b.rows.size(), false);
  if (f.teamplay)
    for (const ge::replay::RecordedTeam& team : f.teams) {
      if (!out.empty()) out.push_back({});
      out.push_back({cut(right(std::to_string(team.score), 5) + " " + s.k.plain(team.name), n),
                     DemosInk::lit});
      for (const size_t i : order) {
        if (b.rows[i].spectator || b.rows[i].team != team.name) continue;
        told[i] = true;
        out.push_back({score_line(s, b.rows[i], n), DemosInk::value});
      }
    }
  bool apart = !out.empty();
  for (const size_t i : order) {
    if (told[i]) continue;
    if (std::exchange(apart, false)) out.push_back({});
    out.push_back(
        {score_line(s, b.rows[i], n), b.rows[i].spectator ? DemosInk::faded : DemosInk::value});
  }
  return out;
}

// The selected recording in `box`: what was played, then its board, as many lines as fit.
void board_panel(const Sheet& s, const ui::Rect& box, const Scoreboard& b,
                 const RecordingFacts& f) {
  const DemosLetters& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + k.w, end = box.bottom() - k.pitch;
  const size_t n = s.chars(box.w - 2 * k.w);
  float y = box.y + k.pitch * 0.5f;
  s.put(cut(k.plain(played_on(f)), n), x, y, DemosInk::lit);
  y += k.pitch * 1.5f;
  s.put(cut(k.plain("score ping time name"), n), x, y, DemosInk::label);
  y += k.pitch * 1.25f;
  const std::vector<BoardLine> lines = board_lines(s, b, f, n);
  for (size_t i = 0; i < lines.size() && y <= end; i++, y += k.pitch) {
    if (y + k.pitch > end && i + 1 < lines.size()) {
      const auto left = std::count_if(lines.begin() + static_cast<std::ptrdiff_t>(i), lines.end(),
                                      [](const BoardLine& l) { return !l.words.empty(); });
      s.put(cut(k.plain("and " + std::to_string(left) + " more"), n), x, y, DemosInk::faded);
      return;
    }
    s.put(k.plain(lines[i].words), x, y, lines[i].ink);
  }
}

// A column of the list: what it tells, its letters across, and the letter it starts at.
struct Column {
  DemosColumn what = DemosColumn::who;
  size_t n = 0, at = 0;
};

// `columns` placed on a line of `chars` letters, a letter between them: those that do not fit left
// out, who played cut to what the others leave.
void place_columns(std::vector<Column>& columns, size_t chars) {
  constexpr size_t kWhoLeast = 14;
  const auto taken = [&] {
    size_t n = 0;
    for (const Column& c : columns)
      n += 1 + (c.what == DemosColumn::who ? std::min(c.n, kWhoLeast) : c.n);
    return n;
  };
  for (const DemosColumn less : {DemosColumn::mode, DemosColumn::date})
    if (taken() > chars + 1 && columns.size() > 1)
      std::erase_if(columns, [&](const Column& c) { return c.what == less; });
  size_t others = 0;
  for (const Column& c : columns)
    if (c.what != DemosColumn::who) others += c.n + 1;
  size_t at = 0;
  for (Column& c : columns) {
    if (c.what == DemosColumn::who) c.n = std::min(c.n, chars > others ? chars - others : 1);
    c.at = at;
    at += c.n + 1;
  }
}

// The columns being arranged, where the board stands otherwise.
void columns_panel(const Sheet& s, const ui::Rect& box, DemosPage& page,
                   const std::vector<Column>& placed, std::vector<ui::Rect>& cells) {
  const DemosLetters& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + 2.5f * k.w;
  float y = box.y + k.pitch * 0.5f;
  s.put(k.plain("columns"), x, y, DemosInk::label);
  y += k.pitch * 1.75f;
  for (const DemosColumnRow& c : page.columns()) {
    const bool on = static_cast<int>(cells.size()) == page.column_selected();
    const ui::Rect row{box.x + k.w, y - (k.pitch - k.h) / 2, box.w - 2 * k.w, k.pitch};
    if (on) k.mark(row, x);
    cells.push_back(row);
    s.put(k.plain(demos_column_name(c.column)), x, y,
          on        ? DemosInk::lit
          : c.shown ? DemosInk::value
                    : DemosInk::faded);
    const bool fits = std::ranges::find(placed, c.column, &Column::what) != placed.end();
    if (!c.shown || !fits)
      s.to_right(k.plain(c.shown ? "no room" : "hidden"), row.right() - k.w, y, DemosInk::faded);
    y += k.pitch;
  }
}

// The board over the whole window: UP and DOWN when it has more lines than fit.
void whole_board(const Sheet& s, DemosPage& page, int height) {
  const DemosLetters& k = s.k;
  const RecordingFacts& f = *page.selection();
  const size_t across = s.chars(s.right - s.left);
  float y = k.pitch * 1.5f;
  s.middle(cut(k.plain(played_on(f)), across), y, DemosInk::lit);
  s.middle(cut(k.plain(page.about()), across), y += k.pitch * 1.25f, DemosInk::label);
  size_t n = 24;
  for (const BoardLine& l : board_lines(s, *page.board(), f, std::min<size_t>(across, 60)))
    n = std::max(n, l.words.size());
  const float x = std::floor((s.left + s.right - s.wide(n)) / 2);
  s.put(k.plain("score ping time name"), x, y += k.pitch * 2, DemosInk::label);
  y += k.pitch * 1.5f;
  const std::vector<BoardLine> lines = board_lines(s, *page.board(), f, n);
  const float keys = static_cast<float>(height) - k.pitch * 1.75f;
  const int fits = std::max(1, static_cast<int>((keys - k.pitch * 0.5f - y) / k.pitch));
  const int all = static_cast<int>(lines.size()), first = page.board_row(fits, all);
  for (int i = first; i < all && i < first + fits; i++, y += k.pitch)
    s.put(k.plain(lines[static_cast<size_t>(i)].words), x, y, lines[static_cast<size_t>(i)].ink);
  s.middle(k.plain(all > fits ? "up/down more   space closes   enter plays"
                              : "space or esc closes   enter plays"),
           keys, DemosInk::label);
}

}  // namespace

void draw_demos_letters(ui::DrawList& list, DemosPage& page, const DemosLetters& k, int width,
                        int height, double t, std::vector<DemosButton> more) {
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float margin = std::floor(2.5f * k.w);
  const Sheet s{list, k, margin, w - margin};
  if (page.board_up()) {
    whole_board(s, page, height);
    page.set_boxes({}, {}, {});
    return;
  }
  std::vector<ui::Rect> cells;
  std::vector<DemosButton> buttons = std::move(more);
  std::vector<std::string> problems;
  const float inner = s.right - s.left;
  const size_t across = s.chars(inner);
  const int picked = page.selected();
  const bool typing = !page.in_folders() && picked == DemosPage::kSearch;
  // A row's box from `x`, marked when it is the selected one.
  const auto row_box = [&](float x, float y, float wide, bool on) {
    const ui::Rect r{x - 1.5f * k.w, y - (k.pitch - k.h) / 2, wide + 2 * k.w, k.pitch};
    if (on) k.mark(r, x);
    return r;
  };

  // The title, and the foot: what the selected one is, or what the page has to say, over the keys.
  float y = std::floor(k.pitch * 0.75f);
  k.title(page.in_folders() ? "FOLDERS" : "DEMOS", s.left, y);
  const bool sided = k.foot_side > 0 && inner - 2 * k.foot_side >= s.wide(40);
  const float foot_w = sided ? w - 2 * std::max(k.foot_side + k.w, s.left) : inner;
  const float foot_x = std::floor((w - foot_w) / 2);
  const size_t foot_n = s.chars(foot_w);
  std::vector<std::string> keys;
  if (page.in_folders()) {
    const DemoFolder& at = page.folders()[static_cast<size_t>(picked)];
    keys = at.path.empty() ? packed({"enter adds a folder", "esc back"}, foot_n)
           : at.own        ? packed({"the game's own folder", "esc back"}, foot_n)
                           : packed({"enter changes", "del removes", "esc back"}, foot_n);
  } else if (page.in_columns()) {
    keys = packed({"left/right moves it", "enter hides or shows it", "esc done"}, foot_n);
  } else if (typing) {
    keys = packed({"enter to the list", "esc clears"}, foot_n);
  } else if (page.video_saved()) {
    keys = packed({"enter plays", "space scores", "f search", "o order", "c columns", "v video",
                   "e show video", "esc back"},
                  foot_n);
  } else {
    keys = packed({"enter plays", "space scores", "f search", "o order", "c columns",
                   "v save video", "esc back"},
                  foot_n);
  }
  const float foot =
      std::floor(h - (sided ? 0 : k.foot_h) - k.pitch * (static_cast<float>(keys.size()) + 1.75f));
  const auto at_foot = [&](const std::string& words, float line, DemosInk ink) {
    const std::string word = cut(k.plain(words), foot_n);
    s.put(word, k.centred ? std::floor((w - s.wide(word.size())) / 2) : foot_x,
          foot + k.pitch * line, ink);
  };
  if (!page.note().empty())
    at_foot(page.note(), 0, DemosInk::lit);
  else
    at_foot(page.in_folders() ? "Every demo in these folders and the ones inside them is listed."
                              : page.about(),
            0, DemosInk::value);
  for (size_t i = 0; i < keys.size(); i++)
    at_foot(keys[i], 1.25f + static_cast<float>(i), DemosInk::label);

  y += k.title_h + k.pitch * 0.75f;
  const float bottom = foot - k.pitch * 0.75f;
  if (page.in_folders()) {
    const float tall = 2.5f * k.pitch;
    const int fits = std::max(1, static_cast<int>((bottom - y) / tall));
    const int first = page.first_row(fits);
    for (int r = first; r < page.count() && r < first + fits; r++, y += tall) {
      const DemoFolder& f = page.folders()[static_cast<size_t>(r)];
      ui::Rect box = row_box(s.left, y, inner, r == picked);
      box.h += k.pitch;
      cells.push_back(box);
      s.put(cut(k.plain(f.name), across), s.left, y, r == picked ? DemosInk::lit : DemosInk::value);
      if (!f.path.empty())
        s.put(tail(k.plain(f.path), across), s.left, y + k.pitch, DemosInk::faded);
    }
    page.set_boxes(std::move(cells), std::move(buttons), std::move(problems));
    return;
  }

  // The state on the title's line; the search, then SELECT FOLDER and the place at its right, or
  // under it where the window is narrow.
  const bool beside = across >= kBeside;
  s.to_right(k.plain(page.state_words()), s.right, y - k.pitch * 0.75f - k.h, DemosInk::label);
  const std::string place = "< " + cut(k.plain(page.place_name()), 20) + " >";
  const std::string folder = k.plain("select folder");
  const float tools_w = s.wide(folder.size() + 3 + place.size());
  const float find_w = beside ? inner - tools_w - s.wide(3) : inner;
  buttons.push_back({row_box(s.left, y, find_w, typing), DemosPress::search});
  s.put(k.plain("search:"), s.left, y, typing ? DemosInk::lit : DemosInk::label);
  const float words_x = s.left + s.wide(8);
  const size_t words_n = s.chars(find_w) - 9;
  if (page.search().empty() && !typing)
    s.put(cut(k.plain("map, player, team, score or date"), words_n), words_x, y, DemosInk::faded);
  else
    s.put(tail(k.plain(page.search()), words_n) +
              (typing && (static_cast<int>(std::floor(t * 4)) & 1) == 0 ? k.caret : ""),
          words_x, y, DemosInk::value);
  if (!beside) y += k.pitch * 1.25f;
  const float tools_x = beside ? s.right - tools_w : s.left;
  const bool on_folders = picked == DemosPage::kFolders;
  buttons.push_back({row_box(tools_x, y, s.wide(folder.size()), on_folders), DemosPress::folders});
  s.put(folder, tools_x, y, on_folders ? DemosInk::lit : DemosInk::label);
  const float place_w = s.wide(place.size()), place_x = s.right - place_w;
  s.put(place, place_x, y, DemosInk::value);
  buttons.push_back({{place_x, y, place_w / 2, k.pitch}, DemosPress::prev_place});
  buttons.push_back({{place_x + place_w / 2, y, place_w / 2, k.pitch}, DemosPress::next_place});

  // The list and the board's room beside or under it.
  const float top = y + k.pitch * 1.75f;
  const size_t board_n = beside ? std::clamp<size_t>(across * 38 / 100, 30, 46) : across;
  const float side = beside ? s.wide(board_n) : 0;
  const float list_w = beside ? s.wide(across - board_n - 2) : inner;
  const size_t chars = s.chars(list_w);
  const float rows_top = top + k.pitch * 1.25f;
  float under = beside ? 0 : std::floor((bottom - top) * 0.42f);
  // In the smallest windows the list has it all: SPACE still shows the board.
  if (!page.in_columns() && rows_top + 5.25f * k.pitch > bottom - under) under = 0;
  const float rows_end = bottom - under - k.pitch * 1.25f;  // the range's line under them
  const int fits = std::max(1, static_cast<int>((rows_end - rows_top) / k.pitch));
  if (!page.in_columns() && rows_top + 4 * k.pitch > rows_end)
    problems.push_back("fewer than four demos fit at " + std::to_string(width) + "x" +
                       std::to_string(height));
  const int first = page.first_row(fits);
  const int last = std::min(page.count(), first + fits);
  // The player's columns as wide as what is in view; who played has the rest. Where they do not
  // all fit, the mode goes first, then the date.
  std::vector<Column> columns;
  for (const DemosColumnRow& c : page.columns())
    if (c.shown) columns.push_back({c.column, demos_column_name(c.column).size(), 0});
  for (int r = first; r < last; r++) {
    const DemoLine d = page.line(r);
    for (Column& c : columns)
      if (!d.map.empty() || c.what == DemosColumn::date)
        c.n = std::max(
            c.n, std::min(demos_cell(d, c.what).size(),
                          c.what == DemosColumn::who ? chars : std::max<size_t>(10, chars / 5)));
  }
  place_columns(columns, chars);
  const auto x_of = [&](const Column& c) { return s.left + s.wide(c.at); };
  if (page.count() > 0) {
    for (const Column& c : columns)
      s.put(k.plain(demos_column_name(c.what)), x_of(c), top, DemosInk::label);
    if (!page.in_columns())
      buttons.push_back({{s.left, top, list_w, k.pitch}, DemosPress::columns});
  }
  y = rows_top;
  for (int r = first; r < last; r++, y += k.pitch) {
    const DemoLine d = page.line(r);
    const bool on = r == picked;
    const ui::Rect box = row_box(s.left, y, list_w, on);
    if (!page.in_columns()) cells.push_back(box);
    const DemosInk ink = on ? DemosInk::lit : d.refused ? DemosInk::faded : DemosInk::value;
    bool named = false;
    for (size_t i = 0; i < columns.size(); i++) {
      const Column& c = columns[i];
      if (d.map.empty() && c.what != DemosColumn::date) {  // a file's name over the empty ones
        size_t to = i + 1;
        while (to < columns.size() && columns[to].what != DemosColumn::date) to++;
        const size_t end = to < columns.size() ? columns[to].at - 1 : chars;
        if (!std::exchange(named, true)) s.put(cut(k.plain(d.ended), end - c.at), x_of(c), y, ink);
        continue;
      }
      const bool loud = c.what == DemosColumn::who || c.what == DemosColumn::score;
      const std::string words = k.plain(demos_cell(d, c.what));
      s.put(c.what == DemosColumn::who ? cut_who(words, c.n) : cut(words, c.n), x_of(c), y,
            on || loud                    ? ink
            : c.what == DemosColumn::date ? DemosInk::faded
                                          : DemosInk::label);
    }
  }
  if (page.count() == 0) {
    const bool all = page.search().empty();
    s.put(k.plain(all ? "No demos here yet." : "No demo matches."), s.left, rows_top,
          DemosInk::value);
    s.put(cut(k.plain(all ? "SELECT FOLDER adds the folders yours are in."
                          : "Fewer words find more; ESC clears them."),
              across),
          s.left, rows_top + 1.5f * k.pitch, DemosInk::label);
  }
  s.to_right(k.plain(page.range_words(first, fits)), s.left + list_w, rows_end + k.pitch * 0.25f,
             DemosInk::faded);
  const Scoreboard* b = page.board();
  if (page.in_columns() || b != nullptr) {
    const ui::Rect panel = beside ? ui::Rect{s.right - side, top - k.pitch * 0.5f, side + k.w,
                                             bottom - top + k.pitch * 0.5f}
                                  : ui::Rect{s.left - k.w, bottom - under, inner + 2 * k.w, under};
    if (page.in_columns()) {
      columns_panel(s, panel, page, columns, cells);
    } else if (panel.h > 0) {
      board_panel(s, panel, *b, *page.selection());
      buttons.push_back({panel, DemosPress::board});
    }
  }
  page.set_boxes(std::move(cells), std::move(buttons), std::move(problems));
}

}  // namespace shooters_edge::menu
