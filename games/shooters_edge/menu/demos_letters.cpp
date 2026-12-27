// DEMOS over the whole window in a game's letters (demos_letters.hpp): everything stands on lines
// of `pitch` px and columns of a letter, so the list grows with the window instead of its letters.
//
// ge:summary Lays out DEMOS, its folders and its board over the whole window in letter cells
// ge:keywords menu demos full-screen letters layout columns board-panel teams folders footer-keys
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/demos_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooter/match_timeline.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::replay::RecordingFacts;

constexpr size_t kFewKeys = 60;  // letters across under which the foot tells the main keys alone

// "one vs two" in `n` letters: the longer name gives way first, so that both are told.
std::string cut_who(const std::string& s, size_t n) {
  constexpr std::string_view kVs = " vs ";
  const size_t at = s.find(kVs);
  if (s.size() <= n || at == std::string::npos || n < 14) return cut_text(s, n);
  const std::string a = s.substr(0, at), b = s.substr(at + kVs.size());
  const size_t room = n - kVs.size(), half = room / 2;
  const size_t for_a = b.size() <= half ? room - b.size() : std::min(a.size(), room - half);
  return cut_text(a, for_a) + std::string(kVs) + cut_text(b, room - std::min(a.size(), for_a));
}

// One line of a board: a player's, a team's total, or the head.
std::string score_line(const LetterSheet& s, const ScoreRow& r, size_t n) {
  const std::string name = s.k.plain(r.name);
  if (r.spectator) return cut_text("      watching " + name, n);
  return cut_text(pad_left(std::to_string(r.score), 5) + pad_left(std::to_string(r.ping_ms), 5) +
                      pad_left(std::to_string(r.minutes), 5) + " " + name,
                  n);
}

struct BoardLine {
  std::string words;
  LetterInk ink = LetterInk::value;
};

// The board as lines of `n` letters: each team's total with its players under it, else every
// player, the best first; those who watched last.
std::vector<BoardLine> board_lines(const LetterSheet& s, const Scoreboard& b,
                                   const RecordingFacts& f, size_t n) {
  std::vector<BoardLine> out;
  const std::vector<size_t> order = score_order(b);
  std::vector<bool> told(b.rows.size(), false);
  if (f.teamplay)
    for (const ge::replay::RecordedTeam& team : f.teams) {
      if (!out.empty()) out.push_back({});
      out.push_back(
          {cut_text(pad_left(std::to_string(team.score), 5) + " " + s.k.plain(team.name), n),
           LetterInk::lit});
      for (const size_t i : order) {
        if (b.rows[i].spectator || b.rows[i].team != team.name) continue;
        told[i] = true;
        out.push_back({score_line(s, b.rows[i], n), LetterInk::value});
      }
    }
  bool apart = !out.empty();
  for (const size_t i : order) {
    if (told[i]) continue;
    if (std::exchange(apart, false)) out.push_back({});
    out.push_back(
        {score_line(s, b.rows[i], n), b.rows[i].spectator ? LetterInk::faded : LetterInk::value});
  }
  return out;
}

// The selected recording in `box`: what was played, then its board, as many lines as fit.
void board_panel(const LetterSheet& s, const ui::Rect& box, const Scoreboard& b,
                 const RecordingFacts& f) {
  const LetterKit& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + k.w, end = box.bottom() - k.pitch;
  const size_t n = s.chars(box.w - 2 * k.w);
  float y = box.y + k.pitch * 0.5f;
  s.put(cut_text(k.plain(played_on(f)), n), x, y, LetterInk::lit);
  y += k.pitch * 1.5f;
  s.put(cut_text(k.plain("score ping time name"), n), x, y, LetterInk::label);
  y += k.pitch * 1.25f;
  const std::vector<BoardLine> lines = board_lines(s, b, f, n);
  for (size_t i = 0; i < lines.size() && y <= end; i++, y += k.pitch) {
    if (y + k.pitch > end && i + 1 < lines.size()) {
      const auto left = std::count_if(lines.begin() + static_cast<std::ptrdiff_t>(i), lines.end(),
                                      [](const BoardLine& l) { return !l.words.empty(); });
      s.put(cut_text(k.plain("and " + std::to_string(left) + " more"), n), x, y, LetterInk::faded);
      return;
    }
    s.put(k.plain(lines[i].words), x, y, lines[i].ink);
  }
}

