// DEMOS in the loaded classic game's letters (demos_page.hpp): the search and the folder over the
// list, the recordings, the selected one's board under them, its day and server at the foot; and
// the board over the whole screen in those letters, for a game whose look has no board of its own.
//
// ge:summary DEMOS on the classic screen in the game's glyph sheet, with the small and full board
// ge:keywords menu classic demos draw_classic search folders small-board full-board glyph-rows
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/classic_pages.hpp"
#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::classic::plain_text;
using ge::replay::RecordingFacts;

constexpr float kSearchY = kListTop, kFolderY = kListTop + 10, kRowsTop = kListTop + 24;
constexpr int kFits = 8;
constexpr float kBoardTop = kRowsTop + 8 * kFits + 10;
constexpr int kBoardLines = 4;
constexpr float kNoteY = 173, kKeysY = 190;

std::string padded(std::string s, size_t n) {
  s = fit_chars(glyph_safe(s), n);
  s.resize(n, ' ');
  return s;
}

std::string right(const std::string& s, size_t n) {
  return s.size() >= n ? s : std::string(n - s.size(), ' ') + s;
}

// The rows of `b` in two columns: a team each when two teams played, else the best down the left
// then the right.
std::array<std::vector<size_t>, 2> columns_of(const Scoreboard& b, const RecordingFacts& f) {
  std::array<std::vector<size_t>, 2> out;
  const bool sides = f.teamplay && f.teams.size() == 2;
  std::vector<size_t> played;
  for (const size_t i : score_order(b))
    if (!b.rows[i].spectator) played.push_back(i);
  for (size_t k = 0; k < played.size(); k++) {
    const size_t i = played[k];
    const size_t side = sides ? (b.rows[i].team == f.teams[1].name ? 1u : 0u)
                              : (played.size() > 2 ? (2 * k >= played.size() ? 1u : 0u) : k);
    out[std::min<size_t>(side, 1)].push_back(i);
  }
  return out;
}

void small_board(const ClassicPen& pen, const Scoreboard& b, const RecordingFacts& f, float x,
                 size_t chars) {
  const size_t half = (chars - 1) / 2;
  const auto cols = columns_of(b, f);
  const bool sides = f.teamplay && f.teams.size() == 2;
  for (size_t c = 0; c < 2; c++) {
    const float cx = x + pen.art.glyph_width * static_cast<float>(c * (half + 1));
    float y = kBoardTop;
    if (sides) {
      const std::string score = std::to_string(f.teams[c].score);
      pen.text(right(score, 4) + " " + fit_chars(glyph_safe(plain_text(f.teams[c].name)), half - 5),
               cx, y, false);
      y += 9;
    }
    int lines = sides ? kBoardLines : kBoardLines + 1;
    for (const size_t i : cols[c]) {
      if (lines-- == 0) break;
      pen.text(right(std::to_string(b.rows[i].score), 4) + " " +
                   fit_chars(glyph_safe(plain_text(b.rows[i].name)), half - 5),
               cx, y, true);
      y += 8;
    }
  }
}

