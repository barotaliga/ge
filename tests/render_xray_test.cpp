// engine/render/xray.hpp's CPU twins: a body past the range is left out and the nearest kept
// first up to the capacity; the scene's depth read as a distance in both conventions; a fragment
// hidden only past the tolerance; the outline one pixel round a hidden part, none round a seen one
// nor where a hidden part meets a seen one; the params block is the shader's.
//
// ge:summary Test: through-walls figures: range, depth to distance, hidden, the outline's pixels
// ge:keywords test xray through-walls outline wireframe range xray_kept xray_outline xray_hidden
// ge:skill render testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "render/xray.hpp"

namespace gr = ge::render;

namespace {

// A flat triangle round (x, y, z), appended: nine floats.
void triangle_at(std::vector<float>& soup, float x, float y, float z) {
  const float t[9] = {x - 0.5f, y, z, x + 0.5f, y, z, x, y + 1, z};
  soup.insert(soup.end(), t, t + 9);
}

}  // namespace

TEST(bodies_past_the_range_are_left_out_nearest_first) {
  std::vector<float> soup;
  triangle_at(soup, 0, 0, 50);  // body 0: 50 m
  triangle_at(soup, 0, 0, 5);   // body 1: 5 m, two triangles
  triangle_at(soup, 0, 0, 5);
  triangle_at(soup, 0, 0, 20);  // body 2: 20 m
  const gr::XrayBody bodies[3] = {{0, 1}, {1, 2}, {3, 1}};
  const double eye[3] = {0, 0, 0};
  std::vector<gr::XrayBody> k = gr::xray_kept(soup, bodies, eye, 30, 100);
  CHECK(k.size() == 2);
  CHECK(k[0].first == 1 && k[1].first == 3);
  k = gr::xray_kept(soup, bodies, eye, 0, 100);  // no limit
  CHECK(k.size() == 3 && k[2].first == 0);
  k = gr::xray_kept(soup, bodies, eye, 0, 2);  // room for the nearest alone
  CHECK(k.size() == 1 && k[0].first == 1);
  const gr::XrayBody past[1] = {{4, 1}};  // past the soup: ignored
  CHECK(gr::xray_kept(soup, past, eye, 0, 100).empty());
}

TEST(depth_reads_as_distance_in_both_conventions) {
  gr::XrayDepth rev;
  rev.near_m = 0.1;
  CHECK(std::fabs(gr::xray_scene_distance(0.01, rev) - 10) < 1e-9);
  gr::XrayDepth fwd;
  fwd.near_m = 0.1;
  fwd.far_m = 100;
  CHECK(std::fabs(gr::xray_scene_distance(0, fwd) - 0.1) < 1e-9);
  CHECK(std::fabs(gr::xray_scene_distance(1, fwd) - 100) < 1e-6);
  // A point 10 m away under the far plane's projection comes back 10 m.
  const double z = 10, d = fwd.far_m * (z - fwd.near_m) / (z * (fwd.far_m - fwd.near_m));
  CHECK(std::fabs(gr::xray_scene_distance(d, fwd) - z) < 1e-6);
}

TEST(hidden_only_past_the_tolerance) {
  CHECK(!gr::xray_hidden(10.1, 10));  // its own surface, read a little off
  CHECK(gr::xray_hidden(11, 10));     // a wall a metre in front
  CHECK(!gr::xray_hidden(5, 10));     // in front of the wall
}

TEST(the_outline_rings_a_hidden_part_only) {
  constexpr uint32_t w = 9, h = 7;
  std::vector<float> mask(size_t{w} * h, 0);
  // A hidden block at x 2..3, y 2..4; a seen block right of it at x 4..5, y 2..4.
  for (uint32_t y = 2; y <= 4; ++y) {
    for (uint32_t x = 2; x <= 3; ++x) mask[y * w + x] = gr::kMaskHidden;
    for (uint32_t x = 4; x <= 5; ++x) mask[y * w + x] = gr::kMaskSeen;
  }
  const std::vector<uint8_t> line = gr::xray_outline(mask, w, h);
  CHECK(line[1 * w + 1] == 1);  // its corner outside
  CHECK(line[3 * w + 1] == 1);  // its left
  CHECK(line[5 * w + 3] == 1);  // below it
  CHECK(line[3 * w + 2] == 0);  // inside: never drawn
  CHECK(line[3 * w + 4] == 0);  // the seen part
  CHECK(line[3 * w + 6] == 0);  // right of the seen part: nothing hidden near
  CHECK(line[3 * w + 7] == 0);
  int drawn = 0;
  for (const uint8_t v : line) drawn += v;
  // The rows above and below at x 1..4 (2 x 4) and the column left of it (3): nothing round the
  // seen block alone.
  CHECK(drawn == 11);
}
