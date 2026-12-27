// A surface's own maps (kits/brush/surface_maps.hpp): resized by the mean and between neighbours,
// going round at the sides; laid over a flat relief whole and over a made one by the given channels
// alone; a glow picture's share in the alpha and its colour in the picture, what is dark in it
// left as painted.
//
// ge:summary Tests a surface's own maps resized and laid over its picture and relief
// ge:keywords test surface-maps lay_surface_maps resized_picture luma relief
// ge:skill brush testing
#include <vector>

#include "brush/surface_maps.hpp"
#include "check.hpp"

namespace br = ge::brush;

TEST(a_picture_is_resized_by_the_mean_and_between_neighbours) {
  const std::vector<uint8_t> two = {0, 0, 0, 0, 200, 100, 0, 255};  // 2 by 1
  const auto one = br::resized_picture(two, 2, 1, 1, 1);
  CHECK(one.size() == 4 && one[0] == 100 && one[1] == 50);
  const auto four = br::resized_picture(two, 2, 1, 4, 1);
  CHECK(four[0] == 50 && four[4] == 50 && four[8] == 150 && four[12] == 150);  // it goes round
}

TEST(given_channels_are_laid_over_a_relief) {
  br::SurfaceMaps maps;
  maps.width = maps.height = 1;
  maps.rgba = {10, 20, 255, 40};
  maps.normal = maps.rough = true;
  std::vector<uint8_t> rgba(16, 7), relief;
  br::lay_surface_maps(maps, 2, 2, rgba, relief);
  CHECK(relief.size() == 16 && relief[12] == 10 && relief[14] == 255 && relief[15] == 40);
  relief.assign(16, 99);
  br::lay_surface_maps(maps, 2, 2, rgba, relief);
  CHECK(relief[0] == 10 && relief[1] == 20 && relief[2] == 99 && relief[3] == 40);
  CHECK(rgba[0] == 7);  // no glow picture: the colours stay
}

TEST(a_glow_picture_says_what_shines_and_in_what_colour) {
  br::SurfaceMaps maps;
  maps.glow_width = 2, maps.glow_height = 1;
  maps.glow = {0, 0, 0, 255, 0, 255, 51, 255};
  std::vector<uint8_t> rgba = {90, 90, 90, 255, 90, 90, 90, 0}, relief;
  br::lay_surface_maps(maps, 2, 1, rgba, relief);
  CHECK(rgba[0] == 90 && rgba[3] == 0);  // black gives no light, whatever was marked
  CHECK(rgba[4] == 0 && rgba[5] == 255 && rgba[6] == 51 && rgba[7] == 255);
  CHECK(relief.empty());
}
