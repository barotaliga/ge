// The HUD score (games/shooters_edge/labs/hud_fit.hpp): the pixels either HUD drew are the ones
// scored, a piece left out counts, a small level apart counts as within, and the box is round what
// is off.
//
// ge:summary Test of the HUD score: only the HUD's own pixels count, a missing piece shows
// ge:keywords test hud_fit within-4 bare-frame original
// ge:skill classic-compare testing
#include "check.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/labs/hud_fit.hpp"

namespace gl = ge::lab;
using ge::classic::labs::hud_fit;
using ge::classic::labs::HudFit;

TEST(a_hud_drawn_alike_fits_whole) {
  const gl::Picture bare = gl::create_picture(40, 30, {60, 70, 80});
  gl::Picture theirs = bare;
  gl::fill_rect(theirs, 4, 20, 10, 5, {200, 20, 20});
  const HudFit fit = hud_fit(theirs, bare, theirs);
  CHECK(fit.pixels == size_t(50));
  CHECK(fit.within4 == 100.0);
  CHECK(fit.mean == 0.0);
  CHECK(fit.right == 0);
}

TEST(a_piece_left_out_shows_and_a_small_level_does_not) {
  const gl::Picture bare = gl::create_picture(40, 30, {60, 70, 80});
  gl::Picture theirs = bare, ours = bare, apart;
  gl::fill_rect(theirs, 4, 20, 10, 5, {200, 20, 20});
  gl::fill_rect(ours, 4, 20, 10, 5, {203, 20, 20});    // 3 levels: within
  gl::fill_rect(theirs, 30, 2, 5, 10, {200, 20, 20});  // left out of ours
  const HudFit fit = hud_fit(theirs, bare, ours, &apart);
  CHECK(fit.pixels == size_t(100));
  CHECK(fit.within4 == 50.0);
  CHECK(fit.within16 == 50.0);
  CHECK(fit.left == 30);
  CHECK(fit.top == 2);
  CHECK(fit.right == 35);
  CHECK(fit.bottom == 12);
  CHECK(int(apart.rgba[size_t(5 * 40 + 32) * 4]) == 230);  // red where it is missing
  CHECK(int(apart.rgba[size_t(22 * 40 + 6) * 4]) == 0);    // black where they agree
}
