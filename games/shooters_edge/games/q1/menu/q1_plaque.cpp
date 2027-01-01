// Quake's menu plaque drawn large (q1_plaque.hpp). Every pixel is worked out from a few covers,
// 0 to 1: the slab's own, the letters', and the sign's two (its worn plate and its letters).
//
// ge:summary The plaque's stone, edge, cut letters and traced sign, pixel by pixel
// ge:keywords menu q1 qplaque plaque stone slab carved engraved shadow lip sign cover grain
// ge:skill ui
// ge:test tests/shooters_edge_menu_pages_test.cpp
#include "shooters_edge/games/q1/menu/q1_plaque.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/carved_sheet.hpp"
#include "shooters_edge/games/q1/menu/q1_copper_letters.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::classic::edge_at;
using ge::classic::enlarge;
using ge::classic::rub_out;
using ge::classic::Sheet;
using ge::classic::stone_noise;
using ge::classic::under_edge;
using Rgb = std::array<float, 3>;

constexpr int kW = 32, kH = 144;
// The paintings the shapes were measured on (`print_of`).
constexpr uint64_t kPlaquePrint = 0x499f53e9dfbd8c82ULL;

constexpr uint64_t kWallPrint = 0x4a7aa53dea02f365ULL;

// About where the wall's sign lies, in the wall's texels: its exact edge is the painting's, this
// keeps the stone's own pits out of it.
constexpr std::string_view kSign =
    "M121 11 Q84 32 82.5 66 Q82 100 112 125 Q130 138 154.5 140 L155 158 L164 199.5 H168 L172 160 "
    "L176 141 Q206 138 226 118 Q245 97 245 64 Q244 33 211 13 Q233 34 234.5 60 Q233 86 209 107 "
    "Q194 116 175 117 V96 Q176 90 188 87 V85 H141 V87 Q152 90 153 96 V117 Q134 116 117 104 "
    "Q93 84 92 56 Q94 30 121 11 Z";

// The letters as they are cut in the painting, in its texels: stems and strokes parted where the
// stone between them was left standing.
constexpr std::string_view kLetters =
    // Q: the sign's horns, its bowl and the nail through it
    "M10.9 3.9 Q5 6.6 5 11.6 Q5 18.6 14 19.8 Q14.6 23.4 15.5 26.4 Q16.4 23.4 17 19.8 "
    "Q26 18.6 26 11.6 Q26 6.6 20.1 3.9 Q24 7.4 24 10.8 Q23.4 15.2 17 15.8 V13.6 Q17 12.4 18.2 12.2 "
    "V11 H12.8 V12.2 Q14 12.4 14 13.6 V15.8 Q7.6 15.2 7 10.8 Q7 7.4 10.9 3.9 Z "
    // U
    "M6 31 H12 V31.8 Q11 32 11 33 V40 Q11 43.4 14.9 45 H13 Q7 44 7 39 V33 Q7 32 6 31.8 Z "
    "M19 31 H25 V31.8 Q24 32 24 33 V39 Q24 44 18 45 H16.1 Q20 43.4 20 40 V33 Q20 32 19 31.8 Z "
    // A
    "M14.5 49.8 L22.6 64 Q23.4 65.2 25 65.3 V66 H17.2 V65.3 Q18.4 65 18 63.6 Q17.2 61.2 14.6 61.2 "
    "Q11.8 61.2 11 63.6 Q10.6 65 11.2 65.3 V66 H6 V65.3 Q7.3 65 8 63.6 Z "
    "M13.9 55.6 L11.9 60 H16.6 Z "
    // K
    "M6 73 H12 V73.8 Q11 74 11 75 V78.6 Q12.2 79.2 14.6 79.3 V80.1 Q11.8 80.2 11 81.6 V85 "
    "Q11 86 12 86.2 V87 H6 V86.2 Q7 86 7 85 V75 Q7 74 6 73.8 Z "
    "M27 70.6 L16.2 79 V80 Q19.4 80.4 21.4 82.8 Q23.4 85.4 24 89.4 H25 Q25.6 82 20.4 78.4 Z "
    // E
    "M6 94 H12 V94.8 Q11 95 11 96 V98.6 Q11.6 99.8 15 100.1 V100.9 Q11.8 101 11 102.6 "
    "Q11.2 106.4 16 108 H13 Q7 107 7 102 V96 Q7 95 6 94.8 Z M17 94 H24.2 V98.4 "
    "Q22.4 95.4 17 95.1 Z M17 108 Q23.8 107 24.1 103 H25 V108 Z";
