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
    {.id = "team", .head = "TEAM", .goes = 3, .most = 12},
    {.id = "score", .head = "SCORE", .right = true},
    {.id = "deaths", .head = "DEATHS", .goes = 1, .right = true},
    {.id = "ping", .head = "PING", .goes = 2, .right = true}};

std::string number(int32_t v) { return v == kNoFigure ? std::string("-") : std::to_string(v); }

// The teams best first, then who played.
std::vector<PageRow> score_rows(const RecordingsPage& page, const RecordingFacts& f) {
  std::vector<PageRow> out;
  std::vector<RecordedTeam> teams = f.teams;
  std::stable_sort(teams.begin(), teams.end(),
                   [](const RecordedTeam& a, const RecordedTeam& b) { return a.score > b.score; });
  out.reserve(teams.size());
  for (const RecordedTeam& t : teams)
    out.push_back({.cells = {page.plain(t.name), "", number(t.score), "", ""}, .lit = true});
  if (!out.empty()) out.back().rule = true;
  for (const size_t i : board_order(f)) {
    const RecordedPlayer& p = f.players[i];
    if (p.spectator)
      out.push_back({.cells = {page.plain(p.name), "", "watched", "", ""}, .faded = true});
    else
      out.push_back({.cells = {page.plain(p.name), f.teamplay ? page.plain(p.team) : "",
                               number(p.score), number(p.deaths), number(p.ping)}});
  }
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

void side_list(PagePen& pen, RecordingsPage& page, const Rect& box, RecordingsPage::Boxes& boxes) {
  const float line = pen.letters.line;
  pen.words({box.x, box.y}, box.w, page.side_title(), LetterRole::plain);
  float y = box.y + 1.4f * line;
  const RecordingStory* told = page.story();
  if (page.side() == RecordingsSide::moments && told != nullptr && told->graph &&
      told->state == RecordingStory::State::ready && box.h > line * 11) {
    boxes.graph = {box.x, y, box.w, line * 3.5f};
    told->graph(pen.out, boxes.graph);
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
  look.heads = kScores;
  look.people = score_rows(page, f);
  drop_empty(look.heads, look.people);
  look.first = [&page, all = look.people.size()](size_t fits) {
    return page.first_line(all, fits);
  };
  look.nobody = "This demo does not say who played.";
}

}  // namespace ge::replay
