// The blood of a body burst apart (games/shooters_edge/app/gib_blood.hpp): the litres by the
// setting, the blobs adding up to them and the same for the same seed, their flight landing on a
// room's floor, walls and ceiling, a stain stretched by a slanting landing, a pool, a ceiling's
// drips coming slower as it drains, and the specks that end where each blob lands.
//
// ge:summary Tests the blood a body bursting apart throws: litres, blobs, flight, stains, drips
// ge:keywords test gib-blood r_blood_gibs blobs stain pool ceiling-drip splatter
// ge:skill shooter
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/app/gib_blood.hpp"

namespace {

namespace fx = shooters_edge::effects;

// A box room 4 m wide, 3 m high: the floor at y 0, the ceiling at 3, walls at x and z of +-2.
bool room(void*, const double a[3], const double b[3], fx::GibStrike* out) {
  struct Plane {
    int axis;
    double at, n;
  };
  const Plane planes[] = {{1, 0, 1}, {1, 3, -1}, {0, -2, 1}, {0, 2, -1}, {2, -2, 1}, {2, 2, -1}};
  double best = 2;
  for (const Plane& p : planes) {
    const double da = a[p.axis] - p.at, db = b[p.axis] - p.at;
    if (da * p.n < 0 || db * p.n >= 0) continue;  // not crossing it from inside
    const double f = da / (da - db);
    if (f >= best) continue;
    best = f;
    for (int k = 0; k < 3; ++k) {
      out->at[k] = a[k] + (b[k] - a[k]) * f;
      out->normal[k] = k == p.axis ? p.n : 0;
    }
    out->frac = f;
  }
  return best <= 1;
}

fx::GibBurst burst(double amount) {
  fx::GibBurst b;
  b.at[1] = 1.0;
  b.amount = amount;
  b.floor_y = 0;
  return b;
}

}  // namespace

TEST(a_burst_throws_two_and_a_half_litres_at_one_and_four_times_that_at_two) {
  CHECK(fx::gib_litres(0) == 0);
  CHECK(std::fabs(fx::gib_litres(1) - 2.5) < 1e-12);
  CHECK(std::fabs(fx::gib_litres(2) - 10) < 1e-12);
  CHECK(fx::gib_litres(5) == fx::gib_litres(2));
}

TEST(the_blobs_add_up_to_the_litres_and_are_the_same_for_the_same_seed) {
  const fx::GibWorld world{nullptr, &room};
  for (double amount : {0.5, 1.0, 2.0}) {
    std::vector<fx::GibDrop> a, b, c;
    fx::gib_drops(burst(amount), 7, world, a);
    fx::gib_drops(burst(amount), 7, world, b);
    fx::gib_drops(burst(amount), 8, world, c);
    double ml = 0;
    for (const fx::GibDrop& d : a) ml += d.volume_ml;
    CHECK(std::fabs(ml - 1000 * fx::gib_litres(amount)) < 1e-6);
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) CHECK(a[i].land_s == b[i].land_s);
    CHECK(c[0].volume_ml != a[0].volume_ml);
  }
  std::vector<fx::GibDrop> none;
  fx::gib_drops(burst(0), 7, world, none);
  CHECK(none.empty());
}

TEST(in_a_closed_room_every_blob_lands_on_its_floor_walls_or_ceiling) {
  const fx::GibWorld world{nullptr, &room};
  std::vector<fx::GibDrop> drops;
  fx::gib_drops(burst(2), 3, world, drops);
  int floor = 0, wall = 0, ceiling = 0;
  for (const fx::GibDrop& d : drops) {
    CHECK(d.lands);
    CHECK(d.land_s > 0 && d.land_s < fx::kFlyS);
    // Where its flight has it when it lands is where it landed (within the traced step's chord).
    double p[3];
    fx::gib_drop_at(d, d.land_s, p);
    for (int k = 0; k < 3; ++k) CHECK(std::fabs(p[k] - d.at[k]) < 0.05);
    floor += d.face == fx::GibFace::floor;
    wall += d.face == fx::GibFace::wall;
    ceiling += d.face == fx::GibFace::ceiling;
  }
  // The gush pools under the body; the flung blood reaches every side.
  CHECK(floor > wall);
  CHECK(wall > 0);
  CHECK(ceiling > 0);
}

TEST(a_slanting_landing_stretches_its_stain_along_its_slide_and_a_big_floor_blob_pools) {
  fx::GibDrop d;
  d.lands = true;
  d.volume_ml = 2;
  d.diameter_m = 0.0156;
  d.normal[1] = 1;
  d.land_v[1] = -5;  // straight down
  const fx::GibSplat square = fx::gib_splat(d);
  CHECK(square.length_m == square.width_m);
  CHECK(!square.pools);
  d.land_v[0] = 8.66;  // 30 degrees off the floor
  d.land_v[1] = -5;
  const fx::GibSplat slant = fx::gib_splat(d);
  CHECK(slant.length_m > 1.8 * slant.width_m);
  CHECK(slant.along[0] > 0.99);
  d.volume_ml = 50;
  d.diameter_m = 0.0457;
  const fx::GibSplat pool = fx::gib_splat(d);
  CHECK(pool.pools);
  // 50 ml spread 1.5 mm deep: about 21 cm across.
  CHECK(pool.pool_m > 0.18 && pool.pool_m < 0.24);
  CHECK(pool.width_m <= fx::kSplatMaxM);
}

