// The packs' letters drawn large (games/shooters_edge/classic/letters_traced.hpp), on glyphs made
// here: a straight stroke stays straight, as wide as it was and where it was; a stair of steps
// comes out as one slope; a stem below a bowl ends square; a glyph keeps clear of its neighbours'
// cells; letters that fade at their sides come out with a side a pixel wide and the pattern painted
// in them; and which pictures are letters at all.
//
// ge:summary Tests letters drawn large: strokes straight, stairs as slopes, cells apart, soft sides
// ge:keywords test enhance letters trace_glyph_sheet trace_glyph lettering_of stair slope
// ge:skill enhance testing
#include <cstdlib>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/letters_traced.hpp"
#include "shooters_edge/enhance/pictures.hpp"

namespace ce = ge::enhance;
using ge::assets::Image;

namespace {

constexpr int kScale = 4, kCell = 8, kSheet = 16 * kCell;

Image clear(int w, int h) {
  Image img;
  img.width = w;
  img.height = h;
  img.rgba.assign(size_t(w) * size_t(h) * 4, 0);
  return img;
}

void put(Image& img, int x, int y, uint8_t alpha = 255) {
  uint8_t* p = &img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4];
  p[0] = 200, p[1] = 120, p[2] = 40, p[3] = alpha;
}

int alpha(const Image& img, int x, int y) {
  return img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4 + 3];
}

// The first column of row `y` from `x` on that is more seen than not; `end` when none is.
int side(const Image& img, int x, int end, int y) {
  while (x < end && alpha(img, x, y) < 128) x++;
  return x;
}

}  // namespace

TEST(the_cursor_is_an_arrowhead_with_straight_sides) {
  // Quake's: seven rows that step out to a point and back, in the cell of the sheet's 13th sign.
  Image sheet = clear(kSheet, kSheet);
  const int cx = 13 * kCell, ends[] = {3, 5, 7, 7, 7, 5, 3};
  for (int y = 0; y < 7; y++)
    for (int x = 1; x < ends[y]; x++) put(sheet, cx + x, 1 + y);
  const Image big = ge::classic::trace_glyph_sheet(sheet, 8);
  const auto run = [&](int y) {
    int n = 0;
    for (int x = 0; x < kCell * 8; x++) n += alpha(big, cx * 8 + x, y) > 127;
    return n;
  };
  for (int y = 10; y < 32; y++) CHECK(run(y + 1) >= run(y) && run(y + 1) <= run(y) + 3);
  CHECK(run(32) > 40);
  // Anything else there is a letter like the rest.
  Image bar = clear(kSheet, kSheet);
  for (int y = 1; y < 7; y++) put(bar, cx + 3, y);
  CHECK(alpha(ge::classic::trace_glyph_sheet(bar, 8), (cx + 3) * 8 + 4, 24) == 255);
}

TEST(a_straight_stroke_stays_where_it_was) {
  // An upright stroke one texel wide in the cell of `I`.
  Image sheet = clear(kSheet, kSheet);
  const int cx = ('I' % 16) * kCell, cy = ('I' / 16) * kCell;
  for (int y = 1; y < 7; y++) put(sheet, cx + 3, cy + y);
  const Image big = ge::classic::trace_glyph_sheet(sheet, kScale);
  CHECK(big.width == kSheet * kScale && big.height == kSheet * kScale);
  const int left = (cx + 3) * kScale;
  for (int y = cy * kScale + 5; y < (cy + 7) * kScale - 1; y++) {
    CHECK(alpha(big, left - 1, y) == 0 && alpha(big, left + kScale, y) == 0);
    for (int x = left; x < left + kScale; x++) CHECK(alpha(big, x, y) == 255);
  }
}

TEST(a_stair_comes_out_as_one_slope) {
  // A half square under a diagonal: each row a texel further in than the one below.
  Image glyph = clear(kCell, kCell);
  for (int y = 0; y < kCell; y++)
    for (int x = kCell - 1 - y; x < kCell; x++) put(glyph, x, y);
  const Image big = ge::classic::trace_glyph(glyph, kScale);
  int before = side(big, 0, big.width, kScale);
  for (int y = kScale + 1; y < big.height - kScale; y++) {
    const int here = side(big, 0, big.width, y);
    CHECK_MSG(before - here >= 0 && before - here <= 2, "the slope goes in even steps");
    before = here;
  }
}

