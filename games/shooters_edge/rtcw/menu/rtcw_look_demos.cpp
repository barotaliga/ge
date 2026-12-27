// Return to Castle Wolfenstein's menu look, the recordings (rtcw_look.hpp): DEMOS in the server
// list's window. Over the list the search and the place it is from, with an arrow at each side of
// that; the recordings in four columns; the picked one's scores under them, a side in each half. In
// the same window the folders, and the scores alone.
//
// ge:summary Return to Castle Wolfenstein's menu look: DEMOS, its search, folders and scores
// ge:keywords rtcw menu demos demo-browser rtcw_look_demos search folders places scoreboard axis
// ge:keywords allies columns recordings
// ge:skill ui gen3
// ge:test tests/rtcw_look_demos_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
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

constexpr float kLeft = kListFrame.x, kTop = kListFrame.y, kWide = kListFrame.w;
constexpr float kTitleLeft = kLeft + 10;
constexpr MenuColour kHint{0.75f, 0.75f, 0.75f, 0.9f};  // what is told beside the lists
constexpr ui::Rect kFoldersPlace{kLeft + 440, 90, 150, 18};

// Over the list: what is searched for, and the place between its two arrows.
constexpr float kHeadTop = kTop + 6, kHeadTall = 16, kHeadFoot = 12;
constexpr ui::Rect kSearchPlace{kLeft + 6, kHeadTop, 370, kHeadTall};
constexpr float kSearchWords = kSearchPlace.x + 60;
constexpr ui::Rect kPrevPlace{kLeft + 388, kHeadTop, 18, kHeadTall},
    kPlaceNamed{kLeft + 408, kHeadTop, 166, kHeadTall},
    kNextPlace{kLeft + 576, kHeadTop, 18, kHeadTall};

constexpr float kTitlesTop = kTop + 28, kRowsTop = kTitlesTop + kRowTall;
constexpr int kRowsFit = 11;
constexpr float kScoresTop = kRowsTop + kRowTall * kRowsFit + 8;
constexpr int kScoreLines = 4;
constexpr float kScoreTall = 14, kHalf = kWide / 2;

struct Column {
  std::string_view title;
  float x, wide;
};
constexpr Column kColumns[] = {{"Date", kLeft, 88},
                               {"Map Name", kLeft + 87, 124},
                               {"Type", kLeft + 210, 88},
                               {"Result", kLeft + 297, 303}};

// The folders, two lines each.
constexpr float kFoldersTop = kTop + 32, kFolderTall = 30;
constexpr int kFoldersFit = 8;

// The scores alone: the sides' heads, then the players.
constexpr float kBoardHead = kTop + 32, kBoardTop = kBoardHead + 34;
constexpr int kBoardLines = 14;
constexpr float kFigureStep = 38;

struct Laid {
  Page& pen;
  RtcwDemosLook& out;

  void press(const ui::Rect& box, DemosPress what) { out.buttons.push_back({box, what}); }

  void button(std::string_view words, const ui::Rect& box, DemosPress what) {
    pen.fill(box, kButton);
    pen.centred(std::string(words), box, box.y + kHeadFoot);
    press(box, what);
  }

  void to_right(const std::string& text, float right, float foot, const MenuColour& c) {
    pen.words(text, right - pen.width(text, kRowScale), foot, kRowScale, c);
  }

  // The words in the screen's lower corners, and the keys between them.
  void corners(const DemosPage& page, bool plays, const std::string& keys) {
    pen.words(hud::rtcw_say("BACK"), kBackPlace.x + 6, kBackPlace.y + 12, kWordScale, kPale,
              kShadowed);
    if (!page.board_up()) press(kBackPlace, DemosPress::back);
    const ui::Rect between{kBackPlace.x + kBackPlace.w, kBackPlace.y,
                           kJoinPlace.x - kBackPlace.x - kBackPlace.w, kBackPlace.h};
    pen.centred(keys, between, kBackPlace.y + 12, kHint);
    if (!plays) return;
    pen.words(hud::rtcw_say("PLAY"), kJoinPlace.x + 14, kJoinPlace.y + 12, kWordScale, kPale,
              kShadowed);
    if (!page.board_up()) press(kJoinPlace, DemosPress::play);
  }
};

