// engine/water/through.hpp: the bent path crosses where Snell's law holds; swapping the lamp and
// the point keeps the crossing; head on it crosses straight over the point, with the lens
// gathering the light going in and spreading it coming out; no crossing on one side of the level
// or outside the pool's plan; the water's extinction dims it.
//
// ge:summary Test: light across a water surface: Snell's crossing, reciprocity, lens, misses
// ge:keywords test water through-water snell refraction crossing lens reciprocity extinction
// ge:skill water testing
#include <cmath>

#include "check.hpp"
#include "water/through.hpp"

namespace {

namespace gw = ge::water;

gw::SurfacePool pool() {
  gw::SurfacePool p;
  p.box[0] = -10;
  p.box[1] = -10;
  p.box[2] = 10;
  p.box[3] = 10;
  p.level = 0;
  p.extinction = 0;
  return p;
}

double sin_off_vertical(const double a[3], const double b[3]) {
  const double dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dz * dz) / std::sqrt(dx * dx + dy * dy + dz * dz);
}

}  // namespace

TEST(the_bent_path_crosses_where_snells_law_holds) {
  const double lamp[3] = {-2, 3, 1}, p[3] = {1.5, -1.2, -0.5};
  const gw::Crossing c = gw::light_across(lamp, p, pool());
  CHECK(c.crosses);
  CHECK(std::abs(c.at[1]) < 1e-12);
  const double air = sin_off_vertical(lamp, c.at), water = sin_off_vertical(p, c.at);
  CHECK_MSG(std::abs(air - gw::kWaterIndex * water) < 1e-6, "n_air sin a = n_water sin w");
  // The light arrives from the crossing, steeper than the straight line from the lamp.
  const double straight_sin = sin_off_vertical(lamp, p);
  CHECK(sin_off_vertical(c.at, p) < straight_sin);
  // The lamp's half and the point's half add up to more than the straight line.
  CHECK(c.near + c.far > std::sqrt(3.5 * 3.5 + 4.2 * 4.2 + 1.5 * 1.5));
}

TEST(swapping_the_lamp_and_the_point_keeps_the_crossing) {
  const double a[3] = {-2, 3, 1}, b[3] = {1.5, -1.2, -0.5};
  const gw::Crossing in = gw::light_across(a, b, pool());
  const gw::Crossing out = gw::light_across(b, a, pool());
  CHECK(in.crosses && out.crosses);
  for (int i = 0; i < 3; ++i) CHECK(std::abs(in.at[i] - out.at[i]) < 1e-9);
  // Going in the lens gathers it, coming out it spreads it (n^2 apart, Fresnel alike).
  CHECK(in.share > out.share);
  CHECK(std::abs(in.share / out.share - gw::kWaterIndex * gw::kWaterIndex) < 1e-9);
}

TEST(head_on_it_crosses_straight_over_the_point_and_the_lens_gathers_it) {
  const double lamp[3] = {0, 2, 0}, p[3] = {0, -1, 0};
  const gw::Crossing c = gw::light_across(lamp, p, pool());
  CHECK(c.crosses);
  CHECK(std::abs(c.at[0]) < 1e-9 && std::abs(c.at[2]) < 1e-9);
  CHECK(std::abs(c.from[1] - 1) < 1e-12);
  const double seems = 2 + 1 / gw::kWaterIndex;
  CHECK(std::abs(c.share - 0.98 * 9 / (seems * seems)) < 1e-9);
}

TEST(no_crossing_on_one_side_or_outside_the_pool) {
  const double lamp[3] = {0, 2, 0}, dry[3] = {1, 0.5, 0}, far_off[3] = {20, -1, 0};
  CHECK(!gw::light_across(lamp, dry, pool()).crosses);
  CHECK(!gw::light_across(lamp, far_off, pool()).crosses);
  const gw::Crossing none = gw::light_across(lamp, dry, pool());
  CHECK(none.share == 1);
}

TEST(the_waters_extinction_dims_it_over_its_way_through) {
  gw::SurfacePool murky = pool();
  murky.extinction = 0.5;
  const double lamp[3] = {0, 2, 0}, p[3] = {0, -2, 0};
  const double clear = gw::light_across(lamp, p, pool()).share;
  const double dim = gw::light_across(lamp, p, murky).share;
  CHECK(std::abs(dim / clear - std::exp(-1.0)) < 1e-9);
}
