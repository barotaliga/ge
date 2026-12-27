// What the files of Return to Castle Wolfenstein's menu look share (rtcw_look.hpp): a page's
// pieces put down one by one, its colours and sizes, and the art every page stands before.
//
// ge:summary Return to Castle Wolfenstein's menu look: the pen, colours and art its pages share
// ge:keywords rtcw menu own-look page-pen banner bands colours
// ge:skill ui gen3
// ge:test tests/rtcw_look_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_font.hpp"
#include "gen3/screen_field.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::menu::detail::rtcw_look {

namespace ui = ge::ui;
using ge::gen3::kFieldWide;
using ge::gen3::MenuColour;
using ge::gen3::MenuFonts;
using ge::gen3::MenuPiece;
using ge::gen3::MenuPieceKind;

inline constexpr float kWordScale = 0.23f, kRowScale = 0.22f;
// The words outside the window: the normal font whatever their size, a deep shadow under them.
inline constexpr int32_t kNormalFont = 1, kShadowed = 6;

inline constexpr MenuColour kPlain{1, 1, 1, 1}, kPale{0.9f, 0.9f, 0.9f, 0.9f};
inline constexpr MenuColour kDim{0.6f, 0.6f, 0.6f, 0.6f};

inline constexpr MenuColour kShade{0, 0, 0, 0.25f}, kEdge{0.5f, 0.5f, 0.5f, 0.5f};
inline constexpr MenuColour kShadeInLevel{0, 0, 0, 0.5f};  // the game behind it is brighter

inline constexpr MenuColour kRowBack{1, 1, 1, 0.07f}, kRowLit{1, 1, 1, 0.18f};

// A list page (the servers, the recordings): its window on the field, the line of words over it,
// the two boxes said in along its foot, and the words under it at both sides.
inline constexpr ui::Rect kListFrame{20, 115, 600, 300};
inline constexpr float kStripFoot = 103;
inline constexpr ui::Rect kListFoot{kListFrame.x, kListFrame.y + 299, kListFrame.w, 17};
inline constexpr float kListFootSplit = 264;
inline constexpr ui::Rect kBackPlace{kListFrame.x + 10, kListFrame.y + 334, 64, 16},
    kJoinPlace{kListFrame.x + 531, kListFrame.y + 334, 64, 16};
inline constexpr float kRowTall = 15, kRowFoot = 11, kButtonFoot = 11, kCellPad = 5;
inline constexpr MenuColour kButton{0.3f, 0.5f, 0.2f, 0.3f};
inline constexpr MenuColour kBand{0.5f, 0.5f, 0.5f, 0.2f}, kChosen{0.7f, 0.7f, 0, 0.25f};
inline constexpr MenuColour kYellow{1, 1, 0, 1};

class Page {
 public:
  Page(const MenuFonts& fonts, std::vector<MenuPiece>& out) : fonts_(fonts), out_(out) {}

  void picture(std::string_view name, const ui::Rect& r, const MenuColour& c = kPlain) {
    MenuPiece p;
    p.kind = MenuPieceKind::picture;
    p.rect = {r.x, r.y, r.w, r.h};
    p.picture = name;
    p.colour = c;
    out_.push_back(std::move(p));
  }

  void fill(const ui::Rect& r, const MenuColour& c) {
    MenuPiece p;
    p.rect = {r.x, r.y, r.w, r.h};
    p.colour = c;
    out_.push_back(std::move(p));
  }

  void frame(const ui::Rect& r, const MenuColour& c) {
    fill({r.x, r.y, r.w, 1}, c);
    fill({r.x, r.y + r.h - 1, r.w, 1}, c);
    fill({r.x, r.y + 1, 1, r.h - 2}, c);
    fill({r.x + r.w - 1, r.y + 1, 1, r.h - 2}, c);
  }

  float width(std::string_view words, float scale, int32_t style = 0) const {
    return static_cast<float>(fonts_.width(words, scale, font_of(style)));
  }

  void words(std::string text, float x, float foot, float scale, const MenuColour& c,
             int32_t style = 0) {
    MenuPiece p;
    p.kind = MenuPieceKind::text;
    p.text.text = std::move(text);
    p.text.x = x;
    p.text.y = foot;
    p.text.scale = scale;
    p.text.style = style;
    p.text.font = font_of(style);
    p.text.colour = c;
    out_.push_back(std::move(p));
  }

  // A row's words in the middle of `box`, cut to it.
  void centred(std::string text, const ui::Rect& box, float foot, const MenuColour& c = kPlain) {
    text = cut(std::move(text), kRowScale, box.w);
    const float x = box.x + (box.w - width(text, kRowScale)) / 2;
    words(std::move(text), x, foot, kRowScale, c);
  }

  // `text` cut to what `room` holds.
  std::string cut(std::string text, float scale, float room) const {
    while (!text.empty() && width(text, scale) > room) text.pop_back();
    return text;
  }

 private:
  static int32_t font_of(int32_t style) { return style == kShadowed ? kNormalFont : 0; }

  const MenuFonts& fonts_;
  std::vector<MenuPiece>& out_;
};

// The dark top with the flaming name between its two gold lines.
inline void banner(Page& p) {
  p.picture("BLACKGRAD", {0, -4, kFieldWide, 132});
  p.picture("FLAME", {210, 20, 220, 67});
  p.picture("WOLFFLAMELOGO", {200, -5, 240, 120});
  p.picture("gold_line", {0, 76, 226, 10});
  p.picture("gold_line", {414, 76, 230, 10});
}

inline void bands(Page& p) {
  p.picture("band2", {360, 20, 128, 640});
  p.picture("bands", {0, -480, kFieldWide, 1024});
}

// What a list page stands before, and its empty window.
inline void list_window(Page& p, const OwnLookFrame& frame) {
  if (!frame.in_level) {
    p.fill({0, 0, kFieldWide, ge::gen3::kFieldHigh}, {0, 0, 0, 1});
    p.picture("menu_select", {0, 0, kFieldWide, ge::gen3::kFieldHigh});
    bands(p);
  }
  banner(p);
  if (!frame.in_level) p.picture("BLACKGRAD", {0, 420, kFieldWide, -128});
  p.fill(kListFrame, frame.in_level ? kShadeInLevel : kShade);
  p.frame(kListFrame, kEdge);
}

// What is said along a list's foot: how far it has come, and of the row picked.
inline void list_foot(Page& p, const std::string& state, const std::string& said) {
  p.fill(kListFoot, {0, 0, 0, 0.15f});
  const float rest = kListFoot.w - kListFootSplit, right = kListFoot.x + kListFootSplit;
  p.frame({kListFoot.x, kListFoot.y, kListFootSplit, kListFoot.h}, kEdge);
  p.frame({right, kListFoot.y, rest, kListFoot.h}, kEdge);
  p.words(p.cut(state, kRowScale, kListFootSplit - 2 * kCellPad), kListFoot.x + kCellPad,
          kListFoot.y + 13, kRowScale, kPlain);
  p.words(p.cut(said, kRowScale, rest - 2 * kCellPad), right + kCellPad, kListFoot.y + 13,
          kRowScale, kPlain);
}

}  // namespace shooters_edge::menu::detail::rtcw_look