// The end of a text too long for `room`: what was typed last, a folder's own name.
std::string tail(const Page& pen, std::string text, float room) {
  if (pen.width(text, kRowScale) <= room) return text;
  while (!text.empty() && pen.width("..." + text, kRowScale) > room) text.erase(0, 1);
  return "..." + text;
}

void search_and_place(Laid& to, const DemosPage& page, double t) {
  const bool typing = page.selected() == DemosPage::kSearch;
  to.pen.fill(kSearchPlace, typing ? kChosen : kRowBack);
  to.pen.frame(kSearchPlace, kEdge);
  const float foot = kSearchPlace.y + kHeadFoot, room = kSearchPlace.x + kSearchPlace.w - 16;
  to.pen.words("Search:", kSearchPlace.x + kCellPad, foot, kRowScale, kPlain);
  if (page.search().empty() && !typing) {
    to.pen.words("map, player, side, score or date", kSearchWords, foot, kRowScale, kHint);
  } else {
    const bool caret = typing && std::fmod(t, 1.0) < 0.5;
    to.pen.words(tail(to.pen, page.search(), room - kSearchWords) + (caret ? "_" : ""),
                 kSearchWords, foot, kRowScale, kPlain);
  }
  to.press(kSearchPlace, DemosPress::search);
  to.button("<", kPrevPlace, DemosPress::prev_place);
  to.button(">", kNextPlace, DemosPress::next_place);
  to.pen.fill(kPlaceNamed, kRowBack);
  to.pen.centred(plain_text(page.place_name()), kPlaceNamed, foot);
}

void recordings(Laid& to, DemosPage& page) {
  for (const Column& c : kColumns) {
    const ui::Rect title{c.x, kTitlesTop, c.wide, kRowTall};
    to.pen.fill(title, kButton);
    to.pen.centred(hud::rtcw_say(c.title), title, title.y + kButtonFoot);
    to.pen.frame({c.x, kRowsTop, c.wide, kRowTall * kRowsFit}, kEdge);
  }
  for (int r = 0; r < kRowsFit; r += 2)
    to.pen.fill({kLeft, kRowsTop + kRowTall * static_cast<float>(r), kWide, kRowTall}, kBand);
  const int first = page.first_row(kRowsFit);
  for (int r = first; r < page.count() && r < first + kRowsFit; ++r) {
    const ui::Rect box{kLeft, kRowsTop + kRowTall * static_cast<float>(r - first), kWide, kRowTall};
    if (r == page.selected()) to.pen.fill(box, kChosen);
    const DemoLine d = page.line(r);
    const std::string cells[] = {d.day, d.map, d.mode, d.ended};
    for (size_t c = 0; c < std::size(cells); ++c)
      to.pen.words(to.pen.cut(cells[c], kRowScale, kColumns[c].wide - 2 * kCellPad),
                   kColumns[c].x + kCellPad, box.y + kRowFoot, kRowScale,
                   d.refused ? kDim : kPlain);
    to.out.rows.push_back(box);
  }
  if (page.count() > 0) return;
  const ui::Rect middle{kLeft, kRowsTop + kRowTall * 4, kWide, kRowTall};
  to.pen.centred(page.search().empty() ? "No demos here yet." : "No demo matches.", middle,
                 middle.y + kRowFoot);
  to.pen.centred(page.search().empty() ? "SELECT FOLDER adds the folders yours are in."
                                       : "Fewer words find more.",
                 middle, middle.y + kRowFoot + 2 * kRowTall, kHint);
}

