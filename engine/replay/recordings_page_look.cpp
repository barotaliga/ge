// The recordings page drawn on the engine's list page, in the letters it is lent: the list with its
// panel, the columns' own list in the panel's place, the folders, and one match's scores over the
// whole window. The panel is recordings_page_panel.cpp's.
//
// ge:summary The recordings page drawn: rows, columns, folders, the scores over the whole window
// ge:keywords demos-page recordings-page list-page letters-lent folder-rows series-line look-page
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#include <algorithm>

#include "replay/recordings_page_panel.hpp"
#include "replay/recordings_page_state.hpp"

namespace ge::replay {
namespace {

using ui::ListPage;
using ui::PageColumn;
using ui::PageRow;
using ui::Rect;

constexpr int kGoesFirst = 100;
constexpr float kFew = 60;  // figures across: below it the foot tells fewer keys

std::string head_of(RecordingColumn c) {
  switch (c) {
    case RecordingColumn::date:
      return "DATE";
    case RecordingColumn::who:
      return "WHO";
    case RecordingColumn::score:
      return "SCORE";
    case RecordingColumn::mode:
      return "MODE";
    case RecordingColumn::map:
      return "MAP";
  }
  return {};
}

// `goes`: the mode first and the map last; between them from the right, so what the player put
// first stays longest.
PageColumn column_of(RecordingColumn c, int goes) {
  const bool who = c == RecordingColumn::who;
  if (c == RecordingColumn::mode) goes = kGoesFirst;
  if (c == RecordingColumn::map) goes = -1;
  PageColumn out{.id = std::string(column_name(c)), .head = head_of(c), .goes = goes, .rests = who};
  out.right = c == RecordingColumn::score;
  if (who) out.pair = " vs ";
  if (c == RecordingColumn::map) out.most = 14;
  if (c == RecordingColumn::mode) out.most = 10;
  return out;
}

std::vector<std::string> standing(const RecordingsPage& page) {
  const LibraryState s = page.library_state();
  std::string line = std::to_string(page.count()) + (page.count() == 1 ? " demo" : " demos");
  if (s.paused)
    line += ", reading waits for the match";
  else if (s.at_work)
    line += ", reading " + std::to_string(s.read + s.refused) + " of " + std::to_string(s.found);
  if (page.asking_the_net()) line += ", asking the net for demos";
  return {line};
}

std::vector<std::string> nothing(const RecordingsPage& page) {
  const bool asked = !page.words().empty();
  return {asked ? "Nothing found." : "No demos yet.",
          page.library_state().at_work ? "Your folders are still being read."
          : asked                      ? "Try fewer words, or part of a name."
                  : "Record a match, or press TAB and add a folder or a site that has some."};
}

PageRow row_of(const RecordingsPage& page, size_t i) {
  PageRow row{.faded = page.faded(i), .tied = page.tied_to_next(i)};
  if (const size_t views = page.views(i); views > 1) row.aside = std::to_string(views) + " views";
  const std::string star = page.favourite(i) ? "* " : "";
  if (const std::string whole = page.label(i); !whole.empty()) {
    row.whole = star + whole;
    return row;
  }
  for (const RecordingColumn c : page.columns()) row.cells.push_back(page.cell(i, c));
  if (!row.cells.empty()) row.cells[0].insert(0, star);
  return row;
}

void columns_panel(RecordingsPage& page, ui::PagePen& pen, const Rect& box,
                   RecordingsPage::Boxes& boxes) {
  std::vector<ui::PagePen::Line> lines;
  const std::vector<RecordingsPage::ColumnRow>& all = page.column_rows();
  const size_t fits = std::max<size_t>(1, pen.table_fits(box) + 1);
  const size_t from = page.first_row(fits);
  const float line = pen.letters.line;
  pen.words({box.x, box.y}, box.w, "COLUMNS", ui::LetterRole::plain);
  std::vector<PageRow> rows;
  rows.reserve(all.size());
  for (const RecordingsPage::ColumnRow& c : all)
    rows.push_back({.cells = {pen.told(head_of(c.column)), !c.shown    ? "HIDDEN"
                                                           : c.no_room ? "NO ROOM"
                                                                       : ""},
                    .faded = !c.shown});
  boxes.rows = pen.table({box.x, box.y + 1.2f * line, box.w, box.h - 1.2f * line},
                         {{.id = "head", .head = "", .rests = true}, {.id = "is", .head = ""}},
                         rows, from, page.column_selected(), false);
}

void list_view(RecordingsPage& page, ListPage& p, RecordingsPage::Boxes& boxes) {
  const bool arranging = page.view() == RecordingsView::columns;
  p.title = "DEMOS";
  p.standing = standing(page);
  p.typed = page.tagging() ? page.tag_words() : page.words();
  p.hint = page.tagging() ? "#tags and a note" : "player, map, team, score or date";
  p.typing = page.typing();
  p.buttons = {{"FOLDERS", page.on_folders()}, {page.place(), false}};
  int at = 0;
  for (const RecordingColumn c : page.columns()) p.columns.push_back(column_of(c, at++));
  p.rows = page.count();
  p.picked = page.selected();
  p.row = [&page](size_t i) { return row_of(page, i); };
  p.nothing = nothing(page);
  p.side_needed = arranging || page.side() != RecordingsSide::scores;
  if (arranging) {
    p.side = [&](ui::PagePen& pen, const Rect& box) { columns_panel(page, pen, box, boxes); };
    return;
  }
  p.first = [&page](size_t fits) { return page.first_row(fits); };
  if (page.selection() != nullptr || page.side() == RecordingsSide::record)
    p.side = [&](ui::PagePen& pen, const Rect& box) {
      draw_recordings_panel(pen, page, box, boxes);
    };
}

void folder_view(RecordingsPage& page, ListPage& p) {
  p.title = "FOLDERS";
  p.standing = standing(page);
  p.search = page.typing();
  p.typing = page.typing();
  p.typed = page.address();
  p.hint = "a hub, relay:HOST:PORT, archive:ITEM or github:OWNER/REPOSITORY";
  p.columns = {{.id = "folder", .head = "FOLDER", .rests = true},
               {.id = "whose", .head = "", .goes = 1}};
  p.rows = page.folders().size() + (page.takes_sites() ? 2 : 1);
  p.picked = page.folder_selected();
  p.first = [&page](size_t fits) { return page.first_row(fits); };
  p.row = [&page](size_t i) {
    if (i == page.folders().size()) return PageRow{.cells = {"ADD FOLDER", ""}};
    if (i > page.folders().size()) return PageRow{.cells = {"ADD FROM THE NET", ""}};
    const RecordingsPage::Folder& f = page.folders()[i];
    return PageRow{.cells = {f.path, f.own ? "THE GAME'S OWN" : f.says}};
  };
}

RecordingsPage::Boxes given_back(const ui::PageBoxes& drew, RecordingsPage::Boxes boxes,
                                 bool arranging) {
  boxes.search = drew.search;
  if (!arranging) boxes.rows = drew.rows;
  for (const ui::PageBoxes::Head& h : drew.heads)
    for (const RecordingsPage::ColumnRow& c : read_columns(h.id))
      if (c.shown) boxes.heads.emplace_back(c.column, h.at);
  if (drew.buttons.size() == 2) {
    boxes.folders = drew.buttons[0];
    boxes.place = drew.buttons[1];
  }
  for (const std::string& id : drew.no_room)
    for (const RecordingsPage::ColumnRow& c : read_columns(id))
      if (c.shown) boxes.no_room.push_back(c.column);
  return boxes;
}

}  // namespace

void RecordingsPage::draw(ui::DrawList& out, const ui::PageLetters& letters, bool caret) {
  refresh();
  State& st = *st_;
  const Rect frame{0, 0, static_cast<float>(out.width()), static_cast<float>(out.height())};
  const float across = frame.w / std::max(1.0f, letters.width("0"));
  const std::string news = st.note.empty() ? foot() : st.note;
  if (st.view == RecordingsView::board && st.picked() != nullptr) {
    ui::LookPage look;
    look.frame = frame;
    look.keys = keys(across < kFew);
    look.foot = news;
    Boxes boxes;
    std::vector<int> players;
    recordings_board(*this, st.setup, look, boxes, players);
    const ui::PageBoxes drew = ui::draw_look_page(out, letters, look);
    st.faults = drew.faults;
    take_names(drew.rows, drew.first, players, boxes);
    take_boxes(std::move(boxes));
    return;
  }
  ListPage p;
  p.frame = frame;
  p.news = news;
  p.keys = keys(across < kFew);
  p.caret = caret;
  p.check = true;
  Boxes boxes;
  if (st.view == RecordingsView::folders)
    folder_view(*this, p);
  else
    list_view(*this, p, boxes);
  const ui::PageBoxes drew = ui::draw_list_page(out, letters, p);
  st.faults = drew.faults;
  take_boxes(given_back(drew, std::move(boxes), st.view == RecordingsView::columns));
}

void RecordingsPage::draw(ui::DrawList& out, const ui::MenuStyle& style, bool caret) {
  const auto w = static_cast<float>(out.width()), h = static_cast<float>(out.height());
  out.rect({0, 0, w, h}, {0, 0, 0, 0.72f});
  draw(out, ui::style_letters(style, std::min(w, h) / 720), caret);
}

}  // namespace ge::replay
