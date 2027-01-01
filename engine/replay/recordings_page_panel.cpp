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
// `players`: each row's place in the facts', -1 a team's.
std::vector<PageRow> score_rows(const RecordingsPage& page, const RecordingFacts& f,
                                std::vector<int>& players) {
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
      players.push_back(static_cast<int>(i));
      if (p.spectator)
        out.push_back({.cells = {page.plain(p.name), "watched", "",
                                 p.ping == kNoFigure ? "" : number(p.ping), ""},
                       .faded = true});
      else
        out.push_back({.cells = {in + page.plain(p.name), number(p.score), number(p.deaths),
                                 number(p.ping), number(p.minutes)}});
    }
    if (!out.empty()) out.back().rule = true;
  };
  for (const RecordedTeam& t : teams) {
    players.push_back(-1);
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

// Which of the rows has the name under the pointer.
size_t lit_row(const RecordingsPage& page, const std::vector<int>& players) {
  const int lit = page.lit_player();
  const auto row = std::find(players.begin(), players.end(), lit);
  return lit < 0 || row == players.end() ? SIZE_MAX : static_cast<size_t>(row - players.begin());
}

void picture_at(PagePen& pen, const ui::Image& image, const Rect& at, bool lit) {
  ui::Box b;
  b.rect = at;
  b.image = &image;
  b.uv = ui::fit_uv(image, at.w, at.h, ui::Fit::cover);
  b.border = lit ? std::max(2.0f, pen.letters.line * 0.12f) : 1;
  b.border_color = lit ? ui::Color{1, 1, 1, 1} : ui::Color{1, 1, 1, 0.35f};
  pen.out.box(b);
}

// The pictures inside the recording, at the foot of `box`: its closing scores as large as the
// `needs` px of scores over them leave room for, then a row of its moments with their times. What
// is left of `box` for the scores.
Rect pictures(PagePen& pen, const RecordingsPage& page, const Rect& box, float needs,
              RecordingsPage::Boxes& boxes) {
  constexpr size_t kAcross = 3;
  const ShownPictures* all = page.pictures();
  if (all == nullptr || all->empty()) return box;
  const float line = pen.letters.line, gap = pen.em * 0.6f;
  Rect left = box;
  const float free = box.h - needs - gap;
  if (!all->moments.empty()) {
    const float w = (box.w - gap * (kAcross - 1)) / kAcross, h = w * 9 / 16, row = h + 1.2f * line;
    const size_t rows = std::min((all->moments.size() + kAcross - 1) / kAcross,
                                 static_cast<size_t>(std::max(0.0f, free * 0.6f) / row));
    left.h -= static_cast<float>(rows) * row;
    const int lit = page.lit_moment();
    for (size_t i = 0; i < std::min(rows * kAcross, all->moments.size()); i++) {
      const size_t down = i / kAcross;
      const Rect at{box.x + static_cast<float>(i % kAcross) * (w + gap),
                    left.bottom() + static_cast<float>(down) * row, w, h};
      const bool is_lit = static_cast<int>(i) == lit;
      picture_at(pen, all->moments[i].image, at, is_lit);
      pen.words({at.x, at.bottom() + 0.1f * line}, w, clock_text(all->moments[i].time_ms),
                is_lit ? LetterRole::lit : LetterRole::value);
      boxes.moments.push_back(at);
    }
  }
  if (all->result) {
    const ui::Image& image = all->result->image;
    const float room = left.h - needs - gap;
    const Rect at = ui::contain_rect(image, {box.x, left.bottom() - room - gap, box.w, room});
    if (at.w >= box.w * 0.4f) {  // smaller than that it shows nothing
      left.h -= at.h + gap;
      picture_at(pen, image, {at.x, left.bottom(), at.w, at.h}, false);
    }
  }
  left.h -= gap;
  return left;
}

void scores(PagePen& pen, const RecordingsPage& page, const RecordingFacts& f, const Rect& whole,
            RecordingsPage::Boxes& boxes) {
  const float line = pen.letters.line;
  constexpr size_t kRows = 9;  // of the scores before a picture gives way to them
  std::vector<int> players;
  std::vector<PageRow> rows = score_rows(page, f, players);
  const float needs = (2.8f + 1.3f * static_cast<float>(std::min(rows.size(), kRows))) * line;
  const Rect box = pictures(pen, page, whole, needs, boxes);
  pen.words({box.x, box.y}, box.w, map_line(f), LetterRole::lit);
  const Rect under{box.x, box.y + 1.4f * line, box.w, box.h - 1.4f * line};
  std::vector<ui::PageColumn> columns = kScores;
  if (rows.empty()) {
    pen.words({under.x, under.y}, under.w, "This demo does not say who played.", LetterRole::faded);
    return;
  }
  drop_empty(columns, rows);
  const size_t fits = pen.table_fits(under), all = rows.size();
  if (fits == 0) return;
  if (all > fits) rows.resize(fits - 1);
  const std::vector<Rect> at = pen.table(under, columns, rows, 0, lit_row(page, players));
  take_names(at, 0, players, boxes);
  if (all > fits)
    pen.words({under.x + pen.em * 0.6f, at.empty() ? under.y + 1.2f * line : at.back().bottom()},
              under.w, "and " + std::to_string(all - rows.size()) + " more", LetterRole::faded);
}

// Whose lines the graph has, along one line: whole names, the leaders first, as many as fit.
void graph_sides(PagePen& pen, const RecordingsPage& page, std::vector<RecordingStory::Side> sides,
                 const Rect& line) {
  std::stable_sort(sides.begin(), sides.end(),
                   [](const RecordingStory::Side& a, const RecordingStory::Side& b) {
                     return a.score > b.score;
                   });
  const float square = pen.letters.high * 0.7f, from = square + pen.em * 0.8f;
  float x = line.x;
  for (const RecordingStory::Side& s : sides) {
    const std::string words =
        page.plain(s.name) + (s.score == kNoFigure ? "" : " " + std::to_string(s.score));
    const float room = line.right() - x - from;
    if (x > line.x && pen.letters.width(pen.shown(words)) > room) break;
    pen.out.rect({x, line.y + (pen.letters.high - square) / 2, square, square}, s.colour);
    x += from + pen.words({x + from, line.y}, room, words, LetterRole::value) + 2 * pen.em;
  }
}

// Each row's name at its right end, in what its words leave free: the words are told first, and a
// name cut to under four figures' width tells nothing.
void side_names(PagePen& pen, const std::vector<RecordingsPage::SideRow>& all, size_t first,
                size_t picked, float from, const std::vector<Rect>& rows) {
  const float pad = pen.em * 0.6f, gap = 2 * pen.em;
  for (size_t i = 0; i < rows.size() && first + i < all.size(); i++) {
    const RecordingsPage::SideRow& r = all[first + i];
    if (r.name.empty()) continue;
    const Rect& at = rows[i];
    const float words = r.words.empty() ? 0 : pen.letters.width(pen.shown(r.words)) + gap;
    const float left = at.x + from + words, room = at.right() - pad - left;
    if (room < std::min(4 * pen.em, pen.letters.width(pen.shown(r.name)))) continue;
    pen.words({left, at.y + (at.h - pen.letters.high) / 2}, room, r.name,
              first + i == picked ? LetterRole::lit : LetterRole::value, ui::Align::right);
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
    // A quarter of the panel, while the list under it keeps six rows.
    const float list = box.bottom() - y - 6 * line;
    boxes.graph = {box.x, y, box.w, std::max(line * 3.5f, std::min(box.h * 0.25f, list))};
    told->graph(pen.out, boxes.graph, page.moment_picked());
    y = boxes.graph.bottom() + line * 0.6f;
  }
  const std::string note = page.side_note();
  const float end = box.bottom() - (note.empty() ? 0 : line);
  std::vector<PageRow> rows;
  float lead = 0;
  for (const RecordingsPage::SideRow& r : page.side_rows()) {
    rows.push_back({.cells = {r.lead, r.words}});
    lead = std::max(lead, pen.letters.width(pen.shown(r.lead)));
  }
  std::vector<ui::PageColumn> columns = {{.id = "lead", .head = "", .right = true},
                                         {.id = "words", .head = "", .rests = true}};
  if (lead <= 0) {
    columns.erase(columns.begin());
    for (PageRow& r : rows) r.cells.erase(r.cells.begin());
  }
  const Rect under{box.x, y, box.w, std::max(line, end - y)};
  const size_t fits = std::max<size_t>(1, pen.table_fits(under, false));
  const size_t first = page.first_side_row(fits);
  boxes.side = pen.table(under, columns, rows, first, page.side_selected(), false);
  side_names(pen, page.side_rows(), first, page.side_selected(),
             pen.em * 0.6f + (lead > 0 ? lead + 2 * pen.em : 0), boxes.side);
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
  scores(pen, page, *f, {box.x + pad, box.y + pad, box.w - 2 * pad, box.h - 2 * pad}, boxes);
}

void take_names(const std::vector<Rect>& rows, size_t first, const std::vector<int>& players,
                RecordingsPage::Boxes& boxes) {
  for (size_t i = 0; i < rows.size() && first + i < players.size(); i++)
    if (players[first + i] >= 0)
      boxes.names.push_back({static_cast<size_t>(players[first + i]), rows[i]});
}

void recordings_board(RecordingsPage& page, const RecordingsSetup& setup, ui::LookPage& look,
                      RecordingsPage::Boxes& boxes, std::vector<int>& players) {
  const RecordingFacts& f = *page.selection();
  look.title = map_line(f);
  look.check = true;
  if (setup.map_picture)
    look.picture = [&setup, map = f.map](ui::DrawList& out, const Rect& box) {
      return !map.empty() && setup.map_picture(out, box, map);
    };
  if (setup.named_board)
    look.board = [&page, &setup, &f, &boxes](ui::DrawList& out, const Rect& box) {
      const bool held = setup.named_board(out, box, f, page.lit_player(), boxes.names);
      if (!held) boxes.names.clear();
      return held;
    };
  else if (setup.board)
    look.board = [&setup, &f](ui::DrawList& out, const Rect& box) {
      return setup.board(out, box, f);
    };
  look.heads = kScores;
  look.people = score_rows(page, f, players);
  if (const size_t row = lit_row(page, players); row < players.size())
    look.picked = static_cast<int>(row);
  drop_empty(look.heads, look.people);
  look.first = [&page, all = look.people.size()](size_t fits) {
    return page.first_line(all, fits);
  };
  look.nobody = "This demo does not say who played.";
}

}  // namespace ge::replay
