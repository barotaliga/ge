// tests/brush_sky_box_test.cpp: a map's own sky box: every texel of the atlas looks along the
// same direction as the picture texel it was read from; the up picture's corner lands where the
// table says; the box's size is the rt picture's smaller side; an empty picture refuses the box;
// the box's turn goes the right hand's way about the map's axis, and a short axis is no turn.
//
// ge:summary Tests for the sky box built from a map's six pictures
// ge:keywords test brush sky-box skybox build_sky_box orientation rt bk lf ft up dn
// ge:keywords sky_box_turn skyrotate skyaxis add_flat_sky
// ge:skill brush testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "brush/app/sky_box.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;
namespace as = ge::assets;

// A picture of n x n whose texel (x, y) is coloured (x, y, picture): each texel says where it was.
as::Image coded(int n, int picture) {
  as::Image p;
  p.width = p.height = n;
  p.rgba.resize(size_t(n) * size_t(n) * 4);
  for (int y = 0; y < n; ++y) {
    for (int x = 0; x < n; ++x) {
      uint8_t* t = &p.rgba[(size_t(y) * size_t(n) + size_t(x)) * 4];
      t[0] = uint8_t(x);
      t[1] = uint8_t(y);
      t[2] = uint8_t(picture * 40);
      t[3] = 255;
    }
  }
  return p;
}

std::array<as::Image, 6> coded_set(int n) {
  std::array<as::Image, 6> set;
  for (int i = 0; i < 6; ++i) set[size_t(i)] = coded(n, i);
  return set;
}

// The direction a face's texel (i, j) of n looks along: look + s right + t up.
void direction(const int look[3], const int up[3], const int right[3], int i, int j, int n,
               double d[3]) {
  const double s = (i + 0.5) * 2.0 / n - 1.0, t = 1.0 - (j + 0.5) * 2.0 / n;
  for (int k = 0; k < 3; ++k) d[k] = look[k] + s * right[k] + t * up[k];
}

}  // namespace

TEST(every_texel_of_the_box_looks_where_its_picture_texel_looks) {
  const int n = 16;
  ba::Scene scene;
  CHECK(ba::build_sky_box(coded_set(n), &scene));
  CHECK(scene.sky_box_face == uint32_t(n));
  CHECK(scene.sky_box.width == uint32_t(3 * n) && scene.sky_box.height == uint32_t(2 * n));
  int checked = 0;
  for (int f = 0; f < 6; ++f) {
    const int* look = ba::kSkyBoxLook[f];
    const int* up = ba::kSkyBoxUp[f];
    const int right[3] = {up[1] * look[2] - up[2] * look[1], up[2] * look[0] - up[0] * look[2],
                          up[0] * look[1] - up[1] * look[0]};
    for (int j = 0; j < n; ++j) {
      for (int i = 0; i < n; ++i) {
        const size_t at = ((size_t(f / 3) * n + size_t(j)) * scene.sky_box.width +
                           size_t(f % 3) * n + size_t(i)) *
                          4;
        const uint8_t* t = &scene.sky_box.levels[0][at];
        const int picture = t[2] / 40;
        CHECK(picture >= 0 && picture < 6);
        const ba::SkyBoxPicture& q = ba::kSkyBoxPictures[picture];
        double from_box[3], from_picture[3];
        direction(look, up, right, i, j, n, from_box);
        direction(q.look, q.top, q.right, t[0], t[1], n, from_picture);
        CHECK(from_box[0] == from_picture[0] && from_box[1] == from_picture[1] &&
              from_box[2] == from_picture[2]);
        ++checked;
      }
    }
  }
  CHECK(checked == 6 * n * n);
}

TEST(the_up_pictures_bottom_left_is_the_top_left_of_the_boxs_up_face) {
  // The up picture's top edge points to the map's -x (the engine's -x): seen in the box's +y face
  // (its top edge toward +z, its right toward -x), the picture's bottom-left corner is the face's
  // top-left.
  const int n = 8;
  ba::Scene scene;
  CHECK(ba::build_sky_box(coded_set(n), &scene));
  const size_t at = (size_t(0) * scene.sky_box.width + size_t(2 * n)) * 4;  // face 2, (0, 0)
  const uint8_t* t = &scene.sky_box.levels[0][at];
  CHECK(t[2] == 4 * 40);  // the up picture
  CHECK(t[0] == 0 && t[1] == n - 1);
}

TEST(the_box_is_the_rt_pictures_smaller_side_and_every_picture_is_rescaled_to_it) {
  std::array<as::Image, 6> set = coded_set(32);
  set[0] = coded(24, 0);
  ba::Scene scene;
  CHECK(ba::build_sky_box(set, &scene));
  CHECK(scene.sky_box_face == 24u);
  CHECK(scene.sky_box.width == 72u && scene.sky_box.height == 48u);
}