// The sign's ground: its columns and rows.
constexpr int kSignX0 = 1, kSignX1 = 31, kSignY0 = 114, kSignY1 = 142;
// The slab's bevel: a dark side, then a lit line.
constexpr float kSide = 1.6f, kBevel = 1.1f;

// The painting's colours, by what they are on it.
constexpr Rgb kStone = {49, 39, 25}, kStoneDark = {30, 23, 12}, kStoneLit = {108, 84, 66};
constexpr Rgb kDeep = {9, 8, 2}, kFloor = {68, 31, 16}, kFloorLit = {98, 52, 33};
constexpr Rgb kLip = {134, 88, 66};
constexpr Rgb kWallFloor = {20, 11, 11}, kWallFloorLit = {27, 17, 13};
constexpr Rgb kPlate = {94, 46, 27}, kPlateDark = {44, 21, 10};

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float ease(float a, float b, float v) {
  const float t = clamp01((v - a) / (b - a));
  return t * t * (3 - 2 * t);
}
Rgb mix(const Rgb& a, const Rgb& b, float t) {
  return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t};
}
Rgb times(const Rgb& a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }

// The FNV-1a print of a picture's pixels.
uint64_t print_of(const ui::Image& img) {
  uint64_t print = 0xcbf29ce484222325ULL;
  for (const uint8_t b : img.rgba) print = (print ^ b) * 0x100000001b3ULL;
  return print;
}

// Each pixel of `depth` inside `hollow` as the mean of those up to `r` pixels beside it: an edge's
// chips throw no streaks.
Sheet beside(const Sheet& depth, const Sheet& hollow, int r) {
  Sheet out(depth.w, depth.h);
  for (int y = 0; y < out.h; y++) {
    float sum = 0, in = 0;
    const auto take = [&](int x, float k) {
      const float cover = hollow.get(x, y);
      sum += k * cover * depth.get(x, y), in += k * cover;
    };
    for (int x = -r; x < r; x++) take(x, 1);
    for (int x = 0; x < out.w; x++) {
      take(x + r, 1);
      out.at(x, y) = in > .5f ? sum / in : 0;
      take(x - r, -1);
    }
  }
  return out;
}

void put(ui::Image& out, int x, int y, const Rgb& c) {
  const size_t at =
      static_cast<size_t>(y) * static_cast<size_t>(out.width) + static_cast<size_t>(x);
  for (size_t k = 0; k < 3; k++)
    out.rgba[at * 4 + k] = static_cast<uint8_t>(std::clamp(c[k] + .5f, 0.0f, 255.0f));
  out.rgba[at * 4 + 3] = 255;
}

}  // namespace

