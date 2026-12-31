// SELECT GAME in Quake III Arena's own letters (q3_look.hpp): the banner over the frames, the rows
// of the list up (games_page.hpp's `lines()`: the games, or one game's original and packs)
// centred between the frames in the small letters its settings pages are written in, orange, the
// one playing white, the focused one yellow behind the blinking arrow, and whose the games are
// along the rights line, which no row reaches: a longer list scrolls.
//
// ge:summary SELECT GAME drawn in Quake III Arena's own letters, its rows' boxes handed back
// ge:keywords q3-menu select-game games-page small-letters scroll original-game mission-pack
// ge:keywords add-game rights-line draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/games_page.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 640, kMiddle = kScreenW / 2;
constexpr float kSmallW = 8, kSmallH = 16;
constexpr float kBannerTop = 16, kListTop = 84, kListFloor = 404;
constexpr float kNoteTop = 430, kFootTop = 450;
constexpr float kStep = 20;  // from a row to the next
constexpr int kFits = static_cast<int>((kListFloor - kListTop) / kStep);
constexpr float kRowWide = 400;
constexpr int kArrow = 13;  // the small letters' cursor
// The two frames: the left one at the screen's edge, the right one eight short of the other edge,
// two higher and five taller.
constexpr float kFrameW = 256, kFrameTop = 78, kFrameTall = 329;
constexpr ui::Rect kFrameLeft{0, kFrameTop, kFrameW, kFrameTall};
constexpr ui::Rect kFrameRight{kScreenW - kFrameW - 8, kFrameTop - 2, kFrameW, kFrameTall + 5};

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kWhite = ui::hex(0xffffff), kDarkRed = ui::hex(0x800000);
constexpr ui::Color kYellow = ui::hex(0xffff00), kPale = ui::hex(0xffb780);

constexpr std::string_view kTitle = "SELECT GAME";
constexpr std::string_view kNotTheirs = "Shooter's Edge is not made or endorsed by id Software.";

// A line of the small letters centred on the middle.
void centred(const Q3Pen& pen, const Q3MenuArt& art, std::string_view text, float y, ui::Color c) {
  pen.small(art.small, text, kMiddle - static_cast<float>(text.size()) * kSmallW / 2, y, c);
}

}  // namespace

void draw_q3_games(ui::DrawList& list, GamesPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame) {
  const Q3Layout l = q3_screen(frame);
  const Q3Pen pen{list, l};
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            ui::hex(0x000000, frame.in_level ? 0.6f : 1.0f));
  pen.picture(art.find("frame2_l"), kFrameLeft);
  pen.picture(art.find("frame1_r"), kFrameRight);
  const bool plate = art.banner.ready() && art.banner.spells(kTitle);
  const Q3Letters& head = plate ? art.banner : art.words;
  pen.words(head, kTitle, kMiddle - head.width(kTitle) / 2, kBannerTop, 1, plate ? kWhite : kRed);

  const std::vector<GameLine> lines = page.lines();
  std::vector<ui::Rect> cells(lines.size());
  const int count = static_cast<int>(lines.size());
  const int first = page.first_line(kFits), shown = std::min(count, kFits);
  const float top =
      kListTop + std::floor((kListFloor - kListTop - kStep * static_cast<float>(shown)) / 2);
  for (int i = first; i < first + shown; i++) {
    const GameLine& g = lines[static_cast<size_t>(i)];
    const float y = top + kStep * static_cast<float>(i - first);
    const bool focus = i == page.selected();
    cells[static_cast<size_t>(i)] = pen.at(kMiddle - kRowWide / 2, y, kRowWide, kStep);
    std::string text = g.text;
    if (const auto most = static_cast<size_t>(kRowWide / kSmallW) - 2; text.size() > most)
      text.resize(most);
    centred(pen, art, text, y + (kStep - kSmallH) / 2,
            focus       ? kYellow
            : g.playing ? kWhite
            : g.remixed ? kPale
                        : kOrange);
    if (focus && (static_cast<int>(std::floor(frame.t * 4)) & 1) == 0)
      pen.sign(art.small, kArrow, kMiddle - (static_cast<float>(text.size()) / 2 + 2) * kSmallW,
               y + (kStep - kSmallH) / 2, kYellow);
  }
  if (const std::string range = page.range_words(first, kFits); !range.empty())
    centred(pen, art, range, kListFloor + 4, kDarkRed);

  // Why the last folder did not load, over whose the games are on the rights line.
  if (!page.note().empty()) {
    std::string n = page.note();
    if (n.size() > 76) n.resize(76);
    centred(pen, art, n, kNoteTop, kOrange);
  }
  centred(pen, art, kNotTheirs, kFootTop, kDarkRed);
  page.set_cells(std::move(cells), {});
}

}  // namespace shooters_edge::menu
