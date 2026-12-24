// engine/render/portal_water.hpp's pure half: a slab's two faces are one water; a shot through it
// splashes out of both faces and one past it does nothing; a round column is met twice; somebody
// going in throws the water at the side they came from, somebody coming out at the side they leave
// by; the threads' volume repeats at its edges. The GPU half is held by the gpu-portal-water lab.
//
// ge:summary Tests for a teleporter's water: one pool a slab, shots, crossings, the threads
// ge:keywords test render portal teleporter water set_portals shoot_portals cross_portal threads
// ge:skill render water testing
#include "render/portal_water.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "check.hpp"

namespace {

namespace gl = ge::glass;
namespace gr = ge::render;

gl::Face wall(double z, double way, bool portal) {
  gl::Face f;
  f.points = {{-0.6, 0, z}, {0.6, 0, z}, {0.6, 2.4, z}, {-0.6, 2.4, z}};
  f.uv = {-0.6, 0, 0.6, 0, 0.6, 2.4, -0.6, 2.4};
  f.normal = {0, 0, way};
  f.portal = portal;
  return f;
}

gr::PortalWater slab(bool portal = true) {
  gr::PortalWater w;
  w.settings.water.breath = 0;
  const std::vector<gl::Face> faces = {wall(0, -1, portal), wall(0.1, 1, portal)};
  gr::set_portals(w, gl::plan_glass(faces));
  return w;
}

// How many drops fly out along +z and along -z in the world.
void sides(const gr::PortalWater& w, int out[2]) {
  out[0] = out[1] = 0;
  for (const gr::PortalWater::Pool& p : w.pools) {
    const double front = w.plan.sheets[p.front].normal.z;
    for (const ge::water::StandingDrop& d : p.water.drops)
      ++out[static_cast<double>(d.leaves[2]) * front > 0 ? 0 : 1];
  }
}

}  // namespace

TEST(a_slab_is_one_water) {
  const gr::PortalWater w = slab();
  CHECK(w.pools.size() == 1);
  CHECK(w.pools[0].back >= 0);
  CHECK(std::fabs(w.pools[0].water.half[1] - 1.2) < 1e-6);
  CHECK(slab(false).pools.empty());  // a window stays a window
}

TEST(a_shot_splashes_out_of_both_faces) {
  gr::PortalWater w = slab();
  const double from[3] = {0.1, 1.5, -3}, to[3] = {0.1, 1.4, 4}, past[3] = {5, 1.4, 4};
  CHECK(gr::shoot_portals(w, from, past) == 0);
  CHECK(w.pools[0].water.drops.empty());
  CHECK(gr::shoot_portals(w, from, to) == 1);
  int n[2];
  sides(w, n);
  CHECK(n[0] > n[1]);  // more goes on with the shot than comes back at who fired it
  CHECK(n[1] > 0);
  CHECK(gr::shoot_portals(w, from, from) == 0);
}

TEST(who_goes_in_is_splashed_and_who_comes_out_brings_it_along) {
  const double at[3] = {0, 0.9, 0.05}, forth[3] = {0, 0, 8};
  int n[2];
  gr::PortalWater in = slab();
  CHECK(gr::cross_portal(in, at, forth, false));
  sides(in, n);
  CHECK(n[0] == 0);
  CHECK(n[1] > 100);  // out of the face they came to, at z = 0
  gr::PortalWater out = slab();
  CHECK(gr::cross_portal(out, at, forth, true));
  sides(out, n);
  CHECK(n[0] > 100);
  CHECK(n[1] == 0);
  const double away[3] = {0, 0.9, 6};
  CHECK(!gr::cross_portal(out, away, forth, true));  // a pad with no water near it
}

TEST(a_column_splashes_where_a_shot_goes_in_and_comes_out) {
  gl::Plan plan;
  gl::add_column(plan, {{10, 1.2, 5}, 0.65, 0.55, 1.2});
  gr::PortalWater w;
  w.settings.water.breath = 0;
  gr::set_portals(w, plan);
  CHECK(w.pools.size() == 1 && w.pools[0].water.round);
  const double from[3] = {10, 1.2, 0}, through[3] = {10, 1.2, 9}, past[3] = {11.5, 1.2, 9};
  const double over[3] = {10, 9, 5.5};
  CHECK(gr::shoot_portals(w, from, past) == 0);
  CHECK(gr::shoot_portals(w, from, over) == 0);
  CHECK(gr::shoot_portals(w, from, through) == 1);
  // Round the column from the world's x: a quarter turn back where it went in, one on where out.
  const double round = w.pools[0].water.half[0] / 2;
  int in = 0, out = 0, astray = 0;
  for (const ge::water::StandingDrop& d : w.pools[0].water.drops) {
    const double x = static_cast<double>(d.from[0]);
    if (static_cast<double>(d.leaves[2]) <= 0 || std::fabs(std::fabs(x) - round) > 0.3) ++astray;
    ++(x < 0 ? in : out);
  }
  CHECK(astray == 0);
  CHECK(in > 0 && out > in);
  // Somebody going in splashes out at the side they came from.
  gr::PortalWater v;
  v.settings.water.breath = 0;
  gr::set_portals(v, plan);
  const double at[3] = {10, 0.9, 4.6}, forth[3] = {0, 0, 8};
  CHECK(gr::cross_portal(v, at, forth, false));
  double middle = 0;
  for (const ge::water::StandingDrop& d : v.pools[0].water.drops)
    middle += static_cast<double>(d.from[0]) / static_cast<double>(v.pools[0].water.drops.size());
  CHECK(std::fabs(middle + round) < 0.2);
}

TEST(the_threads_repeat) {
  const uint32_t side = 32;
  const std::vector<uint8_t> v = gr::portal_threads(side);
  CHECK(v.size() == size_t{4} * side * side * side);
  const auto at = [&](uint32_t x, uint32_t y, uint32_t z) {
    return static_cast<int>(v[((z * side + y) * side + x) * size_t{4} + 1]);  // the clouds: smooth
  };
  int seam = 0, inside = 0, low = 255, high = 0;
  for (uint32_t a = 0; a < side; ++a)
    for (uint32_t b = 0; b < side; ++b) {
      seam = std::max(seam, std::abs(at(0, a, b) - at(side - 1, a, b)));
      inside = std::max(inside, std::abs(at(16, a, b) - at(15, a, b)));
      low = std::min(low, at(a, b, 5));
      high = std::max(high, at(a, b, 5));
    }
  CHECK(seam < 2 * inside + 8);
  CHECK(high - low > 80);
}