TEST(a_stem_below_a_bowl_ends_square) {
  // A p: a stem two texels wide that stands out one texel below a bowl four wide and rounded.
  constexpr std::string_view kRows[] = {"........", "........", ".#####..", ".##..##.",
                                        ".##..##.", ".#####..", ".##.....", "........"};
  Image glyph = clear(kCell, kCell);
  for (int y = 0; y < kCell; y++)
    for (int x = 0; x < kCell; x++)
      if (kRows[y][size_t(x)] == '#') put(glyph, x, y);
  const Image big = ge::classic::trace_glyph(glyph, kScale);
  // The stem is as wide in its last texel as above it, and the bowl's underside is level.
  for (int y = 6 * kScale + 1; y < 7 * kScale - 1; y++) {
    CHECK(alpha(big, kScale, y) == 255 && alpha(big, 3 * kScale - 1, y) == 255);
    CHECK(alpha(big, 3 * kScale + 1, y) == 0);
  }
  CHECK(alpha(big, 4 * kScale, 6 * kScale - 1) == 255 && alpha(big, 4 * kScale, 6 * kScale) == 0);
  // Its bowl still bends: the corner past its missing texel is cut.
  CHECK(alpha(big, 6 * kScale - 1, 6 * kScale - 1) == 0);
}

TEST(a_comma_still_slants) {
  // Its tail is the end of a slope, not a texel standing out.
  Image glyph = clear(kCell, kCell);
  for (const int y : {4, 5}) put(glyph, 3, y), put(glyph, 4, y);
  put(glyph, 2, 6), put(glyph, 3, 6);
  const Image big = ge::classic::trace_glyph(glyph, kScale);
  CHECK(alpha(big, 2 * kScale, 6 * kScale) < 128);
  CHECK(alpha(big, 4 * kScale - 1, 7 * kScale - 1) < 128);
}

TEST(a_glyph_keeps_clear_of_its_neighbours) {
  // A glyph on three sides of its cell, and one that runs across its whole cell, as a rule does.
  Image sheet = clear(kSheet, kSheet);
  const int cy = ('A' / 16) * kCell, letter = ('A' % 16) * kCell, rule = ('C' % 16) * kCell;
  for (int y = 0; y < kCell; y++)
    for (int x = 0; x < kCell; x++) {
      if (x < kCell - 1) put(sheet, letter + x, cy + y);
      put(sheet, rule + x, cy + y);
    }
  const Image big = ge::classic::trace_glyph_sheet(sheet, kScale);
  const int side = kCell * kScale, y0 = cy * kScale, a = letter * kScale, c = rule * kScale;
  CHECK(alpha(big, a + side / 2, y0 + side / 2) == 255);
  // The picture is drawn filtered, so a pixel of the cell's own side would show beside the next
  // letter: a side the glyph does not go on past is clear, on both sides of the border.
  for (int i = 0; i < side; i++) {
    CHECK(alpha(big, a - 1, y0 + i) == 0 && alpha(big, a, y0 + i) == 0);
    CHECK(alpha(big, a + i, y0 - 1) == 0 && alpha(big, a + i, y0) == 0);
    CHECK(alpha(big, c + i, y0) == 0 && alpha(big, c + i, y0 + side) == 0);
  }
  CHECK_MSG(alpha(big, c, y0 + side / 2) == 255 && alpha(big, c + side - 1, y0 + side / 2) == 255,
            "a rule meets the next one with no gap");
}

TEST(a_brown_letter_is_parted_as_its_white_twin) {
  // A block of a letter with its shadow right of it, in both sets; the second's has a texel half
  // way between the two, which alone would hide the gap they are parted at, and a stain.
  Image sheet = clear(kSheet, kSheet);
  const auto ink = [&sheet](int x, int y, int r, int g, int b) {
    put(sheet, x, y);
    uint8_t* p = &sheet.rgba[(size_t(y) * kSheet + size_t(x)) * 4];
    p[0] = uint8_t(r), p[1] = uint8_t(g), p[2] = uint8_t(b);
  };
  for (const int set : {0, 128}) {
    const int code = 'Q' + set, cx = (code % 16) * kCell, cy = (code / 16) * kCell;
    for (int y = 1; y < 7; y++)
      for (int x = 1; x < 7; x++) {
        const bool letter = x < 5;
        if (set == 0)
          letter ? ink(cx + x, cy + y, 190, 190, 190) : ink(cx + x, cy + y, 50, 50, 50);
        else
          letter ? ink(cx + x, cy + y, 120, 70, 40) : ink(cx + x, cy + y, 40, 20, 10);
      }
    if (set != 0) ink(cx + 4, cy + 3, 78, 44, 24), ink(cx + 2, cy + 4, 70, 110, 40);
  }
  const Image big = ge::classic::trace_glyph_sheet(sheet, kScale);
  const int code = 'Q' + 128, cx = (code % 16) * kCell * kScale, cy = (code / 16) * kCell * kScale;
  const auto red = [&](int x, int y) {
    return int(big.rgba[(size_t(cy + y) * size_t(big.width) + size_t(cx + x)) * 4]);
  };
  const auto green = [&](int x, int y) {
    return int(big.rgba[(size_t(cy + y) * size_t(big.width) + size_t(cx + x)) * 4 + 1]);
  };
  for (int y = 2 * kScale; y < 6 * kScale; y++) {
    int between = 0;  // pixels that are neither the letter nor its shadow
    for (int x = 2 * kScale; x < 6 * kScale; x++) between += red(x, y) > 55 && red(x, y) < 90;
    CHECK(between <= 2);
  }
  CHECK(red(2 * kScale + 2, 4 * kScale + 2) > green(2 * kScale + 2, 4 * kScale + 2));  // no stain
}