// The selected recording's moments or players, where the board stands otherwise.
void picks_panel(const LetterSheet& s, const ui::Rect& box, DemosPage& page,
                 std::vector<ui::Rect>& cells) {
  const LetterKit& k = s.k;
  s.list.rect(box, ui::hex(0x000000, 0.45f));
  const float x = box.x + 2.5f * k.w, end = box.bottom() - k.pitch * 0.5f;
  const size_t n = s.chars(box.right() - k.w - x);
  float y = box.y + k.pitch * 0.5f;
  s.put(cut_text(k.plain(page.panel_title()), n), x, y, LetterInk::label);
  y += k.pitch * 1.5f;
  const std::vector<DemosPanelRow>& rows = page.panel_rows();
  if (const std::string note = page.panel_note(); !note.empty())
    s.put(cut_text(k.plain(note), n), x, y, LetterInk::faded);
  if (const ge::shooter::MatchStory* m = page.timeline(); m != nullptr && end - y > 14 * k.pitch) {
    float at = x;
    for (size_t i = 0; i < m->sides.size(); i++) {  // whose line is whose
      const std::string words =
          k.plain(m->sides[i].name) + " " + std::to_string(m->sides[i].scores.back().score);
      if (at + s.wide(words.size() + 2) > x + s.wide(n)) break;
      s.list.rect({at, y, k.w, k.h}, ge::shooter::side_color(*m, i));
      s.put(words, at + 1.5f * k.w, y, LetterInk::value);
      at += s.wide(words.size() + 3);
    }
    y += k.pitch * 1.5f;
    const float tall = std::floor(std::min(9 * k.pitch, (end - y) * 0.35f));
    page.draw_match(s.list, {x, y, s.wide(n), tall}, std::max(1.0f, std::floor(k.h / 8)));
    y += tall + k.pitch;
  }
  const int fits = std::max(1, static_cast<int>((end - y) / k.pitch));
  const int first = page.panel_row(fits);
  for (int i = first; i < static_cast<int>(rows.size()) && i < first + fits; i++, y += k.pitch) {
    const DemosPanelRow& r = rows[static_cast<size_t>(i)];
    const bool on = i == page.panel_selected();
    const ui::Rect row{box.x + k.w, y - (k.pitch - k.h) / 2, box.w - 2 * k.w, k.pitch};
    if (on) k.mark(row, x);
    cells.push_back(row);
    s.put(pad_left(r.at, 5), x, y, on ? LetterInk::lit : LetterInk::faded);
    const std::string words = k.plain(r.words), who = k.plain(r.who);
    const size_t room = n > 6 ? n - 6 : 0;
    const size_t for_who =
        who.empty() || words.size() + 1 >= room ? 0 : std::min(who.size(), room - words.size() - 1);
    s.put(cut_text(words, room), x + s.wide(6), y, on ? LetterInk::lit : LetterInk::value);
    if (for_who > 2 || for_who == who.size())
      s.to_right(cut_text(who, for_who), x + s.wide(n), y, LetterInk::label);
  }
}

// The board over the whole window: UP and DOWN when it has more lines than fit.
void whole_board(const LetterSheet& s, DemosPage& page, int height) {
  const LetterKit& k = s.k;
  const RecordingFacts& f = *page.selection();
  const size_t across = s.chars(s.right - s.left);
  float y = k.pitch * 1.5f;
  s.middle(cut_text(k.plain(played_on(f)), across), y, LetterInk::lit);
  s.middle(cut_text(k.plain(page.about()), across), y += k.pitch * 1.25f, LetterInk::label);
  size_t n = 24;
  for (const BoardLine& l : board_lines(s, *page.board(), f, std::min<size_t>(across, 60)))
    n = std::max(n, l.words.size());
  const float x = std::floor((s.left + s.right - s.wide(n)) / 2);
  s.put(k.plain("score ping time name"), x, y += k.pitch * 2, LetterInk::label);
  y += k.pitch * 1.5f;
  const std::vector<BoardLine> lines = board_lines(s, *page.board(), f, n);
  const float keys = static_cast<float>(height) - k.pitch * 1.75f;
  const int fits = std::max(1, static_cast<int>((keys - k.pitch * 0.5f - y) / k.pitch));
  const int all = static_cast<int>(lines.size()), first = page.board_row(fits, all);
  for (int i = first; i < all && i < first + fits; i++, y += k.pitch)
    s.put(k.plain(lines[static_cast<size_t>(i)].words), x, y, lines[static_cast<size_t>(i)].ink);
  s.middle(k.plain(all > fits ? "up/down more   space closes   enter plays"
                              : "space or esc closes   enter plays"),
           keys, LetterInk::label);
}

}  // namespace

