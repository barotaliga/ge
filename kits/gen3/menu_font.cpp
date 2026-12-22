// The generation's font files read, and text measured and laid out as letter boxes.
//
// ge:summary Font files read; a text's width, height and letter boxes on the 640 x 480 field
// ge:keywords menu-font fontimage glyph text-width text-height colour-mark shadow menu_letters
// ge:skill gen3 ui
// ge:test tests/gen3_menu_draw_test.cpp
#include "gen3/menu_font.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>

namespace ge::gen3 {

namespace {

constexpr size_t kLetterBytes = 80, kPictureBytes = 32, kNameBytes = 64;
constexpr size_t kFileBytes = 256 * kLetterBytes + 4 + kNameBytes;

uint32_t word_at(std::span<const uint8_t> b, size_t at) {
  return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
         uint32_t(b[at + 3]) << 24;
}
int32_t int_at(std::span<const uint8_t> b, size_t at) { return int32_t(word_at(b, at)); }
float float_at(std::span<const uint8_t> b, size_t at) {
  return std::bit_cast<float>(word_at(b, at));
}

// The colour a mark's letter names: three bits from '0' on, red, green and blue in turn.
MenuColour marked_colour(char letter, float alpha) {
  const int bits = (letter - '0') & 7;
  return {float(bits & 1), float(bits >> 1 & 1), float(bits >> 2 & 1), alpha};
}

// Hands `letter(byte)` every letter shown and `mark(letter)` every colour mark's.
template <class Letter, class Mark>
void walk(std::string_view text, int32_t most, const Letter& letter, const Mark& mark) {
  int32_t shown = 0;
  for (size_t i = 0; i < text.size() && (most <= 0 || shown < most);) {
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^') {
      mark(text[i + 1]);
      i += 2;
      continue;
    }
    letter(static_cast<uint8_t>(text[i++]));
    ++shown;
  }
}

}  // namespace

std::string menu_font_path(int32_t points) {
  return "fonts/fontImage_" + std::to_string(points > 0 ? points : 12) + ".dat";
}

bool read_menu_font(std::span<const uint8_t> bytes, MenuFontSheet& out) {
  if (bytes.size() != kFileBytes) return false;
  for (size_t i = 0; i < out.glyphs.size(); ++i) {
    const auto b = bytes.subspan(i * kLetterBytes, kLetterBytes);
    MenuGlyph& g = out.glyphs[i];
    g.height = int_at(b, 0);
    g.top = int_at(b, 4);
    g.advance = int_at(b, 16);
    g.w = int_at(b, 20);
    g.h = int_at(b, 24);
    g.s1 = float_at(b, 28);
    g.t1 = float_at(b, 32);
    g.s2 = float_at(b, 36);
    g.t2 = float_at(b, 40);
    const auto name = b.subspan(kLetterBytes - kPictureBytes);
    g.picture.assign(name.begin(), std::find(name.begin(), name.end(), uint8_t(0)));
  }
  out.scale = float_at(bytes, out.glyphs.size() * kLetterBytes);
  return true;
}

void open_menu_fonts(const MenuGlobals& globals, const ScriptOpen& open, MenuFonts& out) {
  const auto read = [&](const MenuFont& font, MenuFontSheet& sheet) {
    std::string body;
    if (font.name.empty() || !open || !open(menu_font_path(font.points), body)) return;
    read_menu_font({reinterpret_cast<const uint8_t*>(body.data()), body.size()}, sheet);
  };
  read(globals.font, out.normal);
  read(globals.small_font, out.small);
  read(globals.big_font, out.big);
  read(globals.handwriting, out.handwriting);
}

const MenuFontSheet& MenuFonts::pick(float scale, int32_t number) const {
  switch (number) {
    case 1:
      return normal;
    case 2:
      return big;
    case 3:
      return small;
    case 4:
      return handwriting;
    default:
      break;
  }
  if (scale <= small_limit) return small;
  if (scale > big_limit || (big_at_limit && scale == big_limit)) return big;
  return normal;
}

int32_t MenuFonts::width(std::string_view text, float scale, int32_t number, int32_t most) const {
  const MenuFontSheet& font = pick(scale, number);
  int32_t sum = 0;
  walk(text, most, [&](uint8_t c) { sum += font.glyphs[c].advance; }, [](char) {});
  return static_cast<int32_t>(static_cast<float>(sum) * (scale * font.scale));
}

int32_t MenuFonts::height(std::string_view text, float scale, int32_t number, int32_t most) const {
  const MenuFontSheet& font = pick(scale, number);
  int32_t tallest = 0;
  walk(
      text, most, [&](uint8_t c) { tallest = std::max(tallest, font.glyphs[c].height); },
      [](char) {});
  return static_cast<int32_t>(static_cast<float>(tallest) * (scale * font.scale));
}

void menu_letters(const MenuFonts& fonts, const MenuTextRun& run, std::vector<MenuLetter>& out) {
  const MenuFontSheet& font = fonts.pick(run.scale, run.font);
  const float size = run.scale * font.scale;
  float shadow = 0;
  if (run.style == kMenuShadow) shadow = 1;
  if (run.style == kMenuShadowMore) shadow = 2;
  float x = run.x;
  MenuColour colour = run.colour;
  walk(
      run.text, run.most,
      [&](uint8_t c) {
        const MenuGlyph& g = font.glyphs[c];
        if (c < fonts.first_drawn) return;
        MenuLetter l;
        l.rect = {x, run.y - size * static_cast<float>(g.top), static_cast<float>(g.w) * size,
                  static_cast<float>(g.h) * size};
        l.s1 = g.s1;
        l.t1 = g.t1;
        l.s2 = g.s2;
        l.t2 = g.t2;
        l.picture = g.picture;
        if (shadow > 0) {
          MenuLetter under = l;
          under.rect.x += shadow;
          under.rect.y += shadow;
          under.colour = {0, 0, 0, colour[3]};
          out.push_back(under);
        }
        l.colour = colour;
        out.push_back(l);
        x += static_cast<float>(g.advance) * size;
      },
      [&](char mark) { colour = marked_colour(mark, run.colour[3]); });
}

}  // namespace ge::gen3
