// engine/detail/thinning.hpp: a piece is whole until its last stretch and then thins in a straight
// line, or goes at once under a law of no length; whole, it is laid as the solid piece is; its two
// shares follow their powers; the skins are one a picture, a material's first picture taken, a
// material without one given none.
//
// ge:summary Test: pieces thin over their last stretch, their two shares, one skin a picture
// ge:keywords test detail thin thinning fade shares skin book
// ge:skill detail testing
#include <span>
#include <vector>

#include "check.hpp"
#include "detail/thinning.hpp"

namespace gd = ge::detail;

TEST(a_piece_is_whole_until_its_last_stretch_then_thins_in_a_straight_line_to_nothing) {
  const gd::ThinLaw law{.over_s = 4};
  CHECK_BITS(gd::thin_left(law, 10, 0), 1.0);
  CHECK_BITS(gd::thin_left(law, 10, 6), 1.0);
  CHECK_BITS(gd::thin_left(law, 10, 7), 0.75);
  CHECK_BITS(gd::thin_left(law, 10, 9), 0.25);
  CHECK_BITS(gd::thin_left(law, 10, 10), 0.0);
  CHECK_BITS(gd::thin_left(law, 10, 11), 0.0);
}

TEST(under_a_law_of_no_length_a_piece_goes_at_once) {
  const gd::ThinLaw law{.over_s = 0};
  CHECK_BITS(gd::thin_left(law, 10, 9.999), 1.0);
  CHECK_BITS(gd::thin_left(law, 10, 10), 0.0);
}

TEST(a_whole_piece_hides_what_is_behind_it_and_shows_all_of_itself_one_gone_neither) {
  for (const gd::ThinLaw law : {gd::ThinLaw{}, gd::ThinLaw{.own_power = 1}}) {
    const gd::ThinShares whole = gd::thin_shares(law, 1), gone = gd::thin_shares(law, 0);
    CHECK_BITS(whole.behind, 0.0);
    CHECK_BITS(whole.own, 1.0);
    CHECK_BITS(gone.behind, 1.0);
    CHECK_BITS(gone.own, 0.0);
  }
}

TEST(the_shares_follow_the_laws_powers_plain_see_through_adds_up_to_one_the_default_is_darker) {
  const gd::ThinShares plain = gd::thin_shares({.own_power = 1}, 0.25);
  CHECK_BITS(plain.behind + plain.own, 1.0);
  const gd::ThinShares dark = gd::thin_shares({}, 0.5);
  CHECK_BITS(dark.behind, 0.5);
  CHECK_BITS(dark.own, 0.25);
}

TEST(the_skins_a_materials_first_picture_one_skin_a_picture_none_without_one) {
  const std::vector<int32_t> lit_wood{gd::kNoPicture, 7}, wood{7, 3}, glass{3}, white{-1}, bare;
  const std::vector<std::span<const int32_t>> materials{lit_wood, wood, glass, white, bare};
  const gd::ThinBook book = gd::make_thin_book(materials);
  CHECK(book.pictures == std::vector<int32_t>({7, 3}));
  CHECK(book.skin_of == std::vector<int32_t>({0, 0, 1, gd::kNoSkin, gd::kNoSkin}));
}
