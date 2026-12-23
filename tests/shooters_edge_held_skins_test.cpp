// A held set's skins drawn smaller until they fit one atlas (view/skins.hpp): eight stay as they
// are, more are all drawn by the same width, and a skin drawn smaller is as light as it was.
//
// ge:summary Tests a held set's skins fitted to the renderer's atlas
// ge:keywords test held-skins fit_skins fit_width atlas area-average
// ge:skill held-weapons testing
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "check.hpp"
#include "shooters_edge/view/skins.hpp"

namespace view = shooters_edge::view;

namespace {

// A chequered skin of light and dark texels, its right half lighting itself.
ge::viewmodel::HeldModel chequered(int w, int h) {
  ge::viewmodel::HeldModel m;
  m.skin.image = {w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255)};
  m.skin.glow.assign(size_t(w) * size_t(h), 0);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const size_t i = size_t(y) * size_t(w) + size_t(x);
      for (size_t c = 0; c < 3; ++c) m.skin.image.rgba[i * 4 + c] = (x + y) % 2 ? 220 : 20;
      m.skin.glow[i] = x >= w / 2;
    }
  return m;
}

double light(const ge::assets::Image& img) {
  double sum = 0;
  for (size_t i = 0; i < img.rgba.size(); i += 4)
    sum += static_cast<double>(ge::assets::srgb_to_linear(img.rgba[i]));
  return sum / (double(img.width) * img.height);
}

}  // namespace

TEST(eight_fit_as_they_are_and_more_are_drawn_smaller) {
  CHECK(view::fit_width(8, 2040, 1020) == 2040);
  for (const int count : {9, 11, 15}) {
    const int w = view::fit_width(count, 2040, 1020);
    CHECK_MSG(w == 1364, std::to_string(w));  // three across
  }
  CHECK(view::fit_width(18, 2040, 1020) < 1364);
}

TEST(a_smaller_skin_is_as_light_as_it_was) {
  std::vector<ge::viewmodel::HeldModel> set(9, chequered(2040, 1020));
  const double before = light(set[0].skin.image);
  view::fit_skins(set);
  for (const ge::viewmodel::HeldModel& m : {set.front(), set.back()}) {
    CHECK(m.skin.image.width == 1364 && m.skin.image.height == 682);
    CHECK(m.skin.glow.size() == size_t(1364) * 682);
    CHECK(m.skin.glow[0] == 0 && m.skin.glow[1363] == 1);
    CHECK(std::fabs(light(m.skin.image) - before) < 0.01);
  }
}

TEST(a_set_that_fits_is_left_alone) {
  std::vector<ge::viewmodel::HeldModel> set(8, chequered(64, 32));
  view::fit_skins(set);
  for (const ge::viewmodel::HeldModel& m : set) CHECK(m.skin.image.width == 64);
}