ui::Image large_plaque(const ui::Image& small, int d) {
  if (small.width != kW || small.height != kH || d < 1) return {};
  if (print_of(small) != kPlaquePrint) return {};

  Sheet letters(kW * d, kH * d);
  letters.v = outline_cover(kLetters, letters.w, letters.h, static_cast<float>(d));
  const Sheet under = under_edge(letters, d, true), over = under_edge(letters, d, false);

  // The sign: how much of a texel is its orange, and how much is plate at all.
  Sheet orange(kW, kH), plate(kW, kH), worn(kW, kH);
  Rgb ink{};
  float inks = 0;
  for (int y = kSignY0; y < kSignY1; y++)
    for (int x = kSignX0; x < kSignX1; x++) {
      const uint8_t* p = &small.rgba[static_cast<size_t>(y * kW + x) * 4];
      orange.at(x, y) = clamp01((static_cast<float>(p[0]) - 95) / 80);
      worn.at(x, y) = clamp01((static_cast<float>(p[0]) - 25) / 110);
      plate.at(x, y) = clamp01(static_cast<float>(p[0]) / 50);
      if (p[0] > 165)
        for (size_t k = 0; k < 3; k++) ink[k] += static_cast<float>(p[k]);
      inks += p[0] > 165 ? 1.0f : 0.0f;
    }
  // The plate's own worn spots are no part of the letters, nor are pits in them.
  rub_out(orange, 14, 5);
  const Rgb gold = inks > 0 ? times(ink, 1 / inks) : Rgb{175, 99, 47};
  const Sheet sign = edge_at(enlarge(orange, d), .5f), ground = edge_at(enlarge(plate, d), .5f);
  const Sheet wear = enlarge(worn, d);

  ui::Image out = ui::make_image(kW * d, kH * d, {0, 0, 0, 1});
  const float unit = static_cast<float>(d);
  const auto px = [d](float texels) {
    return static_cast<int>(std::lround(texels * static_cast<float>(d)));
  };
  for (int y = 0; y < out.height; y++)
    for (int x = 0; x < out.width; x++) {
      const float tx = (static_cast<float>(x) + .5f) / unit,
                  ty = (static_cast<float>(y) + .5f) / unit;
      // The stone: slow changes, blots, and a grain as fine as the drawing.
      const float slow = stone_noise(tx, ty, 9, 1), blot = stone_noise(tx, ty, 2.6f, 2);
      const float fine = stone_noise(tx, ty, .45f, 3) * .6f + stone_noise(tx, ty, .2f, 4) * .4f;
      // Its dents, lit from above: where the ground rises toward the eye it is lighter.
      const auto dent = [&](float cell, float step, uint32_t seed) {
        return stone_noise(tx, ty + step, cell, seed) - stone_noise(tx, ty - step, cell, seed);
      };
      const float dents = dent(3.4f, .7f, 8) * .16f + dent(1.3f, .3f, 9) * .11f;
      const float stone = 1 + .08f * slow + .05f * blot + .09f * fine + dents;
      Rgb c = times(kStone, stone);
      // Its edge, a little uneven: the side falls away dark, the bevel's crest catches the light.
      const float wave = .22f * stone_noise(tx, ty, 3.1f, 5) + .10f * stone_noise(tx, ty, .9f, 6);
      const float in = std::min({tx, static_cast<float>(kW) - tx, ty + .8f}) + wave;
      const float foot = 142 - ty;
      const float crest =
          ease(kSide - .35f, kSide, in) * (1 - ease(kSide + kBevel - .5f, kSide + kBevel, in));
      const bool top = ty + .8f < std::min(tx, static_cast<float>(kW) - tx);
      c = mix(c, times(kStoneLit, stone * (top ? 1 : .68f + .1f * blot)),
              crest * (top ? .95f : .8f));
      c = mix(times(kStoneDark, stone), c, ease(kSide - .35f, kSide, in));
      // A hollow: dark under its upper edge, its floor lit toward the lower one, and a lip of
      // stone below it that the light strikes.
      const float hole = letters.get(x, y);
      const float above = letters.get(x, y - px(1));
      const float lip = above * (1 - hole);
      c = mix(c, times(kLip, stone * (.9f + .12f * fine)), lip * .95f);
      if (hole > 0) {
        const float in_shade = under.get(x, y) + .12f * blot, low = over.get(x, y);
        Rgb f = mix(kFloorLit, kFloor, ease(0, 3.2f, low + .5f * blot));
        f = times(f, 1 + .14f * fine + .14f * slow + .10f * blot);
        f = mix(kDeep, f, .22f * ease(1, 1.3f, in_shade) + .78f * ease(1.1f, 4.2f, in_shade));
        c = mix(c, f, hole);
      }
      // The sign's black ground, its worn plate and its letters.
      if (x >= kSignX0 * d && x < kSignX1 * d && y >= kSignY0 * d && y < kSignY1 * d) {
        const float rub = wear.get(x, y) + .16f * stone_noise(tx, ty, 1.1f, 7) + .1f * fine;
        c = mix({0, 0, 0}, times(mix(kPlateDark, kPlate, clamp01(rub)), 1 + .12f * fine),
                ground.get(x, y));
        const float lid = sign.get(x, y), up = sign.get(x, y - px(.3f)),
                    down = sign.get(x, y + px(.3f));
        Rgb g = times(gold, 1 + .05f * slow + .05f * blot + .05f * fine);
        g = times(g, 1 + .16f * (1 - up) - .22f * (1 - down));
        c = mix(c, g, lid);
      }
      if (foot < 0) c = times({13, 11, 6}, 1 + .2f * fine);
      put(out, x, y, c);
    }
  return out;
}