// The board over the whole screen: what was played over it, the teams, then every player with his
// score, ping and minutes, those who watched last; UP and DOWN when they are more than it holds.
void full_board(const ClassicPen& pen, const Scoreboard& b, const RecordingFacts& f,
                const std::string& about, DemosPage& page) {
  pen.dl.rect({0, 0, static_cast<float>(pen.dl.width()), static_cast<float>(pen.dl.height())},
              ui::hex(0x000000, 0.75f));
  const float gw = pen.art.glyph_width;
  const auto wide = static_cast<size_t>(320 / gw);
  const auto centred = [&](const std::string& s, float y, bool alt) {
    const std::string t = fit_chars(glyph_safe(s), wide);
    pen.text(t, std::floor((320 - gw * static_cast<float>(t.size())) / 2), y, alt);
  };
  centred(played_on(f), 8, false);
  centred(about, 18, true);
  float y = 32;
  if (f.teamplay)
    for (const auto& t : f.teams) {
      if (y > 56) break;
      centred(plain_text(t.name) + "  " + std::to_string(t.score), y, false);
      y += 9;
    }
  y += 5;
  const size_t name = f.teamplay ? 16 : 20;
  const std::string head = "score ping time " + padded("name", name) + (f.teamplay ? " team" : "");
  const float x = std::floor((320 - gw * static_cast<float>(head.size())) / 2);
  pen.text(head, x, y, false);
  y += 10;
  const std::vector<size_t> order = score_order(b);
  const auto lines = static_cast<size_t>((184 - y) / 8);
  const auto first =
      static_cast<size_t>(page.board_row(static_cast<int>(lines), static_cast<int>(order.size())));
  for (size_t k = first; k < order.size() && k < first + lines; k++, y += 8) {
    const ScoreRow& r = b.rows[order[k]];
    std::string row = r.spectator ? " watching       "
                                  : right(std::to_string(r.score), 5) +
                                        right(std::to_string(r.ping_ms), 5) +
                                        right(std::to_string(r.minutes), 5) + " ";
    row += padded(plain_text(r.name), name);
    if (f.teamplay && !r.spectator) row += " " + fit_chars(glyph_safe(plain_text(r.team)), 4);
    pen.text(row, x, y, !r.spectator);
  }
  centred(order.size() > lines ? "up/down more  space closes  enter plays"
                               : "space or esc closes  enter plays",
          kKeysY, true);
}

}  // namespace

