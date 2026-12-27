// The recordings page's panel: a match's scores with its map's picture dim behind them, or one of
// its lists with the match's graph; and the same scores for the look over the whole window.
//
// ge:summary The recordings page's panel drawn: scores, its lists, the match's graph, the board
// ge:keywords demos-page recordings-page match-panel full-screen-scores panel-lists match-graph
// ge:skill ui replay
// ge:test tests/replay_recordings_page_side_test.cpp
#include "replay/recordings_page_panel.hpp"

#include <algorithm>

#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {

using ui::LetterRole;
using ui::PagePen;
using ui::PageRow;
using ui::Rect;

constexpr ui::Color kDim{0, 0, 0, 0.62f};

const std::vector<ui::PageColumn> kScores = {
    {.id = "name", .head = "PLAYER", .rests = true},
    {.id = "score", .head = "SCORE", .right = true},
    {.id = "deaths", .head = "DEATHS", .goes = 1, .right = true},
    {.id = "ping", .head = "PING", .goes = 2, .right = true},
    {.id = "time", .head = "TIME", .goes = 3, .right = true}};

std::string number(int32_t v) { return v == kNoFigure ? std::string("-") : std::to_string(v); }

// Each team, the best first, with its players under it; then those in no team, then who watched.
std::vector<PageRow> score_rows(const RecordingsPage& page, const RecordingFacts& f) {
  std::vector<PageRow> out;
  std::vector<RecordedTeam> teams = f.teams;
  std::stable_sort(teams.begin(), teams.end(),
                   [](const RecordedTeam& a, const RecordedTeam& b) { return a.score > b.score; });
  const std::vector<size_t> order = board_order(f);
  out.reserve(teams.size() + order.size());
  std::vector<bool> told(f.players.size());
  const auto tell = [&](const auto& wanted, const char* in = "") {
    for (const size_t i : order) {
      const RecordedPlayer& p = f.players[i];
      if (told[i] || !wanted(p)) continue;
      told[i] = true;
      if (p.spectator)
        out.push_back({.cells = {page.plain(p.name), "watched", "", "", ""}, .faded = true});
      else
        out.push_back({.cells = {in + page.plain(p.name), number(p.score), number(p.deaths),
                                 number(p.ping), number(p.minutes)}});
    }
    if (!out.empty()) out.back().rule = true;
  };
  for (const RecordedTeam& t : teams) {
    out.push_back({.cells = {page.plain(t.name), number(t.score), "", "", ""}, .lit = true});
    tell([&](const RecordedPlayer& p) { return !p.spectator && p.team == t.name; }, "  ");
  }
  tell([](const RecordedPlayer& p) { return !p.spectator; });
  tell([](const RecordedPlayer&) { return true; });
  return out;
}

// Without the columns nobody has anything in.
void drop_empty(std::vector<ui::PageColumn>& columns, std::vector<PageRow>& rows) {
  for (size_t c = columns.size(); c-- > 1;) {
    const bool none = std::all_of(rows.begin(), rows.end(), [c](const PageRow& r) {
      return r.cells[c].empty() || r.cells[c] == "-";
    });
    if (!none) continue;
    columns.erase(columns.begin() + static_cast<std::ptrdiff_t>(c));
    for (PageRow& r : rows) r.cells.erase(r.cells.begin() + static_cast<std::ptrdiff_t>(c));
  }
}

std::string map_line(const RecordingFacts& f) {
  if (f.map.empty()) return f.name;
  return f.map_title.empty() ? f.map : f.map + "   " + f.map_title;
}

void scores(PagePen& pen, const RecordingsPage& page, const RecordingFacts& f, const Rect& box) {
  const float line = pen.letters.line;
  pen.words({box.x, box.y}, box.w, map_line(f), LetterRole::lit);
  const Rect under{box.x, box.y + 1.4f * line, box.w, box.h - 1.4f * line};
  std::vector<PageRow> rows = score_rows(page, f);
  std::vector<ui::PageColumn> columns = kScores;
  if (rows.empty()) {
    pen.words({under.x, under.y}, under.w, "This demo does not say who played.", LetterRole::faded);
    return;
  }
  drop_empty(columns, rows);
  const size_t fits = pen.table_fits(under), all = rows.size();
  if (fits == 0) return;
  if (all > fits) rows.resize(fits - 1);
  const std::vector<Rect> at = pen.table(under, columns, rows);
  if (all > fits)
    pen.words({under.x + pen.em * 0.6f, at.empty() ? under.y + 1.2f * line : at.back().bottom()},
              under.w, "and " + std::to_string(all - rows.size()) + " more", LetterRole::faded);
}

