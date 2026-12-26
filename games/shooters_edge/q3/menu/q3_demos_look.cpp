// DEMOS in Quake III Arena's own layout (q3_look.hpp): the banner over the frames, the recordings
// in three columns of fourteen in the small letters (the picked one on its bar, pulsing yellow),
// NO DEMOS FOUND. when there are none, the arrows under them turning the place the list is from
// (its name over the list), BACK and PLAY in the corners, what the check said over the arrows.
// The boxes drawn go back to the page (`DemosPage::set_boxes`), so the pointer works on them.
//
// ge:summary DEMOS drawn in Quake III Arena's own layout, its boxes handed back to the page
// ge:keywords q3-menu demos demo-browser three-columns arrows play-button places draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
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
// The list: three columns of fourteen lines from (118, 130), a name sixteen letters wide, the
// columns nineteen letters apart.
constexpr float kListLeft = 118, kListTop = 130, kNameFit = 16, kColumnStep = 19 * kSmallW;
constexpr int kColumns = 3, kLines = 14, kFits = kColumns * kLines;
constexpr float kPlaceTop = kListTop - kSmallH - 10;          // the place's name over the list
constexpr float kNoteTop = kListTop + kLines * kSmallH + 12;  // the check's words under it
constexpr ui::Rect kArrows{kMiddle - 64, 400, 128, 48};
constexpr ui::Rect kBack{0, 416, 128, 64}, kPlay{kScreenW - 128, 416, 128, 64};
constexpr size_t kNoteFit = 60;

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kYellow = ui::hex(0xffff00), kWhite = ui::hex(0xffffff);
constexpr ui::Color kBlack = ui::hex(0x000000);
constexpr ui::Color kBar{1, 0.4f, 0, 0.3f};  // the bar under the picked line

ui::Color shade(ui::Color c, float k, float alpha = 1) {
  return {c.r * k, c.g * k, c.b * k, alpha};
}

std::string capitals(std::string_view s) {
  std::string out;
  for (const char c : s)
    if (std::isprint(static_cast<unsigned char>(c)) != 0)
      out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

// A row as the list shows it: a folder ends in '/', the parent is "..", all in capitals.
std::string shown(const ge::vfs::FolderEntry& e) {
  std::string name = e.name == ".." ? std::string("..") : capitals(e.name);
  if (e.folder && e.name != "..") name += '/';
  if (name.size() > size_t(kNameFit)) name.resize(size_t(kNameFit));
  return name;
}

void centred_small(const Q3Pen& pen, const Q3MenuArt& art, std::string text, float y, ui::Color c) {
  if (text.size() > kNoteFit) text = "..." + text.substr(text.size() - (kNoteFit - 3));
  pen.small(art.small, text, kMiddle - static_cast<float>(text.size()) * kSmallW / 2, y, c);
}

}  // namespace

void draw_q3_demos(ui::DrawList& list, DemosPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame) {
  const Q3Layout l = q3_screen(frame);
  const Q3Pen pen{list, l};
  const float pulse =
      0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0));
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            frame.in_level ? shade(kBlack, 1, 0.6f) : kBlack);
  pen.picture(art.find("frame2_l"), kFrameLeft);
  pen.picture(art.find("frame1_r"), kFrameRight);
  constexpr std::string_view kTitle = "DEMOS";
  const bool plate = art.banner.ready() && art.banner.spells(kTitle);
  const Q3Letters& head = plate ? art.banner : art.words;
  pen.words(head, kTitle, kMiddle - head.width(kTitle) / 2, kBannerTop, 1, plate ? kWhite : kRed);

  // The place the list is from, the arrows turning it.
  const std::vector<std::string> places = page.place_names();
  const int here = page.place();
  const std::string place = here >= 0 && here < static_cast<int>(places.size())
                                ? capitals(places[static_cast<size_t>(here)])
                                : std::string("ELSEWHERE");
  centred_small(pen, art, place, kPlaceTop, kWhite);

  // The rows, a column of fourteen at a time; none: the game's words on the first line's bar.
  std::vector<ui::Rect> cells;
  std::vector<std::string> problems;
  const int first = page.first_row(kFits);
  const std::vector<ge::vfs::FolderEntry>& rows = page.rows();
  const int n = static_cast<int>(rows.size());
  const int picked = page.selected();
  const ui::Color lit = shade(kYellow, 0.8f + 0.2f * pulse);
  for (int r = first; r < n && r < first + kFits; ++r) {
    const int k = r - first, column = k / kLines;
    const float x = kListLeft + kColumnStep * static_cast<float>(column);
    const float y = kListTop + kSmallH * static_cast<float>(k % kLines);
    cells.push_back(pen.at(x - 2, y, kNameFit * kSmallW, kSmallH + 2));
    const bool on = r == picked;
    if (on) list.rect(cells.back(), kBar);
    pen.small(art.small, shown(rows[static_cast<size_t>(r)]), x, y, on ? lit : kOrange);
  }
  const bool files = std::any_of(rows.begin(), rows.end(),
                                 [](const ge::vfs::FolderEntry& e) { return !e.folder; });
  if (n == 0) {
    constexpr std::string_view kNone = "NO DEMOS FOUND.";
    list.rect(pen.at(kListLeft - 2, kListTop, kNameFit * kSmallW, kSmallH + 2), kBar);
    pen.small(art.small, kNone, kListLeft, kListTop, lit);
  } else if (n > kFits) {
    const std::string more = std::to_string(first + 1) + "-" +
                             std::to_string(std::min(n, first + kFits)) + " OF " +
                             std::to_string(n);
    pen.small(art.small, more,
              kListLeft + kColumnStep * kColumns - kColumnStep + kNameFit * kSmallW -
                  static_cast<float>(more.size()) * kSmallW,
              kListTop + kLines * kSmallH, kOrange);
  }

  // What the check said, else the picked recording's whole path.
  if (!page.note().empty())
    centred_small(pen, art, page.note(), kNoteTop, kOrange);
  else if (const ge::vfs::FolderEntry* sel = page.selection(); sel != nullptr && !sel->folder)
    centred_small(pen, art, sel->path, kNoteTop, shade(kOrange, 0.7f));

  // The arrows, BACK, and PLAY while a recording is picked.
  std::vector<DemosButton> buttons;
  pen.picture(art.find("arrows_horz_0"), kArrows);
  buttons.push_back(
      {pen.at(kArrows.x, kArrows.y, kArrows.w / 2, kArrows.h), DemosPress::prev_place});
  buttons.push_back({pen.at(kArrows.x + kArrows.w / 2, kArrows.y, kArrows.w / 2, kArrows.h),
                     DemosPress::next_place});
  pen.picture(art.find("back_0"), kBack);
  buttons.push_back({pen.at(kBack.x, kBack.y, kBack.w, kBack.h), DemosPress::leave});
  if (const ge::vfs::FolderEntry* sel = page.selection(); sel != nullptr && !sel->folder) {
    pen.picture(art.find("play_0"), kPlay);
    pen.picture(art.find("play_1"), kPlay, shade(kWhite, 1, pulse));
    buttons.push_back({pen.at(kPlay.x, kPlay.y, kPlay.w, kPlay.h), DemosPress::open});
  }
  if (n > 0 && !files && !page.in_packs() && first == 0 && n > kFits)
    problems.push_back("DEMOS lists more folders than one page holds and no recordings");
  page.set_boxes(std::move(cells), std::move(buttons), std::move(problems));
}

}  // namespace shooters_edge::menu
