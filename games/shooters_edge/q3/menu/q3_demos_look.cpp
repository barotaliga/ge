// DEMOS in Quake III Arena's letters (q3_look.hpp), over the whole window: the sheet of
// demos_letters.hpp in the game's small letters (the picked line on its bar, pulsing yellow), its
// title in the banner's or the menu's capitals, BACK and PLAY in the window's corners. The boxes
// drawn go back to the page (`DemosPage::set_boxes`), so the pointer works on them.
//
// ge:summary DEMOS drawn over the whole window in Quake III Arena's letters, with BACK and PLAY
// ge:keywords q3-menu demos demo-browser full-screen search folders scoreboard play-button draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/menu/demos_letters.hpp"
#include "shooters_edge/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kYellow = ui::hex(0xffff00), kWhite = ui::hex(0xffffff);
constexpr ui::Color kBlack = ui::hex(0x000000);
constexpr ui::Color kBar{1, 0.4f, 0, 0.3f};     // the bar under the picked line
constexpr float kCornerW = 128, kCornerH = 64;  // BACK and PLAY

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

}  // namespace

void draw_q3_demos(ui::DrawList& list, DemosPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame) {
  // The game's 640 x 480 px over the whole window from its corner; 48 letters across one standing.
  const float w = static_cast<float>(frame.width), h = static_cast<float>(frame.height);
  Q3Layout l;
  l.scale = w > h ? std::min(w / 640, h / 480) : w / (48 * kQ3SmallW);
  const float s = l.scale;
  const Q3Pen pen{list, l};
  const float pulse =
      0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0));
  const ui::Color lit = shade(kYellow, 0.8f + 0.2f * pulse);
  list.rect({0, 0, w, h}, frame.in_level ? shade(kBlack, 1, 0.75f) : kBlack);

  DemosLetters k;
  k.w = kQ3SmallW * s, k.h = k.pitch = kQ3SmallH * s, k.title_h = 32 * s;
  k.foot_side = kCornerW * s, k.foot_h = kCornerH * s;
  k.centred = true;
  k.caret = "_";
  k.plain = capitals;
  k.text = [&](std::string_view text, float x, float y, DemosInk ink) {
    pen.small(art.small, text, x / s, y / s,
              ink == DemosInk::label   ? kOrange
              : ink == DemosInk::lit   ? lit
              : ink == DemosInk::value ? kWhite
                                       : shade(kOrange, 0.7f));
  };
  k.title = [&](std::string_view text, float x, float y) {
    const bool plate = art.banner.ready() && art.banner.spells(text);
    pen.words(plate ? art.banner : art.words, text, x / s, y / s, 1, plate ? kWhite : kRed);
  };
  k.mark = [&](const ui::Rect& row, float) { list.rect(row, kBar); };

  std::vector<DemosButton> corners;
  if (!page.board_up()) {
    const float y = h / s - kCornerH;
    const ui::Rect back{0, y, kCornerW, kCornerH}, play{w / s - kCornerW, y, kCornerW, kCornerH};
    pen.picture(art.find("back_0"), back);
    corners.push_back({pen.at(back.x, back.y, back.w, back.h), DemosPress::back});
    if (!page.in_folders() && page.selection() != nullptr) {
      pen.picture(art.find("play_0"), play);
      pen.picture(art.find("play_1"), play, shade(kWhite, 1, pulse));
      corners.push_back({pen.at(play.x, play.y, play.w, play.h), DemosPress::play});
    }
  }
  draw_demos_letters(list, page, k, frame.width, frame.height, frame.t, std::move(corners));
}

}  // namespace shooters_edge::menu