TEST(a_ceiling_stain_drips_by_the_blood_it_holds_slower_as_it_drains_and_a_wall_runs) {
  fx::GibDrop d;
  d.lands = true;
  d.diameter_m = 0.02;
  d.normal[1] = -1;
  d.land_v[1] = 4;
  d.face = fx::GibFace::ceiling;
  d.volume_ml = 0.5;
  CHECK(fx::gib_splat(d).drips == 0);
  d.volume_ml = 5;
  CHECK(fx::gib_splat(d).drips == 3);
  d.volume_ml = 100;
  CHECK(fx::gib_splat(d).drips == fx::kMostDrips);
  double was = 0, gap = 0;
  for (int k = 0; k < fx::kMostDrips; ++k) {
    const double s = fx::gib_drip_s(k, 11);
    CHECK(s > was);
    if (k > 0) gap = s - was;
    was = s;
  }
  CHECK(gap > 0.4);
  d.face = fx::GibFace::wall;
  d.normal[1] = 0;
  d.normal[0] = 1;
  CHECK(fx::gib_splat(d).runs);
}

TEST(each_blob_rides_as_specks_gone_when_it_lands_with_mist_and_a_spatter) {
  const fx::GibWorld world{nullptr, &room};
  std::vector<fx::GibDrop> drops;
  fx::gib_drops(burst(1), 5, world, drops);
  fx::Particles a, b;
  fx::gib_spray(burst(1), drops, 5, &a);
  fx::gib_spray(burst(1), drops, 5, &b);
  CHECK(a.size() > drops.size() * 2);
  CHECK(a.size() == b.size());
  // The first specks are the first blob's: no longer alive than its flight.
  CHECK(a[0].life <= drops[0].land_s + 1e-6);
  CHECK(a[0].fall == 1);
  fx::Particles none;
  fx::gib_spray(burst(0), drops, 5, &none);
  CHECK(none.empty());
}

TEST(a_small_piece_struck_hard_on_a_wall_mostly_sticks_slides_down_and_lets_go) {
  const double wall[3] = {-1, 0, 0}, floor[3] = {0, 1, 0}, ceiling[3] = {0, -1, 0};
  const double hard[3] = {6, 0, 0}, soft[3] = {1, 0, 0}, up[3] = {0, 6, 0};
  int stuck = 0;
  for (uint32_t seed = 0; seed < 400; ++seed) stuck += fx::gib_stick(0.2, hard, wall, seed).sticks;
  CHECK(stuck > 400 * (fx::kStickChance - 0.1) && stuck < 400 * (fx::kStickChance + 0.1));
  for (uint32_t seed = 0; seed < 50; ++seed) {
    CHECK(!fx::gib_stick(0.2, soft, wall, seed).sticks);   // too slow
    CHECK(!fx::gib_stick(0.5, hard, wall, seed).sticks);   // too big
    CHECK(!fx::gib_stick(0.2, hard, floor, seed).sticks);  // a floor holds it anyway
  }
  fx::GibStick k;
  for (uint32_t seed = 0; !k.sticks; ++seed) k = fx::gib_stick(0.2, hard, wall, seed);
  CHECK(!k.ceiling && k.crawl > 0 && k.slide_m > 0);
  // Still while it holds, then sliding ever faster up to its crawl, then gone.
  CHECK(fx::gib_stuck_at(k, k.hold_s * 0.5).down_m == 0);
  const double a = fx::gib_stuck_at(k, k.hold_s + 0.1).down_m;
  const double b = fx::gib_stuck_at(k, k.hold_s + 0.2).down_m;
  CHECK(a > 0 && b - a > a);
  CHECK(!fx::gib_stuck_at(k, k.hold_s + 0.2).gone || b >= k.slide_m);
  const fx::GibStuck end = fx::gib_stuck_at(k, k.hold_s + 1000);
  CHECK(end.gone && end.down_m == k.slide_m);
  double down[3];
  fx::gib_down_face(wall, down);
  CHECK(down[1] < -0.999);
  // The ceiling: held, then dropped.
  fx::GibStick c;
  for (uint32_t seed = 0; !c.sticks; ++seed) c = fx::gib_stick(0.2, up, ceiling, seed);
  CHECK(c.ceiling && !fx::gib_stuck_at(c, c.hold_s * 0.5).gone &&
        fx::gib_stuck_at(c, c.hold_s + 0.01).gone);
}
