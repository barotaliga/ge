// The list pages in the classic look (classic_pages.hpp): the frame they share, and the game's
// letters as the kit of the pages over the whole window (letter_sheet.hpp).
//
// ge:summary The classic list pages' frame, and the game's glyph sheet as a letter kit
// ge:keywords menu classic list glyph-rows cursor footer letter-kit letter-scale
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/classic_pages.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

// Screen px a glyph's px: whole, from 80 to 120 letters across a window lying down and 45 across
// one standing up; a player's own menu size makes it larger or smaller in step.
float letter_scale(const ClassicArt& art, int width, int height) {
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float fit = w > h ? std::min(w / 800, h / 420) : w / 360;
  float scale = std::max(1.0f, std::floor(fit + 0.4f));
  if (art.scale > 0) {
    const float menu = std::max(1.0f, std::floor(std::min(w / 320, h / art.screen_height())));
    scale = std::clamp(std::round(scale * art.scale / menu), 1.0f, std::max(1.0f, w / 320));
  } else {
    scale = std::max(1.0f, std::round(scale * art.size.clamped()));  // the player's `menu_scale`
  }
  return scale;
}

}  // namespace

std::string glyph_safe(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7f) c = '?';
  return out;
}

std::string fit_chars(std::string_view s, size_t n, bool left) {
  if (s.size() <= n) return std::string(s);
  if (n <= 2) return std::string(s.substr(0, n));
  if (left) return ".." + std::string(s.substr(s.size() - (n - 2)));
  return std::string(s.substr(0, n - 2)) + "..";
}

void two_rows(const ClassicPen& pen, std::string_view note, float x, float y, size_t n, bool alt) {
  const std::string s = glyph_safe(note);
  if (s.size() <= n) {
    pen.text(s, x, y, alt);
    return;
  }
  size_t cut = s.rfind(' ', n);
  if (cut == std::string::npos || cut < n / 2) cut = n;
  pen.text(s.substr(0, cut), x, y, alt);
  pen.text(fit_chars(s.substr(cut == n ? cut : cut + 1), n), x, y + 8, alt);
}

void classic_list_frame(const ClassicPen& pen, std::string_view page, std::string_view carved,
                        std::string_view words) {
  pen.dl.rect({0, 0, static_cast<float>(pen.dl.width()), static_cast<float>(pen.dl.height())},
              ui::hex(0x000000, 0.6f));
  for (const ClassicArt::Decor& d : pen.art.decor)
    if (d.page == page) pen.picture(pen.art.find(d.picture), d.x, d.y);
  classic_title(pen, {.page = page, .words = words, .carved = carved, .list = true});
}

void classic_cursor(const ClassicPen& pen, float y, double t) {
  pen.glyph(static_cast<uint8_t>(12 + (static_cast<int>(std::floor(t * 4)) & 1)), kListLeft, y);
}

LetterKit classic_letters(ui::DrawList& list, const ClassicArt& art, int width, int height,
                          double t) {
  ClassicLayout l;
  l.scale = letter_scale(art, width, height);
  const float s = l.scale;
  LetterKit k;
  k.w = art.glyph_width * s, k.h = 8 * s, k.pitch = 10 * s, k.title_h = 16 * s;
  k.caret = "\x0b";
  k.plain = [](std::string_view text) { return glyph_safe(ge::classic::plain_text(text)); };
  k.text = [&list, &art, l](std::string_view text, float x, float y, LetterInk ink) {
    ClassicPen{list, art, l}.text(text, x / l.scale, y / l.scale, ink == LetterInk::label,
                                  ink == LetterInk::faded ? 0.6f : 1.0f);
  };
  k.title = [&list, &art, l](std::string_view text, float x, float y) {
    ClassicPen{list, art, l}.big_text(text, x / l.scale, y / l.scale);
  };
  k.mark = [&list, &art, l, t](const ui::Rect& row, float x) {
    list.rect(row, ui::hex(0xffffff, 0.12f));
    const int frame = static_cast<int>(std::floor(t * 4)) & 1;
    ClassicPen{list, art, l}.glyph(static_cast<uint8_t>(12 + frame),
                                   x / l.scale - art.glyph_width * 1.25f, row.y / l.scale + 1);
  };
  return k;
}

}  // namespace shooters_edge::menu