// Whose lines the graph has, along one line in equal shares of it.
void graph_sides(PagePen& pen, const RecordingsPage& page,
                 const std::vector<RecordingStory::Side>& sides, const Rect& line) {
  const float share = line.w / static_cast<float>(sides.size()), square = pen.letters.high * 0.7f;
  float x = line.x;
  for (const RecordingStory::Side& s : sides) {
    pen.out.rect({x, line.y + (pen.letters.high - square) / 2, square, square}, s.colour);
    const float from = square + pen.em * 0.8f;
    const std::string score = s.score == kNoFigure ? "" : " " + std::to_string(s.score);
    pen.words({x + from, line.y}, share - from - pen.em, page.plain(s.name) + score,
              LetterRole::value);
    x += share;
  }
}

void side_list(PagePen& pen, RecordingsPage& page, const Rect& box, RecordingsPage::Boxes& boxes) {
  const float line = pen.letters.line;
  pen.words({box.x, box.y}, box.w, page.side_title(), LetterRole::plain);
  float y = box.y + 1.4f * line;
  const RecordingStory* told = page.story();
  if (page.side() == RecordingsSide::moments && told != nullptr && told->graph &&
      told->state == RecordingStory::State::ready && box.h > line * 11) {
    if (!told->sides.empty()) {
      graph_sides(pen, page, told->sides, {box.x, y, box.w, line});
      y += line;
    }
    boxes.graph = {box.x, y, box.w, line * 3.5f};
    told->graph(pen.out, boxes.graph, page.moment_picked());
    y = boxes.graph.bottom() + line * 0.6f;
  }
  const std::string note = page.side_note();
  const float end = box.bottom() - (note.empty() ? 0 : line);
  std::vector<PageRow> rows;
  bool leads = false;
  for (const RecordingsPage::SideRow& r : page.side_rows()) {
    rows.push_back({.cells = {r.lead, r.words, r.name}});
    leads = leads || !r.lead.empty();
  }
  std::vector<ui::PageColumn> columns = {
      {.id = "lead", .head = "", .right = true},
      {.id = "words", .head = "", .rests = true},
      {.id = "name", .head = "", .goes = 1, .right = true, .most = 16}};
  if (!leads) {
    columns.erase(columns.begin());
    for (PageRow& r : rows) r.cells.erase(r.cells.begin());
  }
  const Rect under{box.x, y, box.w, std::max(line, end - y)};
  const size_t fits = std::max<size_t>(1, pen.table_fits(under, false));
  boxes.side =
      pen.table(under, columns, rows, page.first_side_row(fits), page.side_selected(), false);
  if (!note.empty())
    pen.words({box.x, rows.empty() ? y : box.bottom() - line}, box.w, note, LetterRole::faded);
}

}  // namespace

void draw_recordings_panel(PagePen& pen, RecordingsPage& page, const Rect& box,
                           RecordingsPage::Boxes& boxes) {
  if (page.side() != RecordingsSide::scores) {
    side_list(pen, page, box, boxes);
    return;
  }
  const RecordingFacts* f = page.selection();
  if (f == nullptr) return;
  boxes.scores = box;
  if (page.map_behind(pen.out, box, *f)) pen.out.rect(box, kDim, 0);
  const float pad = pen.em * 0.8f;
  scores(pen, page, *f, {box.x + pad, box.y + pad, box.w - 2 * pad, box.h - 2 * pad});
}

void recordings_board(RecordingsPage& page, const RecordingsSetup& setup, ui::LookPage& look) {
  const RecordingFacts& f = *page.selection();
  look.title = map_line(f);
  look.check = true;
  if (setup.map_picture)
    look.picture = [&setup, map = f.map](ui::DrawList& out, const Rect& box) {
      return !map.empty() && setup.map_picture(out, box, map);
    };
  if (setup.board)
    look.board = [&setup, &f](ui::DrawList& out, const Rect& box) {
      return setup.board(out, box, f);
    };
  look.heads = kScores;
  look.people = score_rows(page, f);
  drop_empty(look.heads, look.people);
  look.first = [&page, all = look.people.size()](size_t fits) {
    return page.first_line(all, fits);
  };
  look.nobody = "This demo does not say who played.";
}

}  // namespace ge::replay
