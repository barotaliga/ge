// The letter kit's numbers (charset/letter_walk.hpp): sheet cells, the second set, letter walks
// by a gap rule and on a frame, colour levels, first-letter-capital labels.
//
// ge:summary Tests the letter kit's numbers: cells, second set, walks, colour levels, labels
// ge:keywords letter-kit glyph-sheet letter-walk gap frame colour-level label test
// ge:skill ui
#include "charset/letter_walk.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::charset;

namespace {
// Letters 'a'..'z' are 5 wide except 'm' (9); anything else is missing.
std::optional<float> narrow_letters(char c) {
  if (c < 'a' || c > 'z') return std::nullopt;
  return c == 'm' ? 9.0f : 5.0f;
}

// One unit between touching letters; across a space 3 before 'o', 6 before anything else.
float round_or_stem(char next, bool after_space) {
  if (!after_space) return 1.0f;
  return next == 'o' ? 3.0f : 6.0f;
}
}  // namespace

TEST(cell_of_byte_65_is_column_1_row_4) {
  const SheetCell cell = sheet_cell(65, 1);
  CHECK(cell.x == 8 && cell.y == 32 && cell.side == 8);
}

TEST(an_upscaled_sheet_has_finer_cells) {
  const SheetCell cell = sheet_cell(255, 4);
  CHECK(cell.side == 32);
  CHECK(cell.x == 15 * 32 && cell.y == 15 * 32);
}

TEST(the_second_set_sets_the_top_bit_once) {
  CHECK(second_set('A') == 'A' + 128);
  CHECK(second_set(200) == 200);
}

TEST(nul_and_space_leave_no_mark) {
  CHECK(leaves_no_mark(0) && leaves_no_mark(' '));
  CHECK(!leaves_no_mark('.'));
}

TEST(touching_letters_take_the_touching_gap) {
  const WordSpan s = walk_letters("am", narrow_letters, round_or_stem, true);
  CHECK(s.width == 5 + 1 + 9);
  CHECK((s.edges == std::vector<float>{0, 6}));
}

TEST(the_gap_across_a_space_follows_the_next_letter) {
  const WordSpan before_round = walk_letters("a o", narrow_letters, round_or_stem, false);
  const WordSpan before_stem = walk_letters("a b", narrow_letters, round_or_stem, false);
  CHECK(before_round.width == 13);
  CHECK(before_stem.width == 16);
  CHECK(before_round.edges.empty());
}

TEST(a_space_keeps_a_zero_edge) {
  const WordSpan s = walk_letters("a b", narrow_letters, round_or_stem, true);
  CHECK((s.edges == std::vector<float>{0, 0, 11}));
}

TEST(a_missing_letter_means_the_word_cannot_be_written) {
  const WordSpan s = walk_letters("a1", narrow_letters, round_or_stem, true);
  CHECK(!s.written());
  CHECK(s.edges.empty());
}

TEST(a_framed_word_runs_from_the_left_end_to_the_right_end) {
  const FrameSpec frame{.left_end = 4, .right_end = 6, .space_cell = 3};
  const WordSpan s = walk_on_frame("a m", narrow_letters, frame, true);
  CHECK((s.edges == std::vector<float>{4, 0, 12, 21}));
  CHECK(s.width == 27);
}

TEST(full_colour_leaves_the_pixels_alone) {
  std::array<uint8_t, 4> px{200, 40, 10, 77};
  reduce_colour(px, ColourLevel::full);
  CHECK((px == std::array<uint8_t, 4>{200, 40, 10, 77}));
}

TEST(grey_keeps_the_luma_and_the_alpha) {
  std::array<uint8_t, 8> px{255, 0, 0, 9, 0, 0, 255, 200};
  reduce_colour(px, ColourLevel::grey);
  CHECK((px == std::array<uint8_t, 8>{54, 54, 54, 9, 18, 18, 18, 200}));
}

TEST(half_colour_keeps_half_the_difference_from_the_luma) {
  std::array<uint8_t, 4> px{0, 255, 0, 255};
  reduce_colour(px, ColourLevel::half);
  // luma 182.376: red and blue 91.188, green 218.688
  CHECK((px == std::array<uint8_t, 4>{91, 219, 91, 255}));
}

TEST(only_the_first_letter_stays_a_capital) {
  CHECK(first_capital_only("MOUSE SPEED") == "Mouse speed");
  CHECK(first_capital_only("  FOV 90") == "  Fov 90");
  CHECK(first_capital_only("   ") == "   ");
}
