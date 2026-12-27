// DEMOS in Quake III Arena's own layout (q3_look.hpp): the banner over the frames, the search and
// the folder over the list, the recordings in the small letters (the picked one on its bar,
// pulsing yellow), its scores under the list, the arrows turning the place the list is from, BACK
// and PLAY in the corners. SELECT FOLDER's list in the same letters, and the board over the whole
// screen under the board's own SCORE PING TIME NAME. The boxes drawn go back to the page
// (`DemosPage::set_boxes`), so the pointer works on them.
//
// ge:summary DEMOS drawn in Quake III Arena's own layout, its boxes handed back to the page
// ge:keywords q3-menu demos demo-browser search folders scoreboard arrows play-button places draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "shooters_edge/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 640, kMiddle = kScreenW / 2;
constexpr float kSmallW = kQ3SmallW, kSmallH = kQ3SmallH;
constexpr float kBannerTop = 16;
// The two frames: the left one at the screen's edge, the right one eight short of the other edge,
// two higher and five taller.
constexpr float kFrameW = 256, kFrameTop = 78, kFrameTall = 329;
constexpr ui::Rect kFrameLeft{0, kFrameTop, kFrameW, kFrameTall};
constexpr ui::Rect kFrameRight{kScreenW - kFrameW - 8, kFrameTop - 2, kFrameW, kFrameTall + 5};
// Everything between the frames stands on one left edge, `kChars` small letters wide.
constexpr float kLeft = 84;
constexpr size_t kChars = 59;
constexpr float kRight = kLeft + kSmallW * static_cast<float>(kChars);
constexpr float kSearchTop = 76, kFolderTop = kSearchTop + 18, kListTop = kFolderTop + 24;
constexpr int kFits = 11;
constexpr float kRangeTop = kListTop + kFits * kSmallH;
constexpr float kBoardTop = kRangeTop + 20;
constexpr int kBoardLines = 3;
constexpr float kNoteTop = 384;
constexpr ui::Rect kArrows{kMiddle - 64, 404, 128, 48};
constexpr float kKeysTop = 458;
constexpr ui::Rect kBack{0, 416, 128, 64}, kPlay{kScreenW - 128, 416, 128, 64};
constexpr size_t kFootFit = 46;  // letters between BACK and PLAY

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kYellow = ui::hex(0xffff00), kWhite = ui::hex(0xffffff);
constexpr ui::Color kBlack = ui::hex(0x000000);
constexpr ui::Color kBar{1, 0.4f, 0, 0.3f};  // the bar under the picked line

ui::Color shade(ui::Color c, float k, float alpha = 1) {
  return {c.r * k, c.g * k, c.b * k, alpha};
}