void DemosPage::draw_classic(ui::DrawList& list, const ClassicArt& art, int width, int height,
                             double t) {
  std::vector<ui::Rect> cells;
  std::vector<DemosButton> buttons;
  std::vector<std::string> problems;
  const ClassicLayout l = classic_screen(art, width, height);
  const ClassicPen pen{list, art, l};
  if (board_up()) {
    // The game's own board while it holds every player: those past its last line would be lost.
    const int held = board()->teamplay ? 12 : 14;
    const auto played =
        std::ranges::count_if(board()->rows, [](const ScoreRow& r) { return !r.spectator; });
    if (art.pages != nullptr && art.pages->board != nullptr && played <= held) {
      list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)},
                ui::hex(0x000000, 0.75f));
      (board()->teamplay ? draw_team_scoreboard : draw_scoreboard)(list, art, width, height,
                                                                   *board(), board_view_);
    } else {
      full_board(pen, *board(), *selection(), about(), *this);
    }
    set_boxes({}, {}, {});
    return;
  }
  classic_list_frame(pen, "demos", "demos", "DEMOS");
  const float x = kListLeft + 8, wide = art.glyph_width;
  const auto chars = static_cast<size_t>((kListRight - x) / wide);
  const auto foot_chars = static_cast<size_t>((kListRight - kFootLeft) / wide);
  const auto text_right = [&](const std::string& s, float y, bool alt) {
    pen.text(s, kListRight - wide * static_cast<float>(s.size()), y, alt);
  };
  const auto button = [&](float bx, float y, float w, DemosPress p) {
    buttons.push_back({pen.at(bx, y, w, 9), p});
  };

  if (in_folders()) {
    pen.text("folders searched for demos", x, kSearchY, false);
    constexpr int kFolderFits = 6;
    const int first = first_row(kFolderFits);
    for (int r = first; r < count() && r < first + kFolderFits; r++) {
      const DemoFolder& f = folders()[static_cast<size_t>(r)];
      const float y = kRowsTop + 18 * static_cast<float>(r - first);
      cells.push_back(pen.at(kListLeft, y, kListRight - kListLeft, 17));
      if (r == selected()) classic_cursor(pen, y, t);
      pen.text(fit_chars(glyph_safe(f.name), chars), x, y, rows_alt(art) != f.path.empty());
      if (!f.path.empty()) pen.text(fit_chars(glyph_safe(f.path), chars, true), x, y + 8, true);
    }
    two_rows(pen, note(), kFootLeft, kNoteY, foot_chars, false);
    const DemoFolder& at = folders()[static_cast<size_t>(selected())];
    pen.text(at.path.empty() ? "enter adds a folder  esc back"
             : at.own        ? "esc back"
                             : "enter changes  del removes  esc back",
             kFootLeft, kKeysY, true);
    set_boxes(std::move(cells), {}, {});
    return;
  }

  // The search and the folder, then the recordings.
  const int first = first_row(kFits);
  const bool typing = selected() == kSearch;
  if (typing) classic_cursor(pen, kSearchY, t);
  const std::string words = glyph_safe(search());
  const bool blink = typing && (static_cast<int>(std::floor(t * 4)) & 1) == 0;
  pen.text("search:", x, kSearchY, rows_alt(art));
  if (words.empty() && !typing)
    pen.text("map, player, date", x + 8 * wide, kSearchY, true, 0.6f);
  else
    pen.text(fit_chars(words, chars - 9, true) + (blink ? "\x0b" : ""), x + 8 * wide, kSearchY,
             false);
  button(kListLeft, kSearchY, kListRight - kListLeft, DemosPress::search);
  if (selected() == kFolders) classic_cursor(pen, kFolderY, t);
  pen.text("select folder", x, kFolderY, rows_alt(art));
  button(kListLeft, kFolderY, 8 + 13 * wide, DemosPress::folders);
  const std::string place = "<" + fit_chars(glyph_safe(place_name()), chars - 16) + ">";
  const float place_w = wide * static_cast<float>(place.size());
  text_right(place, kFolderY, true);
  button(kListRight - place_w, kFolderY, place_w / 2, DemosPress::prev_place);
  button(kListRight - place_w / 2, kFolderY, place_w / 2, DemosPress::next_place);

  // The maps' column no wider than the maps in view, so the scores have what is left.
  size_t map = 3;
  for (int r = first; r < count() && r < first + kFits; r++)
    map = std::clamp(line(r).map.size(), map, size_t{8});
  for (int r = first; r < count() && r < first + kFits; r++) {
    const DemoLine d = line(r);
    const float y = kRowsTop + 8 * static_cast<float>(r - first);
    cells.push_back(pen.at(kListLeft, y, kListRight - kListLeft, 8));
    if (r == selected()) classic_cursor(pen, y, t);
    const float dim = d.refused ? 0.5f : 1.0f;
    if (d.named && d.map.empty()) {
      pen.text(fit_chars(glyph_safe(d.ended), chars), x, y, rows_alt(art), dim);
      continue;
    }
    pen.text(padded(d.map, map), x, y, true, dim);
    pen.text(fit_chars(glyph_safe(d.ended), chars - map - 1),
             x + wide * static_cast<float>(map + 1), y, rows_alt(art), dim);
  }
  if (count() == 0) {
    pen.text(search().empty() ? "No demos here yet." : "No demo matches.", x, kRowsTop + 8, false);
    pen.text(search().empty() ? "select folder adds yours" : "esc clears the search", x,
             kRowsTop + 18, true);
  }
  const std::string range = range_words(first, kFits);
  text_right(range.empty() || state_words().ends_with("read") ? state_words() : range,
             kRowsTop + 8 * kFits + 1, true);

  // The selected one's board, and what it is at the foot.
  if (const Scoreboard* b = board(); b != nullptr) {
    small_board(pen, *b, *selection(), x, chars);
    buttons.push_back(
        {pen.at(x, kBoardTop, kListRight - x, 9 + 8 * kBoardLines), DemosPress::board});
  }
  if (!note().empty())
    two_rows(pen, note(), kFootLeft, kNoteY, foot_chars, false);
  else
    two_rows(pen, about(), kFootLeft, kNoteY, foot_chars, true);
  pen.text(typing          ? "enter to the list  esc clears"
           : video_saved() ? "space scores  v video  e show video"
                           : "space scores  f find  v save video",
           kFootLeft, kKeysY, true);
  set_boxes(std::move(cells), std::move(buttons), std::move(problems));
}

}  // namespace shooters_edge::menu