ui::Image large_wall(const ui::Image& small, const ui::Image& enhanced, int d) {
  const int w = small.width, h = small.height;
  if (w != 320 || h != 200 || d < 1 || enhanced.width < w || enhanced.width % w != 0) return {};
  if (print_of(small) != kWallPrint) return {};
  // The sign: dark, and about where it is known to lie, half each, so neither a pit beside it nor
  // a chip of light in it moves its edge far.
  const std::vector<float> about = outline_cover(kSign, w, h, 1);
  Sheet dark(w, h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const size_t at = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
      const uint8_t* p = &small.rgba[at * 4];
      const float light = .3f * static_cast<float>(p[0]) + .6f * static_cast<float>(p[1]) +
                          .1f * static_cast<float>(p[2]);
      dark.at(x, y) = .36f * clamp01((21 - light) / 12 + .5f) + .64f * about[at];
    }
  rub_out(dark, 400, 60);
  const Sheet hollow = edge_at(enlarge(dark, d), .5f);
  const Sheet under = beside(under_edge(hollow, d, true), hollow, d * 2);
  const Sheet over = beside(under_edge(hollow, d, false), hollow, d * 2);
  ui::Image out = ui::make_image(w * d, h * d, {0, 0, 0, 1});
  const float unit = static_cast<float>(d),
              step = static_cast<float>(enhanced.width) / static_cast<float>(out.width);
  for (int y = 0; y < out.height; y++)
    for (int x = 0; x < out.width; x++) {
      const float tx = (static_cast<float>(x) + .5f) / unit,
                  ty = (static_cast<float>(y) + .5f) / unit;
      const float fine = stone_noise(tx, ty, .45f, 3) * .6f + stone_noise(tx, ty, .2f, 4) * .4f;
      // The stone as it was enhanced, with a grain as fine as the drawing.
      const float sx = std::clamp((static_cast<float>(x) + .5f) * step - .5f, 0.0f,
                                  static_cast<float>(enhanced.width - 1));
      const float sy = std::clamp((static_cast<float>(y) + .5f) * step - .5f, 0.0f,
                                  static_cast<float>(enhanced.height - 1));
      const int x0 = static_cast<int>(sx), y0 = static_cast<int>(sy);
      const int x1 = std::min(x0 + 1, enhanced.width - 1),
                y1 = std::min(y0 + 1, enhanced.height - 1);
      const auto at = [&](int px, int py) {
        const uint8_t* p =
            &enhanced.rgba[(static_cast<size_t>(py) * static_cast<size_t>(enhanced.width) +
                            static_cast<size_t>(px)) *
                           4];
        return Rgb{static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
      };
      const float u = sx - static_cast<float>(x0), v = sy - static_cast<float>(y0);
      Rgb c = mix(mix(at(x0, y0), at(x1, y0), u), mix(at(x0, y1), at(x1, y1), u), v);
      c = times(c, 1 + .16f * fine);
      if (const float hole = hollow.get(x, y); hole > 0) {
        const float blot = stone_noise(tx, ty, 6, 2);
        const float in_shade = under.get(x, y) + 1.2f * blot;
        Rgb f = mix(kWallFloorLit, kWallFloor, ease(0, 9, over.get(x, y) + blot));
        f = times(f, 1 + .16f * fine + .12f * blot);
        f = mix({0, 0, 0}, f, ease(2.5f, 8, in_shade));
        c = mix(c, f, hole);
      }
      put(out, x, y, c);
    }
  return out;
}

}  // namespace shooters_edge::menu
