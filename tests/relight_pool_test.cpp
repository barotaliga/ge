// engine/relight/pool: a pool on the floor of a room with one lamp and a wall between. An open
// point reads the lamp's own irradiance and one behind the wall none of it; the lamp put out, the
// pool goes dark, its room's light with it; a flash lights the points it sees and no other. A point
// in rock shows its nearest open neighbour's light. A pool told to leave the day out has no sun and
// no sky. The grid is the same to the byte whatever the worker count.
//
// ge:summary Tests for a pool's living light: open, behind a wall, out, a flash, in rock, the day
// ge:keywords test relight pool-light build_pool light_pool liquid determinism workers
// ge:skill render testing
#include "relight/pool.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "relight/field.hpp"

namespace {

namespace b = ge::bake;
namespace rl = ge::relight;

void quad(b::Scene& s, const float p[3], const float a[3], const float c[3], uint32_t of = 0) {
  const auto at = static_cast<uint32_t>(s.positions.size() / 3);
  const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  for (const auto& w : shares)
    for (int k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
  s.tri_material.insert(s.tri_material.end(), 2, of);
  s.tri_chart.insert(s.tri_chart.end(), 2, b::kNoChart);
}

// A floor 8 m square under a ceiling (or, `sky`, a sky with a sun), a lamp at x = -2 and a wall to
// the ceiling at x = 1.
b::Scene room(bool sky = false) {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  const float lo[3] = {-4, 0, -4}, x[3] = {8, 0, 0}, z[3] = {0, 0, 8};
  quad(s, lo, z, x);
  const float top[3] = {-4, 4, -4};
  quad(s, top, x, z, sky ? 1 : 0);
  const float foot[3] = {1, 0, -4}, up[3] = {0, 4, 0};
  quad(s, foot, up, z);
  const float back[3] = {1.1f, 0, -4};
  quad(s, back, z, up);
  b::Light l;
  l.pos[0] = -2;
  l.pos[1] = 3;
  l.colour[0] = 8;
  l.colour[1] = 6;
  l.colour[2] = 4;
  l.core = 0.3;
  l.reach = 20;
  s.lights.push_back(l);
  if (sky) {
    for (float& c : s.sky) c = 0.5f;
    b::Light sun;
    sun.kind = b::LightKind::sun;
    sun.dir[0] = sun.dir[2] = 0;
    sun.dir[1] = -1;
    for (double& c : sun.colour) c = 3;
    s.lights.push_back(sun);
  }
  return s;
}

struct Stage {
  b::Scene scene;
  b::Bvh tree;
  rl::Field field;
  explicit Stage(b::Scene s) : scene(std::move(s)) {
    tree = b::build_bvh(scene);
    rl::Spec spec;
    spec.mood = 0;
    field = rl::build_field(scene, spec);
  }
  std::vector<float> lit(const rl::PoolLight& pool, std::vector<float> levels = {},
                         std::vector<b::Light> guests = {}) const {
    std::vector<float> out;
    rl::light_pool(pool, levels, guests, scene, &tree, out);
    return out;
  }
};

rl::PoolSpec whole_floor() {
  rl::PoolSpec spec;
  spec.box[0] = spec.box[1] = -3.9;
  spec.box[2] = spec.box[3] = 3.9;
  spec.level = 0.3;
  return spec;
}

size_t nearest(const rl::PoolLight& p, double x, double z) {
  const auto i = std::lround((x - p.box[0]) / (p.box[2] - p.box[0]) * (p.nx - 1));
  const auto j = std::lround((z - p.box[1]) / (p.box[3] - p.box[1]) * (p.nz - 1));
  return static_cast<size_t>(j * p.nx + i);
}

}  // namespace

TEST(an_open_point_is_lit_one_behind_the_wall_is_not_and_a_flash_lights_what_it_sees) {
  const Stage s(room());
  const rl::PoolLight pool = rl::build_pool(s.field, s.scene, s.tree, whole_floor());
  CHECK(!pool.empty());
  CHECK(pool.nx * pool.nz <= rl::kPoolPoints);
  const std::vector<float> on = s.lit(pool);
  const size_t open = nearest(pool, -2, 0), dark = nearest(pool, 3, 0);
  // The lamp stands 2.65 m over the point, near enough straight up: colour x fall, and the room.
  const rl::PoolPoint& p = pool.points[open];
  CHECK(p.lamp[0] == 0);
  CHECK(p.lamp[1] == rl::kNoLamp);
  CHECK(p.share[0] > 0.1f && p.share[0] < 0.16f);
  CHECK(on[open * 3] > 8 * p.share[0]);
  CHECK(on[open * 3] > on[open * 3 + 2] * 1.5f);  // the lamp's own warm colour
  CHECK(pool.points[dark].lamp[0] == rl::kNoLamp);
  CHECK(on[dark * 3] < 0.02f * on[open * 3]);

  const std::vector<float> half = s.lit(pool, {0.5f});
  CHECK(std::fabs(half[open * 3] - 0.5f * on[open * 3]) < 0.001f);
  const std::vector<float> out = s.lit(pool, {0});
  CHECK(out[open * 3] < 1e-3f);

  b::Light flash = s.scene.lights[0];
  flash.pos[0] = 3;
  flash.pos[1] = 1.5;
  const std::vector<float> lit = s.lit(pool, {}, {flash});
  CHECK(lit[dark * 3] > 1);
  CHECK(lit[open * 3] == on[open * 3]);
}

TEST(a_point_in_rock_shows_its_open_neighbour) {
  const Stage s(room());
  rl::PoolSpec spec = whole_floor();
  spec.open = [](double x, double) { return x < -1; };
  const rl::PoolLight pool = rl::build_pool(s.field, s.scene, s.tree, spec);
  const size_t in_rock = nearest(pool, 3, 0);
  CHECK(pool.points[in_rock].of != in_rock);
  const std::vector<float> on = s.lit(pool);
  CHECK(on[in_rock * 3] == on[size_t{pool.points[in_rock].of} * 3]);
  CHECK(on[in_rock * 3] > 0.1f);
  spec.open = [](double, double) { return false; };
  CHECK(rl::build_pool(s.field, s.scene, s.tree, spec).empty());
}

TEST(the_day_is_left_out_when_asked) {
  const Stage s(room(true));
  rl::PoolSpec spec = whole_floor();
  const rl::PoolLight with = rl::build_pool(s.field, s.scene, s.tree, spec);
  spec.day = false;
  const rl::PoolLight without = rl::build_pool(s.field, s.scene, s.tree, spec);
  const size_t far = nearest(with, 3, 0);  // the lamp's light never comes here
  CHECK(s.lit(with)[far * 3] > 2.5f);
  CHECK(s.lit(without)[far * 3] < 1.5f);  // what the walls send back of the day, no more
  CHECK(without.points[far].lamp[0] == rl::kNoLamp);
}

TEST(a_sky_in_pieces_lights_the_pool_in_its_own_colours) {
  b::Scene scene = room(true);
  scene.lights.clear();
  scene.dome.emplace();
  scene.dome->light[b::kDomeUnder - 1] = {0, 0, 2};  // blue overhead, dark all round
  const Stage s(std::move(scene));
  const rl::PoolLight pool = rl::build_pool(s.field, s.scene, s.tree, whole_floor());
  const std::vector<float> lit = s.lit(pool);
  const size_t mid = nearest(pool, -1, 0) * 3;
  CHECK_MSG(lit[mid + 2] > 0.2f && lit[mid] < 0.01f,
            std::to_string(lit[mid]) + ", " + std::to_string(lit[mid + 2]));
}

// The sky turns from noon to dusk: the pool ends where one built under dusk is, and back at noon
// where it was. What the light does past its first bounce is what it is off by.
TEST(a_pool_follows_the_sky_as_it_changes) {
  b::SkyDome noon, dusk;
  for (size_t p = 0; p < noon.light.size(); p++) {
    noon.light[p] = {0.6f, 0.8f, 1.2f};
    dusk.light[p] = {0.1f + static_cast<float>(p) * 0.03f, 0.1f, 0.05f};
  }
  b::Scene open = room(true);
  open.lights.clear();
  open.dome = dusk;
  const Stage late(open);
  open.dome = noon;
  const Stage s(open);
  const rl::PoolLight pool = rl::build_pool(s.field, s.scene, s.tree, whole_floor());
  const std::vector<float> was = s.lit(pool),
                           want = late.lit(
                               rl::build_pool(late.field, late.scene, late.tree, whole_floor()));
  std::vector<float> now;
  rl::light_pool(pool, {}, {}, s.scene, nullptr, now, &dusk);
  CHECK(now.size() == want.size() && !now.empty());
  double moved = 0, wrong = 0;
  for (size_t i = 0; i < now.size(); i++) {
    moved += std::fabs(double{was[i]} - double{want[i]});
    wrong += std::fabs(double{now[i]} - double{want[i]});
  }
  CHECK_MSG(wrong < moved * 0.1, "dusk is " + std::to_string(wrong / moved) + " wrong");
  rl::light_pool(pool, {}, {}, s.scene, nullptr, now, &noon);
  CHECK(now == was);
}

TEST(the_grid_is_the_same_for_any_worker_count) {
  const Stage s(room());
  rl::PoolSpec spec = whole_floor();
  spec.workers = 1;
  const rl::PoolLight one = rl::build_pool(s.field, s.scene, s.tree, spec);
  spec.workers = 5;
  const rl::PoolLight five = rl::build_pool(s.field, s.scene, s.tree, spec);
  const std::vector<float> a = s.lit(one), c = s.lit(five);
  CHECK(a.size() == c.size());
  CHECK(std::memcmp(a.data(), c.data(), a.size() * sizeof(float)) == 0);
}