// The players of a board in its two halves, best first: a side in each, else one after the other
// down the left half first (`fits` lines a half).
struct Halves {
  bool sides = false;
  std::vector<size_t> rows[2];
};
Halves halves_of(const Scoreboard& b, const RecordingFacts& f, size_t fits, bool watchers) {
  Halves out;
  out.sides = f.teamplay && f.teams.size() == 2;
  for (const size_t i : score_order(b)) {
    const ScoreRow& r = b.rows[i];
    if (r.spectator && !watchers) continue;
    const bool right = out.sides && !r.spectator ? r.team == f.teams[1].name
                       : out.sides               ? out.rows[1].size() < out.rows[0].size()
                                                 : out.rows[0].size() >= fits;
    out.rows[right ? 1 : 0].push_back(i);
  }
  return out;
}

void small_scores(Laid& to, const Scoreboard& b, const RecordingFacts& f) {
  const Halves h = halves_of(b, f, kScoreLines, false);
  for (size_t half = 0; half < 2; ++half) {
    const ui::Rect box{kLeft + 6 + (kHalf - 3) * static_cast<float>(half), kScoresTop, kHalf - 9,
                       kScoreTall * kScoreLines + 4};
    to.pen.fill(box, kRowBack);
    float foot = box.y + 12;
    const auto line = [&](const std::string& name, int score, const MenuColour& c) {
      to.pen.words(to.pen.cut(plain_text(name), kRowScale, box.w - 60), box.x + kCellPad, foot,
                   kRowScale, c);
      to.to_right(std::to_string(score), box.x + box.w - kCellPad, foot, c);
      foot += kScoreTall;
    };
    size_t left = kScoreLines;
    if (h.sides) {
      line(f.teams[half].name, f.teams[half].score, kYellow);
      --left;
    }
    for (size_t n = 0; n < h.rows[half].size() && n < left; ++n)
      line(b.rows[h.rows[half][n]].name, b.rows[h.rows[half][n]].score, kPlain);
  }
  to.press({kLeft + 6, kScoresTop, kWide - 12, kScoreTall * kScoreLines + 4}, DemosPress::board);
}

void whole_scores(Laid& to, DemosPage& page, const Scoreboard& b, const RecordingFacts& f) {
  const Halves h = halves_of(b, f, kBoardLines, true);
  const size_t longest = std::max(h.rows[0].size(), h.rows[1].size());
  const auto first = static_cast<size_t>(page.board_row(kBoardLines, static_cast<int>(longest)));
  to.pen.centred(plain_text(played_on(f)) + "  " + page.about(), {kLeft, kTop, kWide, 20},
                 kTop + 17);
  for (size_t half = 0; half < 2; ++half) {
    if (!h.sides && half == 1 && h.rows[1].empty()) break;
    const ui::Rect box{kLeft + 6 + (kHalf - 3) * static_cast<float>(half), kBoardHead, kHalf - 9,
                       kBoardTop - kBoardHead + kRowTall * kBoardLines + 4};
    to.pen.fill(box, kRowBack);
    to.pen.frame(box, kEdge);
    if (h.sides) {
      to.pen.words(to.pen.cut(plain_text(f.teams[half].name), kWordScale, box.w - 60),
                   box.x + kCellPad, box.y + 13, kWordScale, kYellow);
      to.to_right(std::to_string(f.teams[half].score), box.x + box.w - kCellPad, box.y + 13,
                  kYellow);
    }
    const float right = box.x + box.w - kCellPad;
    const auto figures = [&](const std::string(&said)[3], float foot, const MenuColour& c) {
      for (size_t n = 0; n < 3; ++n)
        to.to_right(said[n], right - kFigureStep * static_cast<float>(2 - n), foot, c);
    };
    to.pen.words(hud::rtcw_say("Name"), box.x + kCellPad, box.y + 28, kRowScale, kHint);
    figures({hud::rtcw_say("Score"), hud::rtcw_say("Time"), hud::rtcw_say("Ping")}, box.y + 28,
            kHint);
    float top = kBoardTop;
    for (size_t n = first; n < h.rows[half].size() && n < first + kBoardLines;
         ++n, top += kRowTall) {
      if ((n - first) % 2 == 0) to.pen.fill({box.x + 1, top, box.w - 2, kRowTall}, kBand);
      const ScoreRow& r = b.rows[h.rows[half][n]];
      const MenuColour& c = r.spectator ? kDim : kPlain;
      to.pen.words(to.pen.cut(plain_text(r.name), kRowScale, box.w - 3 * kFigureStep - 10),
                   box.x + kCellPad, top + kRowFoot, kRowScale, c);
      if (r.spectator)
        to.to_right("watching", right, top + kRowFoot, c);
      else
        figures({std::to_string(r.score), std::to_string(r.minutes), std::to_string(r.ping_ms)},
                top + kRowFoot, c);
    }
  }
  to.corners(page, true,
             longest > kBoardLines ? "Up and down for more, SPACE closes, ENTER plays"
                                   : "SPACE closes, ENTER plays");
}

