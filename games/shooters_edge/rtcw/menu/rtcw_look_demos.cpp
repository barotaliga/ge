// Return to Castle Wolfenstein's menu look, the recordings (rtcw_look.hpp): DEMOS over the whole
// window, in the game's colours and letters but without its logo or the 4:3 field. The search and
// the place on top; under them the recordings in the columns the player arranged, as many rows as
// the window is high; the picked one's scores beside them, or under them in a narrow window; the
// keys between BACK and PLAY at the foot. The columns being arranged stand where the scores do. The
// folders and the scores alone have the same window.
//
// ge:summary Return to Castle Wolfenstein's menu look: DEMOS over the whole window, its scores
// ge:keywords rtcw menu demos demo-browser rtcw_look_demos search folders places scoreboard axis
// ge:keywords allies columns recordings full-screen menu_demo_columns
// ge:skill ui gen3
// ge:test tests/rtcw_look_demos_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "shooters_edge/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look_internal.hpp"

namespace shooters_edge::menu {

namespace {

using namespace detail::rtcw_look;
using ge::classic::plain_text;
using ge::replay::RecordingFacts;

constexpr MenuColour kHint{0.75f, 0.75f, 0.75f, 0.9f};  // what is told beside the lists
constexpr MenuColour kNoColour{0, 0, 0, 0};

// The window in units: at least this many each way, more along its longer side.
constexpr float kLeastWide = 380, kLeastHigh = 480;
constexpr float kBesideFrom = 560;  // units across from which the scores stand beside the list
constexpr float kMargin = 12, kGap = 8;

constexpr float kTitleFoot = 20, kTitleScale = 0.3f;
constexpr float kBoxTall = 17, kBoxFoot = 12;
constexpr float kToolsTop = 30;
constexpr float kPlaceWide = 210, kArrowWide = 18;
constexpr float kCornerWide = 64, kKeysTall = 13;
constexpr float kFigureStep = 36;
constexpr float kFolderTall = 30, kFolderStep = 33;
constexpr float kLeastWho = 90, kLeastNamed = 50;

float right_of(const ui::Rect& r) { return r.x + r.w; }
float foot_of(const ui::Rect& r) { return r.y + r.h; }

std::string_view title_of(int c) {
  switch (c) {
    case DemosColumn::date:
      return "Date";
    case DemosColumn::who:
      return "Who";
    case DemosColumn::map:
      return "Map Name";
    case DemosColumn::score:
      return "Score";
    case DemosColumn::mode:
      break;
  }
  return "Type";
}

struct Laid {
  Page& pen;
  RtcwDemosLook& out;
  float wide = 0, high = 0;  // the window, units

  bool beside() const { return wide >= kBesideFrom; }
  float inner() const { return wide - 2 * kMargin; }

  void press(const ui::Rect& box, DemosPress what) { out.buttons.push_back({box, what}); }

  // Words in a box, cut to it; `lit` when the row has the selection.
  void box(std::string_view words, const ui::Rect& at, const MenuColour& back) {
    pen.fill(at, back);
    pen.centred(std::string(words), at, at.y + kBoxFoot);
  }

  void to_right(const std::string& text, float right, float foot, const MenuColour& c) {
    pen.words(text, right - pen.width(text, kRowScale), foot, kRowScale, c);
  }