void draw_demos_letters(ui::DrawList& list, DemosPage& page, const LetterKit& k, int width,
                        int height, double t, std::vector<DemosButton> more) {
  const LetterSheet s(list, k, width, height);
  if (page.board_up()) {
    page.draw_map(list, {0, 0, static_cast<float>(width), static_cast<float>(height)},
                  DemosPage::kBoardDark, 0);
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
  const bool typing = page.typing();
  // The title, and the foot: what the selected one is, or what the page has to say, over the keys.
  float y = s.title(page.in_folders() ? "FOLDERS" : "DEMOS");
  const std::vector<std::string> told = page.keys(across < kFewKeys);
  const std::vector<std::string_view> keys(told.begin(), told.end());
  const bool news = !page.note().empty();
  const float foot =
      s.foot(news                ? page.note()
             : page.in_folders() ? "Every demo in these folders and the ones inside them is listed."
                                 : page.about(),
             news, keys);

  const float bottom = foot - k.pitch * 0.75f;
  if (page.in_folders()) {
    const float tall = 2.5f * k.pitch;
    const int fits = std::max(1, static_cast<int>((bottom - y) / tall));
    const int first = page.first_row(fits);
    for (int r = first; r < page.count() && r < first + fits; r++, y += tall) {
      const DemoFolder& f = page.folders()[static_cast<size_t>(r)];
      ui::Rect box = s.row(s.left, y, inner, r == picked);
      box.h += k.pitch;
      cells.push_back(box);
      s.put(cut_text(k.plain(f.name), across), s.left, y,
            r == picked ? LetterInk::lit : LetterInk::value);
      if (!f.path.empty())
        s.put(cut_front(k.plain(f.path), across), s.left, y + k.pitch, LetterInk::faded);
    }
    page.set_boxes(std::move(cells), std::move(buttons), std::move(problems));
    return;
  }

  // The state on the title's line; the search, then SELECT FOLDER and the place at its right, or
  // under it where the window is narrow.
  const bool beside = s.beside();
  s.to_right(k.plain(page.state_words()), s.right, y - k.pitch * 0.75f - k.h, LetterInk::label);
  const std::string place = "< " + cut_text(k.plain(page.place_name()), 20) + " >";
  const std::string folder = k.plain("select folder");
  const float tools_w = s.wide(folder.size() + 3 + place.size());
  const float find_w = beside ? inner - tools_w - s.wide(3) : inner;
  buttons.push_back({s.row(s.left, y, find_w, typing), DemosPress::search});
  const std::string label = page.typed_label() + ":";
  s.put(k.plain(label), s.left, y, typing ? LetterInk::lit : LetterInk::label);
  const float words_x = s.left + s.wide(label.size() + 1);
  const size_t words_n = s.chars(find_w) - label.size() - 2;
  if (page.typed().empty() && !typing)
    s.put(cut_text(k.plain("map, player, team, score or date"), words_n), words_x, y,
          LetterInk::faded);
  else
    s.put(cut_front(k.plain(page.typed()), words_n) +
              (typing && (static_cast<int>(std::floor(t * 4)) & 1) == 0 ? k.caret : ""),
          words_x, y, LetterInk::value);
  if (!beside) y += k.pitch * 1.25f;
  const float tools_x = beside ? s.right - tools_w : s.left;
  const bool on_folders = picked == DemosPage::kFolders;
  buttons.push_back({s.row(tools_x, y, s.wide(folder.size()), on_folders), DemosPress::folders});
  s.put(folder, tools_x, y, on_folders ? LetterInk::lit : LetterInk::label);
  const float place_w = s.wide(place.size()), place_x = s.right - place_w;
  s.put(place, place_x, y, LetterInk::value);
  buttons.push_back({{place_x, y, place_w / 2, k.pitch}, DemosPress::prev_place});
  buttons.push_back({{place_x + place_w / 2, y, place_w / 2, k.pitch}, DemosPress::next_place});

  // The list and the board's room beside or under it.
  const float top = y + k.pitch * 1.75f;
  const bool panel_up = page.in_columns() || page.in_panel();
  const ListRoom room = s.room(top, bottom, panel_up);
  if (!panel_up && room.fits < 4)
    problems.push_back("fewer than four demos fit at " + std::to_string(width) + "x" +
                       std::to_string(height));
  const int first = page.first_row(room.fits);
  const int last = std::min(page.count(), first + room.fits);
  // The player's columns as wide as what is in view; who played has the rest. Where they do not
  // all fit, the mode goes first, then the date.
  std::vector<PlacedColumn> columns;
  for (const ListColumnRow& c : page.columns().rows())
    if (c.shown) columns.push_back({c.column, page.columns().name(c.column).size(), 0});
  for (int r = first; r < last; r++) {
    const DemoLine d = page.line(r);
    for (PlacedColumn& c : columns)
      if (!d.map.empty() || c.column == DemosColumn::date)
        c.n = std::max(
            c.n, std::min(demos_cell(d, c.column).size(),
                          c.column == DemosColumn::who ? room.chars
                                                       : std::max<size_t>(10, room.chars / 5)));
  }
  place_columns(columns, room.chars, DemosColumn::who, 14,
                std::array{+DemosColumn::mode, +DemosColumn::date});
  const auto x_of = [&](const PlacedColumn& c) { return s.left + s.wide(c.at); };
  if (page.count() > 0) {
    for (const PlacedColumn& c : columns)
      s.put(k.plain(page.columns().name(c.column)), x_of(c), top, LetterInk::label);
    if (!panel_up) buttons.push_back({{s.left, top, room.w, k.pitch}, DemosPress::columns});
  }
  y = room.rows;
  for (int r = first; r < last; r++, y += k.pitch) {
    const DemoLine d = page.line(r);
    const bool on = r == picked;
    const ui::Rect box = s.row(s.left, y, room.w, on);
    if (page.series_goes_on(r))  // joined to the next: one series
      list.rect({s.left - k.w * 0.75f, y + k.h / 2, std::max(1.0f, k.w / 8), k.pitch},
                ui::hex(0xffffff, 0.45f));
    if (!panel_up) cells.push_back(box);
    const LetterInk ink = on                       ? LetterInk::lit
                          : d.refused || d.watched ? LetterInk::faded
                                                   : LetterInk::value;
    bool named = false;
    for (size_t i = 0; i < columns.size(); i++) {
      const PlacedColumn& c = columns[i];
      if (d.map.empty() && c.column != DemosColumn::date) {  // a file's name over the empty ones
        size_t to = i + 1;
        while (to < columns.size() && columns[to].column != DemosColumn::date) to++;
        const size_t end = to < columns.size() ? columns[to].at - 1 : room.chars;
        if (!std::exchange(named, true))
          s.put(cut_text(k.plain(d.ended), end - c.at), x_of(c), y, ink);
        continue;
      }
      const bool loud = c.column == DemosColumn::who || c.column == DemosColumn::score;
      const std::string words = k.plain(demos_cell(d, c.column));
      s.put(c.column == DemosColumn::who ? cut_who(words, c.n) : cut_text(words, c.n), x_of(c), y,
            on || loud                      ? ink
            : c.column == DemosColumn::date ? LetterInk::faded
                                            : LetterInk::label);
    }
  }
  if (page.count() == 0) {
    const bool all = page.search().empty();
    s.put(k.plain(all ? "No demos here yet." : "No demo matches."), s.left, room.rows,
          LetterInk::value);
    s.put(cut_text(k.plain(all ? "SELECT FOLDER adds the folders yours are in."
                               : "Fewer words find more; ESC clears them."),
                   across),
          s.left, room.rows + 1.5f * k.pitch, LetterInk::label);
  }
  s.to_right(k.plain(page.range_words(first, room.fits)), s.left + room.w, room.range,
             LetterInk::faded);
  const Scoreboard* b = page.board();
  if (panel_up || b != nullptr) {
    if (page.in_columns()) {
      s.columns_panel(room.panel, page.columns(), columns, cells);
    } else if (page.in_panel()) {
      picks_panel(s, room.panel, page, cells);
    } else if (room.panel.h > 0) {
      page.draw_map(list, room.panel, 0.45f, 0);
      board_panel(s, room.panel, *b, *page.selection());
      buttons.push_back({room.panel, DemosPress::board});
    }
  }
  page.set_boxes(std::move(cells), std::move(buttons), std::move(problems));
}

}  // namespace shooters_edge::menu
