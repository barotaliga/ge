// engine/relight/air.hpp: two rooms with a solid wall between, one with a lamp, the other under an
// open sky. The air of the lamp's room names the lamp, all of it seen near it, and has the light
// its walls send back; behind the wall no cell names it. The open room's air sees the sky above it
// and the lamp's room none. A cell in the wall is solid, and one beside it knows how far off the
// wall is. A lamp far from every face has its near limit widened, so the fog shows no ball round
// it. The air is the same to the byte whatever the worker count, and a solve told to stop
// comes back with nothing.
//
// ge:summary Tests for the air's cells: a lamp named, hidden by a wall, the open sky, workers
// ge:keywords test relight air-field build_air air-cell lamp-visibility sky-openness wall workers
// ge:skill render testing
#include "relight/air.hpp"

#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

#include "check.hpp"

namespace {

namespace b = ge::bake;
namespace rl = ge::relight;

// A quad p, p+a, p+a+c, p+c, facing a x c.
void quad(b::Scene& s, std::vector<float> p, std::vector<float> a, std::vector<float> c,
          uint32_t m) {
  const auto at = static_cast<uint32_t>(s.positions.size() / 3);
  const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  for (const auto& w : shares)
    for (size_t k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
  s.tri_material.insert(s.tri_material.end(), 2, m);
  s.tri_chart.insert(s.tri_chart.end(), 2, b::kNoChart);
}

// A box from `lo`, `size` across, its faces turned in, its lid of `lid`.
void room(b::Scene& s, std::vector<float> lo, std::vector<float> size, uint32_t lid) {
  const std::vector<float> x = {size[0], 0, 0}, y = {0, size[1], 0}, z = {0, 0, size[2]};
  quad(s, lo, z, x, 0);
  quad(s, {lo[0], lo[1] + size[1], lo[2]}, x, z, lid);
  quad(s, lo, y, z, 0);
  quad(s, {lo[0] + size[0], lo[1], lo[2]}, z, y, 0);
  quad(s, lo, x, y, 0);
  quad(s, {lo[0], lo[1], lo[2] + size[2]}, y, x, 0);
}

b::Scene two_rooms() {
  b::Scene s;
  s.materials.push_back({{0.5f, 0.4f, 0.3f}, {0, 0, 0}, false});
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  room(s, {-8, 0, -4}, {8, 5, 8}, 0);
  room(s, {2, 0, -4}, {8, 5, 8}, 1);
  b::Light l;
  l.pos[0] = -4;
  l.pos[1] = 2.6;
  l.colour[0] = 6;
  l.colour[1] = 5;
  l.colour[2] = 4;
  l.radius = 0.1;
  l.core = 0.4;
  l.reach = 20;
  s.lights.push_back(l);
  return s;
}

struct Built {
  b::Scene scene = two_rooms();
  b::Bvh tree;
  rl::Field field;
  Built() {
    tree = b::build_bvh(scene);
    rl::Spec spec;
    spec.mood = 0;
    field = rl::build_field(scene, spec);
  }
};

const rl::AirCell& cell_at(const rl::AirField& a, double x, double y, double z) {
  const double p[3] = {x, y, z};
  size_t i[3];
  for (int k = 0; k < 3; k++) {
    const double c = std::floor((p[k] - a.lo[k]) / a.cell);
    CHECK(c >= 0 && c < a.n[k]);
    i[k] = static_cast<size_t>(c);
  }
  return a.cells[i[0] + a.n[0] * (i[1] + a.n[1] * i[2])];
}

}  // namespace

TEST(the_air_knows_its_lamps_and_its_sky_and_a_wall_hides_both) {
  const Built w;
  rl::AirSpec spec;
  spec.cell = 1;
  const rl::AirField a = rl::build_air(w.field, w.scene, w.tree, spec);
  CHECK(!a.empty());
  CHECK(a.cells.size() == size_t{a.n[0]} * a.n[1] * a.n[2]);
  const rl::AirCell& lit = cell_at(a, -5.5, 2, 1.5);
  CHECK(lit.open == 255);
  CHECK(lit.lamp[0] == 0 && lit.seen[0] == 255);
  CHECK(lit.lamp[1] == rl::kNoLamp);
  CHECK(lit.room != 0);  // the walls' light
  CHECK(lit.sky == 0);
  const rl::AirCell& yard = cell_at(a, 6, 4, 0);
  CHECK(yard.open == 255);
  CHECK(yard.lamp[0] == rl::kNoLamp);
  // Most of the round over a cell near the open lid is sky, and it comes from above.
  CHECK(yard.sky > 70);
  CHECK(yard.sky_way[1] > 60);
  CHECK(cell_at(a, 6, 0.6, 0).sky < yard.sky);
  // Between the rooms there is no air of its own.
  CHECK(cell_at(a, 1, 2.5, 0).open != 255);
  // The wall at x = 0 is under a cell away toward +x.
  const rl::AirCell& by = cell_at(a, -0.6, 2.5, 0.5);
  CHECK(by.wall[1] < 96);
}

TEST(a_lamp_hung_in_the_open_has_no_halo_and_one_on_a_wall_does) {
  Built w;
  const rl::AirField hung = rl::build_air(w.field, w.scene, w.tree, {});
  CHECK(hung.lamps.size() == 1);
  CHECK(hung.lamps[0].near2 > 2 * 2);  // 2.4 m from the nearest face
  w.scene.lights[0].pos[1] = 4.7;
  const rl::AirField fixed = rl::build_air(w.field, w.scene, w.tree, {});
  CHECK(std::fabs(fixed.lamps[0].near2 - 0.4f * 0.4f) < 1e-6f);  // its own core
}

TEST(the_air_is_the_same_whatever_the_workers) {
  const Built w;
  rl::AirSpec one;
  one.workers = 1;
  rl::AirSpec many;
  many.workers = 5;
  const rl::AirField a = rl::build_air(w.field, w.scene, w.tree, one);
  const rl::AirField c = rl::build_air(w.field, w.scene, w.tree, many);
  CHECK(a.cells.size() == c.cells.size());
  CHECK(std::memcmp(a.cells.data(), c.cells.data(), a.cells.size() * sizeof(rl::AirCell)) == 0);
}

TEST(the_air_told_to_stop_comes_back_with_nothing) {
  const Built w;
  const std::atomic<bool> stop{true};
  rl::AirSpec spec;
  spec.stop = &stop;
  CHECK(rl::build_air(w.field, w.scene, w.tree, spec).empty());
}