void folders(Laid& to, DemosPage& page) {
  to.pen.words("Demos in these folders are listed and searched:", kTitleLeft, kTop + 20, kRowScale,
               kPlain);
  const int first = page.first_row(kFoldersFit);
  for (int r = first; r < page.count() && r < first + kFoldersFit; ++r) {
    const DemoFolder& f = page.folders()[static_cast<size_t>(r)];
    const ui::Rect box{kLeft + 6, kFoldersTop + (kFolderTall + 2) * static_cast<float>(r - first),
                       kWide - 12, kFolderTall};
    to.pen.fill(box, r == page.selected() ? kChosen : kRowBack);
    to.pen.words(to.pen.cut(f.name, kRowScale, box.w - 2 * kCellPad), box.x + kCellPad, box.y + 12,
                 kRowScale, kPlain);
    if (!f.path.empty())
      to.pen.words(tail(to.pen, f.path, box.w - 4 * kCellPad), box.x + 2 * kCellPad, box.y + 25,
                   kRowScale, kHint);
    to.out.rows.push_back(box);
  }
  list_foot(to.pen, "", page.note());
  const DemoFolder& at = page.folders()[static_cast<size_t>(page.selected())];
  to.corners(page, false,
             at.path.empty() ? "ENTER adds a folder"
             : at.own        ? "The game's own folder"
                             : "ENTER changes it, DELETE takes it off");
}

}  // namespace

RtcwDemosLook rtcw_look_demos(DemosPage& page, const MenuFonts& fonts, const OwnLookFrame& frame) {
  RtcwDemosLook out;
  Page pen(fonts, out.pieces);
  list_window(pen, frame);
  Laid to{pen, out};
  const auto title = [&](std::string_view words) {
    pen.words(hud::rtcw_say(words), kTitleLeft, kStripFoot, kWordScale, kPlain, kShadowed);
  };
  if (page.board_up()) {
    title("SCORES");
    whole_scores(to, page, *page.board(), *page.selection());
    return out;
  }
  if (page.in_folders()) {
    title("SELECT FOLDER");
    folders(to, page);
    return out;
  }
  title("DEMOS");
  const bool on_folders = page.selected() == DemosPage::kFolders;
  if (on_folders) pen.fill(kFoldersPlace, kChosen);
  pen.words("SELECT FOLDER", kFoldersPlace.x + 8, kStripFoot, kWordScale,
            on_folders ? kPlain : kPale, kShadowed);
  to.press(kFoldersPlace, DemosPress::folders);
  search_and_place(to, page, frame.t);
  recordings(to, page);
  if (const Scoreboard* b = page.board(); b != nullptr) small_scores(to, *b, *page.selection());
  const std::string state = page.state_words();
  const std::string range = page.range_words(page.first_row(kRowsFit), kRowsFit);
  list_foot(pen, range.empty() || state.ends_with("read") ? state : range,
            page.note().empty() ? page.about() : page.note());
  to.corners(page, page.selection() != nullptr,
             page.selected() == DemosPage::kSearch ? "ENTER to the list, ESC clears"
             : page.video_saved()
                 ? "SPACE scores, F search, V video, E shows it"
                 : "SPACE scores, F search, O order, V video, left and right the place");
  return out;
}

}  // namespace shooters_edge::menu
