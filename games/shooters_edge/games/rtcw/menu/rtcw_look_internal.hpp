// What the files of Return to Castle Wolfenstein's menu look share (rtcw_look.hpp): a page's
// pieces put down one by one, its colours and sizes, and the art every page stands before.
//
// ge:summary Return to Castle Wolfenstein's menu look: the pen, colours and art its pages share
// ge:keywords rtcw menu own-look page-pen banner bands colours
// ge:skill ui gen3
// ge:test tests/rtcw_look_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_font.hpp"
#include "gen3/screen_field.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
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

// The line of words over a page's window, and the way back under it at the left.
inline constexpr float kStripFoot = 103;
inline constexpr ui::Rect kBackPlace{30, 449, 64, 16};
// A list page's rows (the servers, the recordings).
inline constexpr float kRowTall = 15, kRowFoot = 11, kButtonFoot = 11, kCellPad = 5;
inline constexpr MenuColour kButton{0.3f, 0.5f, 0.2f, 0.3f};
inline constexpr MenuColour kBand{0.5f, 0.5f, 0.5f, 0.2f}, kChosen{0.7f, 0.7f, 0, 0.25f};
inline constexpr MenuColour kYellow{1, 1, 0, 1};

class Page {
 public:
  Page(const MenuFonts& fonts, std::vector<MenuPiece>& out) : fonts_(fonts), out_(out) {}

  // What follows is drawn at `by` of its size, moved towards the point (`x`, `y`): 1, as laid out.
  void shrink(float by, float x = 0, float y = 0) {
    by_ = by;
    x_ = x * (1 - by), y_ = y * (1 - by);
  }
  float shrunk() const { return by_; }
  // Where a box laid out now stands on the field.
  ui::Rect at(const ui::Rect& r) const {
    return {r.x * by_ + x_, r.y * by_ + y_, r.w * by_, r.h * by_};
  }

  void picture(std::string_view name, const ui::Rect& box, const MenuColour& c = kPlain) {
    const ui::Rect r = at(box);
    MenuPiece p;
    p.kind = MenuPieceKind::picture;
    p.rect = {r.x, r.y, r.w, r.h};
    p.picture = name;
    p.colour = c;
    out_.push_back(std::move(p));
  }

  void fill(const ui::Rect& box, const MenuColour& c) {
    const ui::Rect r = at(box);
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
    return static_cast<float>(fonts_.width(words, scale * by_, font_of(style))) / by_;
  }

  void words(std::string text, float x, float foot, float scale, const MenuColour& c,
             int32_t style = 0) {
    MenuPiece p;
    p.kind = MenuPieceKind::text;
    p.text.text = std::move(text);
    p.text.x = x * by_ + x_;
    p.text.y = foot * by_ + y_;
    p.text.scale = scale * by_;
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
  float by_ = 1, x_ = 0, y_ = 0;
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

// The game's menu backdrop covering the window, its shape kept.
inline void whole_backdrop(Page& pen, float wide, float high, bool in_level) {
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

}  // namespace shooters_edge::menu::detail::rtcw_look