TEST(a_pattern_in_a_letter_stays) {
  // A fading letter painted in stripes a texel wide.
  Image glyph = clear(24, 24);
  for (int y = 4; y < 20; y++)
    for (int x = 4; x < 20; x++) {
      put(glyph, x, y, x == 4 || x == 19 ? 128 : 255);
      if (y % 2 != 0) glyph.rgba[(size_t(y) * 24 + size_t(x)) * 4] = 100;
    }
  const Image big = ge::classic::trace_glyph(glyph, kScale);
  const auto red = [&](int y) {
    return int{big.rgba[(size_t(y) * size_t(big.width) + size_t(12 * kScale)) * 4]};
  };
  CHECK(red(10 * kScale + 1) > 185 && red(11 * kScale + 1) < 115);
}

TEST(letters_that_fade_come_out_sharp) {
  // A bar whose outermost texels are half covered, as a smoothed letter's are.
  Image glyph = clear(24, 24);
  constexpr uint8_t kAcross[] = {130, 255, 255, 255, 255, 255, 255, 130};
  for (int y = 0; y < 24; y++)
    for (int x = 0; x < 8; x++) put(glyph, 8 + x, y, kAcross[x]);
  const Image big = ge::classic::trace_glyph(glyph, kScale);
  const int y = 12 * kScale;
  int fading = 0;
  for (int x = 0; x < big.width / 2; x++) fading += alpha(big, x, y) > 8 && alpha(big, x, y) < 247;
  CHECK_MSG(fading <= 2, "a side is a pixel or two wide, not the four of a texel");
  // It stands where it stood: its side where the fade was half through.
  CHECK(std::abs(side(big, 0, big.width, y) - (8 * kScale + 2)) <= 1);
}

TEST(which_pictures_are_letters) {
  using L = ce::Lettering;
  for (const std::string_view name : {"conchars", "pics/conchars", "gfx/2d/bigchars"})
    CHECK(ce::lettering_of(name) == L::sheet);
  for (const std::string_view name :
       {"menu/art/font1_prop", "menu/art/font2_prop", "fonts/fontImage_0_24", "pics/num_3",
        "pics/anum_0", "gfx/2d/numbers/zero_32b"})
    CHECK(ce::lettering_of(name) == L::loose);
  // Paintings, letters or not: a word on a plaque, a number carved in brass, a glow.
  for (const std::string_view name : {"sbar", "num_0", "gfx/qplaque", "menu/art/font1_prop_glo"})
    CHECK(ce::lettering_of(name) == L::none);
}

TEST(a_shade_at_a_slots_end_is_its_point) {
  // An M's left half: a stem, a dark slot beside it and a slope away from it. The texel past the
  // slot's end is a little darker than the letter: the point the two meet in.
  constexpr std::string_view kRows[] = {"........", "##......", "###.....", "####....",
                                        "#o###...", "#x####..", "#x.####.", "........"};
  const auto drawn = [&](bool shaded) {
    Image glyph = clear(kCell, kCell);
    for (int y = 0; y < kCell; y++)
      for (int x = 0; x < kCell; x++) {
        const char c = kRows[y][size_t(x)];
        if (c == '.') continue;
        put(glyph, x, y);
        uint8_t* p = &glyph.rgba[(size_t(y) * kCell + size_t(x)) * 4];
        const int part = c == 'x' ? 25 : (c == 'o' && shaded ? 80 : 100);
        for (int k = 0; k < 3; k++) p[k] = uint8_t(p[k] * part / 100);
      }
    return ge::classic::trace_glyph(glyph, kScale);
  };
  // How red the drawn pixel beside the stem is, just above the slot's end.
  const auto red = [](const Image& img) {
    return int{img.rgba[(size_t(5 * kScale - 1) * size_t(img.width) + size_t(kScale)) * 4]};
  };
  CHECK_MSG(red(drawn(true)) < 100, "the slot runs on to a point in the shaded texel");
  CHECK_MSG(red(drawn(false)) > 150, "with no shade there it ends where it did");
}