std::string capitals(std::string_view s) {
  std::string out;
  for (const char c : ge::classic::plain_text(s))
    if (std::isprint(static_cast<unsigned char>(c)) != 0)
      out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

std::string cut(std::string s, size_t n) {
  if (s.size() > n) s.resize(n);
  return s;
}

// The end of a text too long: what was typed last, a folder's own name.
std::string tail(const std::string& s, size_t n) {
  return s.size() <= n ? s : "..." + s.substr(s.size() - (n - 3));
}

std::string padded(std::string s, size_t n) {
  s = cut(std::move(s), n);
  s.resize(n, ' ');
  return s;
}

std::string right(const std::string& s, size_t n) {
  return s.size() >= n ? s : std::string(n - s.size(), ' ') + s;
}

struct Look {
  ui::DrawList& list;
  const Q3Pen& pen;
  const Q3MenuArt& art;
  ui::Color lit;

  void small(const std::string& s, float x, float y, ui::Color c) const {
    pen.small(art.small, s, x, y, c);
  }
  void centred(const std::string& s, float y, ui::Color c) const {
    small(s, kMiddle - static_cast<float>(s.size()) * kSmallW / 2, y, c);
  }
  void to_right(const std::string& s, float x, float y, ui::Color c) const {
    small(s, x - static_cast<float>(s.size()) * kSmallW, y, c);
  }
  // A line's box, on its bar when it is the picked one.
  ui::Rect cell(float x, float y, size_t chars, bool on) const {
    const ui::Rect box = pen.at(x - 2, y, static_cast<float>(chars) * kSmallW + 4, kSmallH);
    if (on) list.rect(box, kBar);
    return box;
  }
};

// The picked recording's scores in two columns: the two sides, else the best first.
void small_board(const Look& k, const Scoreboard& b, const ge::replay::RecordingFacts& f) {
  constexpr size_t kHalf = kChars / 2 - 1;
  const bool sides = f.teamplay && f.teams.size() == 2;
  std::array<std::vector<size_t>, 2> columns;
  std::vector<size_t> played;
  for (const size_t i : score_order(b))
    if (!b.rows[i].spectator) played.push_back(i);
  for (size_t n = 0; n < played.size(); n++) {
    const size_t side = sides ? size_t{b.rows[played[n]].team == f.teams[1].name}
                              : size_t{n >= std::min<size_t>(kBoardLines, (played.size() + 1) / 2)};
    columns[side].push_back(played[n]);
  }
  for (size_t c = 0; c < 2; c++) {
    const float x = kLeft + static_cast<float>(c * (kHalf + 2)) * kSmallW;
    float y = kBoardTop;
    const auto row = [&](const std::string& name, int score, ui::Color colour) {
      k.small(right(std::to_string(score), 4) + "  " + cut(capitals(name), kHalf - 6), x, y,
              colour);
      y += kSmallH;
    };
    if (sides) row(f.teams[c].name, f.teams[c].score, kWhite);
    int left = sides ? kBoardLines - 1 : kBoardLines;
    for (const size_t i : columns[c]) {
      if (left-- == 0) break;
      row(b.rows[i].name, b.rows[i].score, kOrange);
    }
  }
}

void full_board(const Look& k, DemosPage& page, const Scoreboard& b,
                const ge::replay::RecordingFacts& f, const std::string& about) {
  k.centred(cut(capitals(about), 76), 70, kWhite);
  float y = 94;
  if (f.teamplay)
    for (const ge::replay::RecordedTeam& t : f.teams) {
      if (y > 94 + 3 * kSmallH) break;
      k.centred(cut(capitals(t.name), 40) + "  " + std::to_string(t.score), y, kYellow);
      y += kSmallH + 2;
    }
  y += 8;
  constexpr size_t kName = 28, kTeam = 12;
  const float x = kMiddle - kSmallW * static_cast<float>(21 + kName + (f.teamplay ? kTeam : 0)) / 2;
  k.small(
      "SCORE   PING   TIME  NAME" + std::string(f.teamplay ? padded("", kName - 4) + "TEAM" : ""),
      x, y, kRed);
  y += kSmallH + 4;
  const std::vector<size_t> order = score_order(b);
  const auto lines = static_cast<size_t>((440 - y) / kSmallH);
  const auto first =
      static_cast<size_t>(page.board_row(static_cast<int>(lines), static_cast<int>(order.size())));
  for (size_t n = first; n < order.size() && n < first + lines; n++, y += kSmallH) {
    const ScoreRow& r = b.rows[order[n]];
    std::string row = r.spectator ? " SPECT              "
                                  : right(std::to_string(r.score), 5) +
                                        right(std::to_string(r.ping_ms), 7) +
                                        right(std::to_string(r.minutes), 7) + "  ";
    row.resize(21, ' ');
    row += padded(capitals(r.name), kName);
    if (f.teamplay && !r.spectator) row += cut(capitals(r.team), kTeam);
    k.small(row, x, y, r.spectator ? shade(kOrange, 0.7f) : kWhite);
  }
  k.centred(order.size() > lines ? "UP AND DOWN FOR MORE   SPACE CLOSES   ENTER PLAYS"
                                 : "SPACE OR ESC CLOSES   ENTER PLAYS",
            kKeysTop, kOrange);
}

}  // namespace

