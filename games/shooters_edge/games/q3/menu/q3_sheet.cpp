// Quake III Arena's letters for the pages over the whole window (q3_sheet.hpp).
//
// ge:summary Draws Quake III Arena's small letters, titles and round buttons on a whole window
// ge:keywords q3-menu full-screen letters kit round-buttons pulse capitals
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include "shooters_edge/games/q3/menu/q3_sheet.hpp"

#include <algorithm>
#include <cctype>
#include <string>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kYellow = ui::hex(0xffff00), kWhite = ui::hex(0xffffff);
constexpr ui::Color kBlack = ui::hex(0x000000);
constexpr ui::Color kBar{1, 0.4f, 0, 0.3f};  // under the picked line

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

Q3Sheet::Q3Sheet(ui::DrawList& list, const Q3MenuArt& art, const OwnLookFrame& frame)
    : list_(list),
      art_(art),
      pen_{list, layout_},
      width_(static_cast<float>(frame.width)),
      height_(static_cast<float>(frame.height)),
      pulse_(0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0))) {
  // A smaller menu has smaller letters, so more lines: these pages use the whole window anyway.
  layout_.scale =
      (width_ > height_ ? std::min(width_ / 640, height_ / 480) : width_ / (48 * kQ3SmallW)) *
      frame.size.clamped();
  list.rect({0, 0, width_, height_}, frame.in_level ? shade(kBlack, 1, 0.75f) : kBlack);
}

LetterKit Q3Sheet::letters() const {
  const float s = layout_.scale;
  LetterKit k;
  k.w = kQ3SmallW * s, k.h = k.pitch = kQ3SmallH * s, k.title_h = 32 * s;
  k.foot_h = kQ3RoundH * s;
  k.centred = true;
  k.caret = "_";
  k.plain = capitals;
  k.text = [this, s](std::string_view text, float x, float y, LetterInk ink) {
    pen_.small(art_.small, text, x / s, y / s,
               ink == LetterInk::label   ? kOrange
               : ink == LetterInk::lit   ? shade(kYellow, 0.8f + 0.2f * pulse_)
               : ink == LetterInk::value ? kWhite
                                         : shade(kOrange, 0.7f));
  };
  k.title = [this, s](std::string_view text, float x, float y) {
    const bool plate = art_.banner.ready() && art_.banner.spells(text);
    pen_.words(plate ? art_.banner : art_.words, text, x / s, y / s, 1, plate ? kWhite : kRed);
  };
  k.title_wide = [this, s](std::string_view text) {
    const bool plate = art_.banner.ready() && art_.banner.spells(text);
    return (plate ? art_.banner : art_.words).width(text) * s;
  };
  k.mark = [this](const ui::Rect& row, float) { list_.rect(row, kBar); };
  return k;
}

ui::Rect Q3Sheet::round_button(std::string_view name, std::string_view words, float along,
                               bool lit) const {
  const float s = layout_.scale;
  const ui::Rect at{along * (width_ / s - kQ3RoundW), height_ / s - kQ3RoundH, kQ3RoundW,
                    kQ3RoundH};
  if (const ui::Image* image = art_.find(std::string(name) + "_0")) {
    pen_.picture(image, at);
    if (lit) pen_.picture(art_.find(std::string(name) + "_1"), at, shade(kWhite, 1, pulse_));
  } else {
    constexpr float kSize = 0.6f;
    pen_.words(art_.words, words, at.x + (at.w - art_.words.width(words) * kSize) / 2,
               at.y + (at.h - art_.words.height * kSize) / 2, kSize, kRed);
  }
  return pen_.at(at.x, at.y, at.w, at.h);
}

void Q3Sheet::picture(const ui::Image& image, const ui::Rect& box) const {
  const float s = layout_.scale;
  pen_.picture(&image, {box.x / s, box.y / s, box.w / s, box.h / s});
}

}  // namespace shooters_edge::menu
