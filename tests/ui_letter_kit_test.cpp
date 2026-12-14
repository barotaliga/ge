// The letter kit drawn (ui/letter_kit.hpp): glyph boxes on a scaled canvas, big words, letter
// sets laid out and drawn as pieces, toned copies made once, a game's word hooks.
//
// ge:summary Tests the letter kit drawn: glyph boxes, big words, pieces, toned sets, word hooks
// ge:keywords letter-kit glyph-sheet menu-canvas word-pieces toned word-hooks test
// ge:skill ui
#include "ui/letter_kit.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge;
using namespace ge::ui;

namespace {
const Box& nth_box(const DrawList& out, size_t n) { return out.cmds().at(n).box; }

// A list ready to take boxes on a 640 x 480 target.
DrawList blank_list() {
  DrawList out;
  out.begin(640, 480);
  return out;
}

// 'a' a 6 x 10 picture, 'b' 4 x 10, both red, at density 2.
LetterSet two_letters() {
  LetterSet set;
  set.density = 2;
  set.pictures['a'] = make_image(6, 10, hex(0xff0000));
  set.pictures['b'] = make_image(4, 10, hex(0xff0000));
  return set;
}

float touch_gap(char, bool spaced) { return spaced ? 4.0f : 1.0f; }
}  // namespace

TEST(a_canvas_rectangle_lands_at_origin_plus_scaled_place) {
  const MenuCanvas c{.scale = 3, .origin = {10, 20}};
  const Rect r = c.to_window({4, 5, 8, 8});
  CHECK(r.x == 22 && r.y == 35 && r.w == 24 && r.h == 24);
}

TEST(a_glyph_is_one_crisp_box_over_its_cell) {
  const Image sheet = make_image(128, 128, hex(0xffffff));
  DrawList out = blank_list();
  SheetWriter(out, MenuCanvas{}, GlyphSheet{.image = &sheet}).glyph({16, 0}, 'B', 0.5f);
  const Box& b = nth_box(out, 0);
  CHECK(b.uv.x == 16 && b.uv.y == 32 && b.uv.w == 8);
  CHECK(b.nearest && b.feather == 0 && b.opacity == 0.5f);
  CHECK(b.rect.x == 16 && b.rect.w == 8 && b.rect.h == 8);
}

TEST(a_finer_sheet_is_filtered) {
  const Image sheet = make_image(512, 512, hex(0xffffff));
  DrawList out = blank_list();
  SheetWriter(out, MenuCanvas{}, GlyphSheet{.density = 4, .image = &sheet}).glyph({0, 0}, 'x');
  CHECK(!nth_box(out, 0).nearest);
  CHECK(nth_box(out, 0).uv.w == 32);
}

TEST(spaces_advance_but_draw_nothing) {
  const Image sheet = make_image(128, 128, hex(0xffffff));
  DrawList out = blank_list();
  SheetWriter(out, MenuCanvas{}, GlyphSheet{.glyph_width = 6, .image = &sheet})
      .line({0, 0}, "a b", false);
  CHECK(out.size() == 2);
  CHECK(nth_box(out, 1).rect.x == 12);
}

TEST(labels_written_in_the_second_set_read_the_lower_half) {
  const Image sheet = make_image(128, 128, hex(0xffffff));
  DrawList out = blank_list();
  SheetWriter(out, MenuCanvas{}, GlyphSheet{.image = &sheet}).line({0, 0}, "A", true);
  CHECK(nth_box(out, 0).uv.y == 96);
}

TEST(big_words_are_sixteen_units_a_letter) {
  const Image sheet = make_image(128, 128, hex(0xffffff));
  DrawList out = blank_list();
  SheetWriter(out, MenuCanvas{.scale = 2, .origin = {}}, GlyphSheet{.image = &sheet})
      .big({0, 0}, "A B");
  CHECK(out.size() == 2);
  CHECK(nth_box(out, 1).rect.x == 64 && nth_box(out, 1).rect.w == 32);
}

TEST(a_letter_set_measures_pictures_in_canvas_units) {
  const LetterSet set = two_letters();
  CHECK(set.width_of('a') == 3.0f);
  CHECK(!set.width_of('z'));
  CHECK(lay_out(set, "ab", touch_gap, false).width == 3 + 1 + 2);
}

TEST(focused_letters_come_from_the_second_set_only_when_it_has_the_key) {
  const LetterSet plain = two_letters();
  LetterSet lit;
  lit.pictures['['] = make_image(2, 10, hex(0xffff00));
  CHECK(&set_for_look(plain, &lit, true, '[') == &lit);
  CHECK(&set_for_look(plain, &lit, true, ']') == &plain);
  CHECK(&set_for_look(plain, &lit, false, '[') == &plain);
}

TEST(a_strip_repeats_and_its_last_copy_is_cut) {
  const Image strip = make_image(8, 10, hex(0x808080));
  std::vector<WordPiece> pieces;
  add_strip(pieces, strip, 2, 1, 10);
  CHECK(pieces.size() == 3);
  CHECK(pieces.back().x == 9 && pieces.back().width == 1);
}

TEST(pieces_draw_their_part_of_the_picture_with_their_shade) {
  const LetterSet set = two_letters();
  const charset::WordSpan span = lay_out(set, "a b", touch_gap, true);
  std::vector<WordPiece> pieces;
  add_letters(pieces, set, "a b", span.edges, 0.5f);
  CHECK(pieces.size() == 2);
  DrawList out = blank_list();
  draw_pieces(out, MenuCanvas{}, {100, 50}, pieces);
  const Box& second = nth_box(out, 1);
  CHECK(second.rect.x == 107 && second.rect.h == 5);
  CHECK(second.uv.w == 4 && second.fill.stops[0].color.r == 0.5f);
}

TEST(a_grey_copy_is_made_once_and_again_after_a_new_cut) {
  LetterSet set = two_letters();
  TonedSets toned;
  const LetterSet& grey = toned.of(set, charset::ColourLevel::grey);
  CHECK(grey.pictures.at('a').rgba[0] == 54);
  CHECK(&toned.of(set, charset::ColourLevel::grey) == &grey);
  CHECK(&toned.of(set, charset::ColourLevel::full) == &set);
  set.pictures['c'] = make_image(2, 2, hex(0x0000ff));
  CHECK(toned.of(set, charset::ColourLevel::grey).pictures.count('c') == 1);
}

TEST(a_row_word_falls_back_to_big_glyphs_when_the_game_does_not_draw_it) {
  const Image sheet = make_image(128, 128, hex(0xffffff));
  WordHooks hooks;
  hooks.draw = [](DrawList&, const MenuCanvas&, std::string_view row, Vec2, bool,
                  charset::ColourLevel) { return row == "own"; };
  DrawList out = blank_list();
  const MenuCanvas canvas;
  const GlyphSheet glyphs{.image = &sheet};
  const SheetWriter big(out, canvas, glyphs);
  draw_row_word(&hooks, big, out, canvas, "own", "OWN", {0, 0}, false, charset::ColourLevel::full);
  CHECK(out.size() == 0);
  draw_row_word(&hooks, big, out, canvas, "other", "AB", {0, 0}, false, charset::ColourLevel::full);
  CHECK(out.size() == 2);
}

TEST(a_row_word_has_no_width_without_hooks) {
  CHECK(row_word_width(nullptr, "any") == 0);
  WordHooks hooks;
  hooks.width = [](std::string_view) { return 42.0f; };
  CHECK(row_word_width(&hooks, "any") == 42);
}