void draw_q3_demos(ui::DrawList& list, DemosPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame) {
  const Q3Layout l = q3_screen(frame);
  const Q3Pen pen{list, l};
  const float pulse =
      0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0));
  const Look k{list, pen, art, shade(kYellow, 0.8f + 0.2f * pulse)};
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            frame.in_level ? shade(kBlack, 1, 0.6f) : kBlack);
  const std::string_view title = page.board_up()     ? "SCORES"
                                 : page.in_folders() ? "FOLDERS"
                                                     : "DEMOS";
  const bool plate = art.banner.ready() && art.banner.spells(title);
  const Q3Letters& head = plate ? art.banner : art.words;
  if (page.board_up()) {
    pen.words(head, title, kMiddle - head.width(title) / 2, kBannerTop, 1, plate ? kWhite : kRed);
    full_board(k, page, *page.board(), *page.selection(),
               played_on(*page.selection()) + "  " + page.about());
    page.set_boxes({}, {}, {});
    return;
  }
  pen.picture(art.find("frame2_l"), kFrameLeft);
  pen.picture(art.find("frame1_r"), kFrameRight);
  pen.words(head, title, kMiddle - head.width(title) / 2, kBannerTop, 1, plate ? kWhite : kRed);

  std::vector<ui::Rect> cells;
  std::vector<DemosButton> buttons;
  const auto button = [&](const ui::Rect& r, DemosPress p) {
    buttons.push_back({pen.at(r.x, r.y, r.w, r.h), p});
  };
  pen.picture(art.find("back_0"), kBack);
  button(kBack, DemosPress::back);

  if (page.in_folders()) {
    k.small("DEMOS IN THESE FOLDERS ARE LISTED AND SEARCHED:", kLeft, kSearchTop, kWhite);
    constexpr int kFolderFits = 8;
    const int first = page.first_row(kFolderFits);
    for (int r = first; r < page.count() && r < first + kFolderFits; r++) {
      const DemoFolder& f = page.folders()[static_cast<size_t>(r)];
      const float y = kFolderTop + 10 + static_cast<float>(r - first) * (2 * kSmallH + 2);
      const bool on = r == page.selected();
      cells.push_back(pen.at(kLeft - 2, y, kRight - kLeft + 4, 2 * kSmallH));
      if (on) list.rect(cells.back(), kBar);
      k.small(cut(capitals(f.name), kChars), kLeft, y, on ? k.lit : kOrange);
      if (!f.path.empty())
        k.small(tail(capitals(f.path), kChars), kLeft, y + kSmallH, shade(kOrange, 0.7f));
    }
    if (!page.note().empty()) k.centred(tail(capitals(page.note()), 76), kNoteTop, kWhite);
    const DemoFolder& at = page.folders()[static_cast<size_t>(page.selected())];
    k.centred(at.path.empty() ? "ENTER ADDS A FOLDER"
              : at.own        ? "THE GAME'S OWN FOLDER"
                              : "ENTER CHANGES   DEL REMOVES",
              kKeysTop, kOrange);
    page.set_boxes(std::move(cells), std::move(buttons), {});
    return;
  }

  // The search and the folder over the list.
  const int picked = page.selected();
  const bool typing = picked == DemosPage::kSearch;
  const ui::Rect find = k.cell(kLeft, kSearchTop, kChars, typing);
  k.small("SEARCH:", kLeft, kSearchTop, typing ? k.lit : kOrange);
  const float words_at = kLeft + 8 * kSmallW;
  if (page.search().empty() && !typing)
    k.small("MAP, PLAYER, TEAM, SCORE OR DATE", words_at, kSearchTop, shade(kOrange, 0.6f));
  else
    k.small(tail(capitals(page.search()), kChars - 9) + (typing && pulse > 0.5f ? "_" : ""),
            words_at, kSearchTop, kWhite);
  buttons.push_back({find, DemosPress::search});
  const bool on_folders = picked == DemosPage::kFolders;
  buttons.push_back({k.cell(kLeft, kFolderTop, 13, on_folders), DemosPress::folders});
  k.small("SELECT FOLDER", kLeft, kFolderTop, on_folders ? k.lit : kOrange);
  k.to_right(cut(capitals(page.place_name()), 40), kRight, kFolderTop, kWhite);

  // The recordings; none: the game's words on the first line's bar.
  const int first = page.first_row(kFits);
  constexpr size_t kDay = 12, kMap = 11, kMode = 7;
  for (int r = first; r < page.count() && r < first + kFits; r++) {
    const DemoLine d = page.line(r);
    const float y = kListTop + kSmallH * static_cast<float>(r - first);
    const bool on = r == picked;
    cells.push_back(k.cell(kLeft, y, kChars, on));
    const ui::Color c = on ? k.lit : shade(kOrange, d.refused ? 0.6f : 1.0f);
    const std::string head_words = padded(d.day, kDay);
    if (d.map.empty())
      k.small(head_words + cut(capitals(d.ended), kChars - kDay), kLeft, y, c);
    else
      k.small(head_words + padded(capitals(d.map), kMap - 1) + " " +
                  padded(capitals(d.mode), kMode - 1) + " " +
                  cut(capitals(d.ended), kChars - kDay - kMap - kMode),
              kLeft, y, c);
  }
  if (page.count() == 0) {
    k.cell(kLeft, kListTop, 16, true);
    k.small("NO DEMOS FOUND.", kLeft, kListTop, k.lit);
    k.small(page.search().empty() ? "SELECT FOLDER ADDS THE FOLDERS YOURS ARE IN."
                                  : "FEWER WORDS FIND MORE.",
            kLeft, kListTop + 2 * kSmallH, kOrange);
  }
  const std::string state = page.state_words();
  const std::string range = page.range_words(first, kFits);
  k.to_right(capitals(range.empty() || state.ends_with("read") ? state : range), kRight,
             kRangeTop + 2, shade(kOrange, 0.7f));

  // The picked one's scores, and what it is; what the check said instead when it refused.
  if (const Scoreboard* b = page.board(); b != nullptr) {
    small_board(k, *b, *page.selection());
    button({kLeft, kBoardTop, kRight - kLeft, kSmallH * kBoardLines}, DemosPress::board);
  }
  if (!page.note().empty())
    k.centred(tail(capitals(page.note()), 76), kNoteTop, kWhite);
  else
    k.centred(cut(capitals(page.about()), 76), kNoteTop, kOrange);

  pen.picture(art.find("arrows_horz_0"), kArrows);
  button({kArrows.x, kArrows.y, kArrows.w / 2, kArrows.h}, DemosPress::prev_place);
  button({kArrows.x + kArrows.w / 2, kArrows.y, kArrows.w / 2, kArrows.h}, DemosPress::next_place);
  if (page.selection() != nullptr) {
    pen.picture(art.find("play_0"), kPlay);
    pen.picture(art.find("play_1"), kPlay, shade(kWhite, 1, pulse));
    button(kPlay, DemosPress::play);
  }
  const std::string keys = typing               ? "ENTER TO THE LIST   ESC CLEARS"
                           : page.video_saved() ? "SPACE SCORES   F SEARCH   V VIDEO   E SHOW IT"
                                                : "SPACE SCORES   F SEARCH   O ORDER   V VIDEO";
  k.centred(keys, kKeysTop, kOrange);
  std::vector<std::string> problems;
  if (keys.size() > kFootFit) problems.push_back("the keys run into BACK and PLAY");
  page.set_boxes(std::move(cells), std::move(buttons), std::move(problems));
}

}  // namespace shooters_edge::menu