TEST(a_boxs_colours_count_how_much_of_it_is_black) {
  // Six pictures of black with one bright disc in a corner of each: the mean is the disc's
  // colour, dimmed, and nearly all of what is read (the sides' upper halves and the top) is black.
  std::array<as::Image, 6> set;
  const int n = 32;
  for (as::Image& p : set) {
    p.width = p.height = n;
    p.rgba.assign(size_t(n) * size_t(n) * 4, 0);
    for (int y = 0; y < 4; ++y) {
      for (int x = 0; x < 4; ++x) {
        uint8_t* t = &p.rgba[(size_t(y) * size_t(n) + size_t(x)) * 4];
        t[0] = 255, t[1] = 96, t[2] = 64;
      }
    }
    for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
  }
  ba::Scene scene;
  CHECK(ba::build_sky_box(set, &scene));
  const ba::SkyColours space = ba::sky_box_colours(scene);
  CHECK(space.found && space.black > 0.9 && space.black < 1);
  CHECK(space.back[0] > space.back[1] && space.back[1] > space.back[2] && space.back[0] < 0.1);
  // A box of one mid colour holds no black at all.
  for (as::Image& p : set) {
    for (size_t i = 0; i < p.rgba.size(); i += 4) p.rgba[i] = 120, p.rgba[i + 1] = 60;
  }
  ba::Scene dusk;
  CHECK(ba::build_sky_box(set, &dusk));
  CHECK(ba::sky_box_colours(dusk).black == 0);
  // Nor does a night's dark smoke, a few thousandths of white: dark, with air in it.
  for (as::Image& p : set) {
    for (size_t i = 0; i < p.rgba.size(); i += 4)
      p.rgba[i] = 15, p.rgba[i + 1] = 11, p.rgba[i + 2] = 7;
  }
  ba::Scene smoke;
  CHECK(ba::build_sky_box(set, &smoke));
  CHECK(ba::sky_box_colours(smoke).black == 0);
}

TEST(a_flat_sky_stands_under_the_box_each_texel_one_of_its_pictures_own) {
  // The full colours are twice the flat set's size: the flat faces keep the box's size, and no
  // texel of them is a blend.
  const int n = 16;
  ba::Scene scene;
  CHECK(ba::build_sky_box(coded_set(n), &scene));
  const ba::Texels full = scene.sky_box.levels[0];
  CHECK(!scene.sky_box_flat);
  std::array<as::Image, 6> flat;
  for (size_t p = 0; p < 6; ++p) {
    flat[p] = coded(n / 2, int(p));
    for (size_t i = 0; i < flat[p].rgba.size(); i += 4)
      flat[p].rgba[i] = flat[p].rgba[i + 1] = (i / 4 + i / 4 / size_t(n / 2)) % 2 ? 250 : 0;
  }
  CHECK(ba::add_flat_sky(flat, &scene));
  CHECK(scene.sky_box_flat && scene.sky_box_face == uint32_t(n));
  CHECK(scene.sky_box.width == uint32_t(3 * n) && scene.sky_box.height == uint32_t(4 * n));
  const auto& texels = scene.sky_box.levels[0];
  CHECK(texels.size() == full.size() * 2 && std::equal(full.begin(), full.end(), texels.begin()));
  for (size_t i = full.size(); i < texels.size(); i += 4) {
    CHECK((texels[i] == 0 || texels[i] == 250) && texels[i + 3] == 255);
    CHECK(texels[i + 2] == full[i - full.size() + 2]);  // the same picture as the face above it
  }
}

TEST(a_flat_sky_needs_a_box_and_all_six_pictures) {
  ba::Scene scene;
  std::string why;
  CHECK(!ba::add_flat_sky(coded_set(8), &scene, &why) && !scene.sky_box_flat);
  CHECK(ba::build_sky_box(coded_set(8), &scene));
  std::array<as::Image, 6> set = coded_set(8);
  set[5] = {};
  CHECK(!ba::add_flat_sky(set, &scene, &why) && !scene.sky_box_flat);
  CHECK(why.find("dn") != std::string::npos && scene.sky_box.height == 16u);
}

TEST(an_empty_picture_refuses_the_whole_box) {
  std::array<as::Image, 6> set = coded_set(8);
  set[4] = {};
  ba::Scene scene;
  std::string why;
  CHECK(!ba::build_sky_box(set, &scene, &why));
  CHECK(scene.sky_box.levels.empty() && scene.sky_box_face == 0);
  CHECK(why.find("up") != std::string::npos);
}

namespace {

// A direction (engine axes) turned back into the box by `rows`.
std::array<double, 3> turned(const double rows[3][3], double x, double y, double z) {
  const double way[3] = {x, y, z};
  std::array<double, 3> back{};
  for (size_t row = 0; row < 3; ++row)
    for (size_t k = 0; k < 3; ++k) back[row] += rows[row][k] * way[k];
  return back;
}

bool near(const std::array<double, 3>& a, double x, double y, double z) {
  return std::fabs(a[0] - x) < 1e-9 && std::fabs(a[1] - y) < 1e-9 && std::fabs(a[2] - z) < 1e-9;
}

}  // namespace

TEST(the_box_turns_counter_clockwise_seen_from_its_axis_tip) {
  // About the map's +z (up, the engine's +y), 90 degrees a second, a second in: the box's map +x
  // face has turned to the map's +y (the engine's +z), so looking there reads the box's +x.
  const double up[3] = {0, 0, 5};
  double rows[3][3];
  ba::sky_box_turn(up, 90, 1, rows);
  CHECK(near(turned(rows, 0, 0, 1), 1, 0, 0));
  CHECK(near(turned(rows, 0, 1, 0), 0, 1, 0));  // straight up is up still
  // About the map's +x (the engine's +x): the box's map +y face has turned to the map's +z.
  const double east[3] = {1, 0, 0};
  ba::sky_box_turn(east, 90, 1, rows);
  CHECK(near(turned(rows, 0, 1, 0), 0, 0, 1));
}

TEST(a_short_axis_or_no_rate_is_no_turn) {
  const double tiny[3] = {0.0005, 0, 0};
  const double up[3] = {0, 0, 1};
  double rows[3][3];
  ba::sky_box_turn(tiny, 90, 3, rows);
  CHECK(near(turned(rows, 0.6, 0, 0.8), 0.6, 0, 0.8));
  ba::sky_box_turn(up, 0, 3, rows);
  CHECK(near(turned(rows, 0.6, 0, 0.8), 0.6, 0, 0.8));
}
