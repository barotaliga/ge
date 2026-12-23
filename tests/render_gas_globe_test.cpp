// A blast under water (engine/render/gas_globe.hpp): the globe swells, is crushed, swells smaller
// and tears; a record keeps the blast's own clock, place and size; the ring keeps the newest.
//
// ge:summary Tests of the gas globe: its two beats, its record, its ring
// ge:keywords test render gas globe underwater explosion bubble globe_radius add_globe
// ge:skill render testing
#include "render/gas_globe.hpp"

#include <cmath>

#include "check.hpp"

using namespace ge::render;

TEST(the_globe_beats_twice_the_second_smaller_and_tears) {
  double widest[2] = {0, 0}, last = 0;
  for (int i = 0; i * 0.001 < kGlobeBeatS[0] + kGlobeBeatS[1]; ++i) {
    const double t = i * 0.001;
    const double r = globe_radius(t);
    double& w = widest[t < kGlobeBeatS[0] ? 0 : 1];
    w = std::fmax(w, r);
    CHECK(r >= 0 && r <= 1);
    CHECK(t < 0.004 || std::fabs(r - last) < 0.1);  // no jump between the beats
    last = r;
  }
  CHECK(widest[0] > 0.99);
  CHECK(widest[1] < 0.7 && widest[1] > 0.5);
  CHECK(globe_radius(kGlobeBeatS[0]) < 0.35);
  CHECK(globe_radius(-1) == 0);
  CHECK(globe_radius(1) == 0);
}

TEST(a_globe_is_one_record_and_the_ring_keeps_the_newest) {
  GasGlobes g;
  GasGlobe b;
  b.born_s = 100;
  b.at[1] = 2;
  b.radius_m = 0.5;
  b.surface_y = 4;
  add_globe(g, b);
  CHECK(globes_live(g));
  CHECK(g.ring[0].born == 0 && g.ring[0].at[1] == 2 && g.ring[0].radius == 0.5f);
  CHECK(g.ring[0].surface_y == 4);
  for (uint32_t k = 0; k < kMaxGlobes; ++k) {
    b.born_s = 101 + k;
    b.seed = k + 1;
    add_globe(g, b);
  }
  CHECK(g.added == kMaxGlobes + 1);
  CHECK(g.ring[0].seed == kMaxGlobes);  // the first was written over
  clear_globes(g);
  CHECK(!globes_live(g));
}