  void cell(std::string text, float x, float foot, float room, const MenuColour& c) {
    pen.words(pen.cut(std::move(text), kRowScale, room), x, foot, kRowScale, c);
  }
};

// The end of a text too long for `room`: what was typed last, a folder's own name.
std::string tail(const Page& pen, std::string text, float room) {
  if (pen.width(text, kRowScale) <= room) return text;
  while (!text.empty() && pen.width("..." + text, kRowScale) > room) text.erase(0, 1);
  return "..." + text;
}

// "one vs two" in `room`: the longer name gives way first, so that both are told.
std::string both_names(const Page& pen, const std::string& who, float room) {
  constexpr std::string_view kVs = " vs ";
  const size_t at = who.find(kVs);
  if (at == std::string::npos) return pen.cut(who, kRowScale, room);
  std::string names[] = {who.substr(0, at), who.substr(at + kVs.size())};
  const float rest = room - pen.width(kVs, kRowScale);
  float w[] = {pen.width(names[0], kRowScale), pen.width(names[1], kRowScale)};
  while (w[0] + w[1] > rest) {
    const size_t longer = w[0] >= w[1] ? 0 : 1;
    if (names[longer].empty()) break;
    names[longer].pop_back();
    w[longer] = pen.width(names[longer], kRowScale);
  }
  return names[0] + std::string(kVs) + names[1];
}

// The game's menu backdrop covering the window, its shape kept.
void backdrop(Page& pen, float wide, float high, bool in_level) {
  const ui::Rect all{0, 0, wide, high};
  if (in_level) {
    pen.fill(all, {0, 0, 0, 0.75f});
    return;
  }
  pen.fill(all, {0, 0, 0, 1});
  const float by = std::max(wide / kFieldWide, high / ge::gen3::kFieldHigh);
  const float w = kFieldWide * by, h = ge::gen3::kFieldHigh * by;
  pen.picture("menu_select", {(wide - w) / 2, (high - h) / 2, w, h});
  pen.picture("BLACKGRAD", {0, 0, wide, 70});
  pen.picture("BLACKGRAD", {0, high - 70, wide, -70});
  pen.fill(all, {0, 0, 0, 0.35f});
}

// BACK and PLAY in the window's lower corners with the keys between them, or over them where the
// window is narrow. Returns where that begins.
float foot_line(Laid& to, bool plays, bool pressed, const std::vector<std::string>& keys) {
  const float top = to.high - 24, foot = top + 12;
  const ui::Rect back{kMargin, top, kCornerWide, 18};
  const ui::Rect play{to.wide - kMargin - kCornerWide, top, kCornerWide, 18};
  to.pen.words(hud::rtcw_say("BACK"), back.x, foot, kWordScale, kPale, kShadowed);
  if (pressed) to.press(back, DemosPress::back);
  if (plays) {
    const std::string word = hud::rtcw_say("PLAY");
    to.pen.words(word, right_of(play) - to.pen.width(word, kWordScale, kShadowed), foot, kWordScale,
                 kPale, kShadowed);
    if (pressed) to.press(play, DemosPress::play);
  }
  const bool between = to.beside();
  const float room = between ? play.x - right_of(back) - 2 * kGap : to.inner();
  std::vector<std::string> lines(1);
  for (const std::string& key : keys) {
    const std::string joined = lines.back().empty() ? key : lines.back() + ",  " + key;
    if (!lines.back().empty() && to.pen.width(joined, kRowScale) > room)
      lines.push_back(key);
    else
      lines.back() = joined;
  }
  float at = (between ? foot : top - 4) - kKeysTall * static_cast<float>(lines.size() - 1);
  const float begins = std::min(top, at - 11);
  for (const std::string& line : lines) {
    to.pen.centred(line, {(to.wide - room) / 2, at - 11, room, kKeysTall}, at, kHint);
    at += kKeysTall;
  }
  return begins;
}

// The search, and the place between its two arrows: on one line, or two in a narrow window. Returns
// where they end.
float search_and_place(Laid& to, const DemosPage& page, double t) {
  const bool typing = page.selected() == DemosPage::kSearch;
  const ui::Rect find{kMargin, kToolsTop, to.inner() - (to.beside() ? kPlaceWide + kGap : 0),
                      kBoxTall};
  const float place_top = to.beside() ? kToolsTop : foot_of(find) + 4;
  const float place_wide = to.beside() ? kPlaceWide : to.inner();
  const float place_left = to.wide - kMargin - place_wide;
  to.pen.fill(find, typing ? kChosen : kRowBack);
  to.pen.frame(find, kEdge);
  const float foot = find.y + kBoxFoot;
  to.pen.words("Search:", find.x + kCellPad, foot, kRowScale, kPlain);
  const float words = find.x + 2 * kCellPad + to.pen.width("Search:", kRowScale);
  const float room = right_of(find) - 16 - words;
  if (page.search().empty() && !typing) {
    to.cell("map, player, side, score or date", words, foot, room, kHint);
  } else {
    const bool caret = typing && std::fmod(t, 1.0) < 0.5;
    to.pen.words(tail(to.pen, page.search(), room) + (caret ? "_" : ""), words, foot, kRowScale,
                 kPlain);
  }
  to.press(find, DemosPress::search);
  const ui::Rect prev{place_left, place_top, kArrowWide, kBoxTall};
  const ui::Rect next{place_left + place_wide - kArrowWide, place_top, kArrowWide, kBoxTall};
  to.box("<", prev, kButton);
  to.box(">", next, kButton);
  to.press(prev, DemosPress::prev_place);
  to.press(next, DemosPress::next_place);
  to.box(plain_text(page.place_name()),
         {right_of(prev) + 2, place_top, next.x - right_of(prev) - 4, kBoxTall}, kRowBack);
  return place_top + kBoxTall;
}

struct Column {
  int what = DemosColumn::who;
  float x = 0, wide = 0;
};

// The player's columns across `wide`, each as wide as what is in view; who played has the rest.
// Where they do not all fit the mode goes first, then the date.
std::vector<Column> place_columns(const Laid& to, DemosPage& page, int first, int last,
                                  float wide) {
  std::vector<Column> out;
  for (const ListColumnRow& c : page.columns().rows())
    if (c.shown)
      out.push_back({c.column, 0, to.pen.width(hud::rtcw_say(title_of(c.column)), kRowScale)});
  for (int r = first; r < last; ++r) {
    const DemoLine d = page.line(r);
    for (Column& c : out)
      if (!d.map.empty() || c.what == DemosColumn::date)
        c.wide = std::max(c.wide, std::min(to.pen.width(demos_cell(d, c.what), kRowScale),
                                           std::max(kLeastNamed, wide / 4)));
  }
  for (Column& c : out) c.wide += 2 * kCellPad + 1;
  const auto taken = [&] {
    float sum = 0;
    for (const Column& c : out) sum += c.what == DemosColumn::who ? kLeastWho : c.wide;
    return sum;
  };
  for (const int less : {DemosColumn::mode, DemosColumn::date})
    if (taken() > wide && out.size() > 1)
      std::erase_if(out, [&](const Column& c) { return c.what == less; });
  // Who played takes what is left over; with that hidden, the last column does.
  const auto who = std::ranges::find(out, int{DemosColumn::who}, &Column::what);
  Column& rest = who != out.end() ? *who : out.back();
  rest.wide = 0;
  float others = 0;
  for (const Column& c : out) others += c.wide;
  rest.wide = std::max(kLeastNamed, wide - others);
  float x = kMargin;
  for (Column& c : out) c.x = std::exchange(x, x + c.wide);
  return out;
}

void recording_row(Laid& to, const DemoLine& d, const std::vector<Column>& columns, float foot,
                   float right) {
  const MenuColour& ink = d.refused ? kDim : kPlain;
  bool named = false;
  for (size_t i = 0; i < columns.size(); ++i) {
    const Column& c = columns[i];
    const float x = c.x + kCellPad, room = c.wide - 2 * kCellPad;
    if (d.map.empty() && c.what != DemosColumn::date) {  // the file's name over the empty ones
      if (std::exchange(named, true)) continue;
      size_t end = i + 1;
      while (end < columns.size() && columns[end].what != DemosColumn::date) ++end;
      const float until = end < columns.size() ? columns[end].x : right;
      to.cell(d.ended, x, foot, until - kCellPad - x, ink);
      continue;
    }
    if (c.what == DemosColumn::who)
      to.pen.words(both_names(to.pen, d.who, room), x, foot, kRowScale, ink);
    else
      to.cell(demos_cell(d, c.what), x, foot, room,
              c.what == DemosColumn::score || d.refused ? ink : kHint);
  }
}

// The list in `at`, its heads on top. Returns the columns there was room for.
std::vector<Column> recordings(Laid& to, DemosPage& page, const ui::Rect& at, int fits) {
  const int first = page.first_row(fits), last = std::min(page.count(), first + fits);
  const std::vector<Column> columns = place_columns(to, page, first, last, at.w);
  const float rows_top = at.y + kRowTall;
  for (const Column& c : columns) {
    const ui::Rect title{c.x, at.y, c.wide, kRowTall};
    to.pen.fill(title, kButton);
    to.pen.centred(hud::rtcw_say(title_of(c.what)), title, title.y + kButtonFoot);
    to.pen.frame({c.x, rows_top, c.wide, at.h - kRowTall}, kEdge);
  }
  if (!page.columns().up()) to.press({at.x, at.y, at.w, kRowTall}, DemosPress::columns);
  for (int r = 0; r < fits; ++r) {
    const ui::Rect box{at.x, rows_top + kRowTall * static_cast<float>(r), at.w, kRowTall};
    if (r % 2 == 0) to.pen.fill(box, kBand);
    if (first + r >= last) continue;
    if (first + r == page.selected()) to.pen.fill(box, kChosen);
    recording_row(to, page.line(first + r), columns, box.y + kRowFoot, right_of(at));
    if (!page.columns().up()) to.out.rows.push_back(box);
  }
  if (page.count() > 0) return columns;
  const ui::Rect middle{at.x, rows_top + kRowTall * 2, at.w, kRowTall};
  const bool all = page.search().empty();
  to.pen.centred(all ? "No demos here yet." : "No demo matches.", middle, middle.y + kRowFoot);
  to.pen.centred(all ? "SELECT FOLDER adds the folders yours are in." : "Fewer words find more.",
                 middle, middle.y + kRowFoot + 2 * kRowTall, kHint);
  return columns;
}

// A line of a board: a side with its total, or a player.
struct ScoreLine {
  std::string name;
  std::optional<int> score, minutes, ping;
  bool side = false, watched = false;
};

ScoreLine side_line(const ge::replay::RecordedTeam& t) {
  return {.name = plain_text(t.name),
          .score = t.score,
          .minutes = {},
          .ping = {},
          .side = true,
          .watched = false};
}

ScoreLine player_line(const ScoreRow& r) {
  if (r.spectator)
    return {.name = plain_text(r.name),
            .score = {},
            .minutes = {},
            .ping = {},
            .side = false,
            .watched = true};
  return {.name = plain_text(r.name),
          .score = r.score,
          .minutes = r.minutes,
          .ping = r.ping_ms,
          .side = false,
          .watched = false};
}

// Every line of a board in one column: each side over its players, the best first, those who
// watched last.
std::vector<ScoreLine> score_lines(const Scoreboard& b, const RecordingFacts& f) {
  std::vector<ScoreLine> out;
  const std::vector<size_t> order = score_order(b);
  std::vector<bool> told(b.rows.size(), false);
  if (f.teamplay)
    for (const ge::replay::RecordedTeam& team : f.teams) {
      out.push_back(side_line(team));
      for (const size_t i : order) {
        if (b.rows[i].spectator || b.rows[i].team != team.name) continue;
        told[i] = true;
        out.push_back(player_line(b.rows[i]));
      }
    }
  for (const size_t i : order)
    if (!told[i]) out.push_back(player_line(b.rows[i]));
  return out;
}

// ... and in two, a side in each; without two sides one column after the other.
struct Halves {
  std::vector<ScoreLine> half[2];
};
Halves score_halves(const Scoreboard& b, const RecordingFacts& f, size_t fits) {
  Halves out;
  const bool sides = f.teamplay && f.teams.size() == 2;
  if (sides)
    for (size_t n = 0; n < 2; ++n) out.half[n].push_back(side_line(f.teams[n]));
  for (const size_t i : score_order(b)) {
    const ScoreRow& r = b.rows[i];
    const bool right = sides && !r.spectator ? r.team == f.teams[1].name
                       : sides               ? out.half[1].size() < out.half[0].size()
                                             : out.half[0].size() >= fits;
    out.half[right ? 1 : 0].push_back(player_line(r));
  }
  return out;
}

int lines_in(const ui::Rect& box) {
  return std::max(1, static_cast<int>((box.h - kRowTall - 4) / kRowTall));
}

// `lines` from `first` in `box`, under what their figures are.
void scores_in(Laid& to, const ui::Rect& box, const std::vector<ScoreLine>& lines, size_t first,
               bool counts_rest) {
  to.pen.fill(box, {0, 0, 0, 0.35f});
  to.pen.frame(box, kEdge);
  const float right = right_of(box) - kCellPad, left = box.x + kCellPad;
  const float name_room = box.w - 3 * kFigureStep - 2 * kCellPad;
  const auto figures = [&](const std::string(&said)[3], float foot, const MenuColour& c) {
    for (size_t n = 0; n < 3; ++n)
      to.to_right(said[n], right - kFigureStep * static_cast<float>(2 - n), foot, c);
  };
  to.cell(hud::rtcw_say("Name"), left, box.y + kRowFoot, name_room, kHint);
  figures({hud::rtcw_say("Score"), hud::rtcw_say("Time"), hud::rtcw_say("Ping")}, box.y + kRowFoot,
          kHint);
  const auto fits = static_cast<size_t>(lines_in(box));
  float top = box.y + kRowTall + 2;
  for (size_t n = first; n < lines.size() && n < first + fits; ++n, top += kRowTall) {
    const float foot = top + kRowFoot;
    if (counts_rest && n + 1 == first + fits && n + 1 < lines.size()) {
      to.cell("and " + std::to_string(lines.size() - n) + " more", left, foot, name_room, kHint);
      return;
    }
    const ScoreLine& l = lines[n];
    const MenuColour& c = l.side ? kYellow : l.watched ? kDim : kPlain;
    if (l.side) to.pen.fill({box.x + 1, top, box.w - 2, kRowTall}, kBand);
    to.cell(l.name, left, foot, name_room, c);
    if (l.watched) {
      to.to_right("watching", right, foot, c);
      continue;
    }
    const auto figure = [](std::optional<int> v) { return v ? std::to_string(*v) : std::string(); };
    figures({figure(l.score), figure(l.minutes), figure(l.ping)}, foot, c);
  }
}

// The columns being arranged, where the scores stand otherwise.
void arrange_columns(Laid& to, DemosPage& page, const ui::Rect& at,
                     const std::vector<Column>& placed) {
  to.pen.fill(at, {0, 0, 0, 0.35f});
  to.pen.frame(at, kEdge);
  to.pen.words("Columns", at.x + kCellPad, at.y + kRowFoot, kRowScale, kHint);
  float top = at.y + kRowTall + 4;
  for (const ListColumnRow& c : page.columns().rows()) {
    const ui::Rect row{at.x + kCellPad, top, at.w - 2 * kCellPad, kBoxTall};
    const bool on = static_cast<int>(to.out.rows.size()) == page.columns().selected();
    const bool room = std::ranges::find(placed, c.column, &Column::what) != placed.end();
    to.pen.fill(row, on ? kChosen : kRowBack);
    const float foot = row.y + kBoxFoot;
    to.pen.words(hud::rtcw_say(title_of(c.column)), row.x + kCellPad, foot, kRowScale,
                 c.shown ? kPlain : kDim);
    if (!c.shown || !room)
      to.to_right(c.shown ? "no room" : "hidden", right_of(row) - kCellPad, foot, kDim);
    to.out.rows.push_back(row);
    top += kBoxTall + 3;
  }
}

void whole_scores(Laid& to, DemosPage& page) {
  const RecordingFacts& f = *page.selection();
  const Scoreboard& b = *page.board();
  const float top = 52;
  to.pen.centred(plain_text(played_on(f)), {kMargin, 0, to.inner(), 20}, 24);
  to.pen.centred(page.about(), {kMargin, 20, to.inner(), 20}, 40, kHint);
  const ui::Rect all{kMargin, top, to.inner(), to.high - top - 34 - (to.beside() ? 0 : kKeysTall)};
  const int fits = lines_in(all);
  size_t longest = 0;
  if (to.beside()) {
    const Halves h = score_halves(b, f, static_cast<size_t>(fits));
    longest = std::max(h.half[0].size(), h.half[1].size());
    const auto first = static_cast<size_t>(page.board_row(fits, static_cast<int>(longest)));
    const float half = (all.w - kGap) / 2;
    scores_in(to, {all.x, all.y, half, all.h}, h.half[0], first, false);
    if (!h.half[1].empty())
      scores_in(to, {all.x + half + kGap, all.y, half, all.h}, h.half[1], first, false);
  } else {
    const std::vector<ScoreLine> lines = score_lines(b, f);
    longest = lines.size();
    scores_in(to, all, lines, static_cast<size_t>(page.board_row(fits, static_cast<int>(longest))),
              false);
  }
  std::vector<std::string> keys{"SPACE closes", "ENTER plays"};
  if (longest > static_cast<size_t>(fits)) keys.insert(keys.begin(), "Up and down for more");
  foot_line(to, true, false, keys);
}

void folders(Laid& to, DemosPage& page) {
  const DemoFolder& at = page.folders()[static_cast<size_t>(page.selected())];
  std::vector<std::string> keys{"ENTER changes it", "DELETE takes it off"};
  if (at.path.empty()) keys = {"ENTER adds a folder"};
  if (at.own) keys = {"The game's own folder"};
  const float foot = foot_line(to, false, true, keys);
  to.cell("Demos in these folders are listed and searched:", kMargin, kToolsTop + 12, to.inner(),
          kPlain);
  to.cell(page.note(), kMargin, foot - 6, to.inner(), kYellow);
  const float top = kToolsTop + 22;
  const int fits = std::max(1, static_cast<int>((foot - 22 - top) / kFolderStep));
  const int first = page.first_row(fits);
  for (int r = first; r < page.count() && r < first + fits; ++r) {
    const DemoFolder& f = page.folders()[static_cast<size_t>(r)];
    const ui::Rect box{kMargin, top + kFolderStep * static_cast<float>(r - first), to.inner(),
                       kFolderTall};
    to.pen.fill(box, r == page.selected() ? kChosen : kRowBack);
    to.cell(f.name, box.x + kCellPad, box.y + 12, box.w - 2 * kCellPad, kPlain);
    if (!f.path.empty())
      to.pen.words(tail(to.pen, f.path, box.w - 4 * kCellPad), box.x + 2 * kCellPad, box.y + 25,
                   kRowScale, kHint);
    to.out.rows.push_back(box);
  }
}

std::vector<std::string> list_keys(const DemosPage& page) {
  if (page.columns().up()) return {"Left and right move it", "ENTER hides or shows it", "C done"};
  if (page.selected() == DemosPage::kSearch) return {"ENTER to the list", "ESC clears"};
  std::vector<std::string> keys{"SPACE scores", "F search", "O order", "C columns", "V video"};
  if (page.video_saved()) keys.emplace_back("E shows it");
  return keys;
}

void demos_list(Laid& to, DemosPage& page, double t) {
  // On the title's line: SELECT FOLDER, and how far the library is.
  const bool on_folders = page.selected() == DemosPage::kFolders;
  const float after = kMargin + to.pen.width("DEMOS", kTitleScale, kShadowed) + 24;
  const ui::Rect pick{after, 6, to.pen.width("SELECT FOLDER", kWordScale, kShadowed) + 16, 19};
  to.pen.fill(pick, on_folders ? kChosen : kNoColour);
  to.pen.words("SELECT FOLDER", pick.x + 8, kTitleFoot, kWordScale, on_folders ? kPlain : kPale,
               kShadowed);
  to.press(pick, DemosPress::folders);
  const float state_room = to.wide - kMargin - right_of(pick) - kGap;
  to.to_right(to.pen.cut(page.state_words(), kRowScale, state_room), to.wide - kMargin, kTitleFoot,
              kHint);

  const float top = search_and_place(to, page, t) + kGap;
  const float foot = foot_line(to, page.selection() != nullptr, true, list_keys(page));
  const ui::Rect about{kMargin, foot - 6 - kBoxTall, to.inner(), kBoxTall};
  const float bottom = about.y - 6;

  const float side = to.beside() ? std::clamp(to.inner() * 0.38f, 210.0f, 320.0f) : 0;
  const float under = to.beside() ? 0 : std::floor((bottom - top) * 0.42f);
  const float list_wide = to.inner() - (side > 0 ? side + kGap : 0);
  const float list_high = bottom - top - (under > 0 ? under + kGap : 0);
  const int fits = std::max(1, static_cast<int>((list_high - kRowTall) / kRowTall));
  if (fits < 4) to.out.problems.emplace_back("fewer than four demos fit");
  const ui::Rect list{kMargin, top, list_wide, kRowTall * static_cast<float>(fits + 1)};
  const std::vector<Column> placed = recordings(to, page, list, fits);

  const ui::Rect panel = to.beside() ? ui::Rect{to.wide - kMargin - side, top, side, list.h}
                                     : ui::Rect{kMargin, bottom - under, to.inner(), under};
  if (page.columns().up()) {
    arrange_columns(to, page, panel, placed);
  } else if (const Scoreboard* b = page.board(); b != nullptr) {
    scores_in(to, panel, score_lines(*b, *page.selection()), 0, true);
    to.press(panel, DemosPress::board);
  }

  // What the picked one is or what there is to say, and which rows are in view.
  to.pen.fill(about, {0, 0, 0, 0.35f});
  to.pen.frame(about, kEdge);
  const std::string range = page.range_words(page.first_row(fits), fits);
  const float range_wide = to.pen.width(range, kRowScale);
  to.to_right(range, right_of(about) - kCellPad, about.y + kBoxFoot, kHint);
  to.cell(page.note().empty() ? page.about() : page.note(), about.x + kCellPad, about.y + kBoxFoot,
          about.w - range_wide - 4 * kCellPad, page.note().empty() ? kPlain : kYellow);
}

}  // namespace

RtcwDemosLook rtcw_look_demos(DemosPage& page, const MenuFonts& fonts, const OwnLookFrame& frame) {
  RtcwDemosLook out;
  const auto w = static_cast<float>(std::max(frame.width, 1));
  const auto h = static_cast<float>(std::max(frame.height, 1));
  out.scale = std::min(w / kLeastWide, h / kLeastHigh);
  Page pen(fonts, out.pieces);
  Laid to{pen, out, w / out.scale, h / out.scale};
  backdrop(pen, to.wide, to.high, frame.in_level);
  if (page.board_up()) {
    whole_scores(to, page);
    return out;
  }
  pen.words(hud::rtcw_say(page.in_folders() ? "SELECT FOLDER" : "DEMOS"), kMargin, kTitleFoot,
            kTitleScale, kPlain, kShadowed);
  if (page.in_folders())
    folders(to, page);
  else
    demos_list(to, page, frame.t);
  return out;
}

}  // namespace shooters_edge::menu
