// A map surveyed (kits/brush/survey.hpp): leaf cells by family, liquid bodies joined where their
// leaves touch and ordered deepest first, a slice through the fixture's halls, entities' places and
// the class glob.
//
// ge:summary Test: leaf cells by family, liquid bodies, a slice, entity places and the class glob
// ge:keywords test brush survey cell liquid-bodies deepest slice entity-place glob
// ge:skill brush testing
#include <cmath>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/survey.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "core/prng.hpp"

namespace br = ge::brush;

namespace {

br::Map fixture(br::Family family) {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map m;
  CHECK(br::write_bsp(br::sample_fixture(), family, &bytes, &error));
  CHECK(br::read_bsp(bytes, &m, &error));
  return m;
}

br::Leaf box(int32_t contents, float x0, float y0, float z0, float x1, float y1, float z1) {
  br::Leaf l;
  l.contents = contents;
  l.mins[0] = x0, l.mins[1] = y0, l.mins[2] = z0;
  l.maxs[0] = x1, l.maxs[1] = y1, l.maxs[2] = z1;
  return l;
}

}  // namespace

TEST(leaf_cells_read_each_familys_contents) {
  br::Map m;
  m.family = br::Family::v29;
  CHECK(br::leaf_cell(m, box(-1, 0, 0, 0, 0, 0, 0)) == br::Cell::empty);
  CHECK(br::leaf_cell(m, box(-2, 0, 0, 0, 0, 0, 0)) == br::Cell::solid);
  CHECK(br::leaf_cell(m, box(-3, 0, 0, 0, 0, 0, 0)) == br::Cell::water);
  CHECK(br::leaf_cell(m, box(-4, 0, 0, 0, 0, 0, 0)) == br::Cell::slime);
  CHECK(br::leaf_cell(m, box(-5, 0, 0, 0, 0, 0, 0)) == br::Cell::lava);
  CHECK(br::leaf_cell(m, box(-6, 0, 0, 0, 0, 0, 0)) == br::Cell::sky);
  CHECK(br::leaf_cell(m, box(-10, 0, 0, 0, 0, 0, 0)) == br::Cell::water);
  m.family = br::Family::v38;
  CHECK(br::leaf_cell(m, box(1 | 0x20, 0, 0, 0, 0, 0, 0)) == br::Cell::solid);
  CHECK(br::leaf_cell(m, box(0x8, 0, 0, 0, 0, 0, 0)) == br::Cell::lava);
  CHECK(br::leaf_cell(m, box(0x20, 0, 0, 0, 0, 0, 0)) == br::Cell::water);
  CHECK(br::leaf_cell(m, box(0, 0, 0, 0, 0, 0, 0)) == br::Cell::empty);
  CHECK(br::cell_char(br::Cell::lava) == '!' && std::string(br::cell_name(br::Cell::sky)) == "sky");
}

TEST(liquid_bodies_join_touching_leaves_deepest_first) {
  br::Map m;
  m.family = br::Family::v29;
  m.leaves = {
      box(-3, 0, 0, -64, 64, 64, 0),      // a pool of water in two leaves that touch
      box(-3, 64, 0, -32, 128, 64, 0),    //
      box(-5, 512, 0, -128, 576, 64, 0),  // a deep lava pit
      box(-3, 900, 0, -16, 960, 64, 0),   // a shallow puddle apart from the pool
      box(-2, 0, 0, 0, 999, 999, 999),    // solid: not a liquid
  };
  const std::vector<br::LiquidBody> b = br::liquid_bodies(m);
  CHECK(b.size() == 3);
  CHECK(b[0].kind == br::Cell::lava && b[0].depth() == 128 && b[0].leaves == 1);
  CHECK(b[1].kind == br::Cell::water && b[1].depth() == 64 && b[1].leaves == 2);
  CHECK(b[1].mins[0] == 0 && b[1].maxs[0] == 128);
  CHECK(b[2].depth() == 16 && b[2].narrowest() == 60);
  CHECK(br::liquid_bodies(fixture(br::Family::v29)).empty());
}

TEST(a_slice_tells_the_halls_from_the_rock_round_them) {
  for (br::Family f : {br::Family::v29, br::Family::v38}) {
    const br::Map m = fixture(f);
    br::Slice s;
    std::string error;
    CHECK(br::slice_map(m, 2, 64, 32, &s, &error));
    CHECK(s.u_axis == 0 && s.v_axis == 1 && s.step == 32 && !s.rows.empty());
    // The hall's middle (256, 192) is open; the cell at the box's far corner is rock.
    const int col = int(std::lround((256 - s.u0) / 32)), row = int(std::lround((s.v0 - 192) / 32));
    CHECK(s.rows[size_t(row)][size_t(col)] == '.');
    CHECK(s.rows.back().back() == '#' || s.rows.front().back() == '#');
    size_t open = 0;
    for (const std::string& r : s.rows) {
      for (char c : r) open += c == '.';
    }
    CHECK(open > 100);
    CHECK(!br::slice_map(m, 2, 99999, 32, &s, &error) &&
          error.find("outside") != std::string::npos);
    CHECK(!br::slice_map(m, 0, 64, 0.5, &s, &error) && error.find("--step") != std::string::npos);
    CHECK(br::slice_map(m, 0, 256, 0, &s, &error) && s.u_axis == 1 && s.v_axis == 2 && s.step >= 8);
  }
}

TEST(a_line_is_clear_as_far_as_the_first_wall_on_it) {
  // Up from the hall's middle to its ceiling, against cells stepped along the same line.
  for (br::Family f : {br::Family::v29, br::Family::v38}) {
    const br::Map m = fixture(f);
    const double from[3] = {256, 192, 32}, to[3] = {256, 192, 2032};
    const double share = br::clear_share(m, from, to);
    int steps = 0;
    for (; steps < 8000; ++steps) {
      const float at[3] = {256, 192, float(from[2] + steps * 0.25)};
      if (br::cell_at(m, at) == br::Cell::solid) break;
    }
    const double z = from[2] + steps * 0.25;
    CHECK_MSG(std::abs(from[2] + share * (to[2] - from[2]) - z) <= 0.5,
              "a wall at " + std::to_string(z) + ", a clear share of " + std::to_string(share));
    const double near[3] = {256, 192, 40};
    CHECK(br::clear_share(m, from, near) == 1);
  }
}

TEST(entity_places_and_the_class_glob) {
  br::Map m;
  m.models.resize(2);
  m.models[1].mins[0] = -8, m.models[1].maxs[0] = 8;
  m.models[1].mins[1] = 0, m.models[1].maxs[1] = 32;
  m.models[1].mins[2] = 0, m.models[1].maxs[2] = 64;
  br::Entity door;
  door.pairs = {{"classname", "func_door"}, {"model", "*1"}, {"origin", "100 0 0"}};
  br::Entity torch;
  torch.pairs = {{"classname", "light_torch_small_walltorch"}, {"origin", "10 20 30"}};
  br::Entity bare;
  bare.pairs = {{"classname", "info_null"}};
  float lo[3], hi[3];
  CHECK(br::entity_place(m, door, lo, hi) && lo[0] == 92 && hi[0] == 108 && hi[2] == 64);
  const float inside[3] = {100, 16, 32}, beside[3] = {120, 16, 32};
  CHECK(br::box_distance(lo, hi, inside) == 0 && br::box_distance(lo, hi, beside) == 12);
  CHECK(br::entity_place(m, torch, lo, hi) && lo[1] == 20 && hi[1] == 20);
  CHECK(!br::entity_place(m, bare, lo, hi));
  CHECK(br::glob_match("light_torch*", "light_torch_small_walltorch"));
  CHECK(br::glob_match("*torch*", "light_torch_small_walltorch"));
  CHECK(br::glob_match("info_?ull", "info_null") && br::glob_match("light", "light"));
  CHECK(!br::glob_match("light", "light_torch") && !br::glob_match("torch*", "light_torch"));
}

TEST(a_march_up_meets_a_38_or_46_maps_sky_face_and_the_halls_ceiling) {
  // The weather fixture: a hall under a ceiling, a courtyard open to the sky. The 38 and 46
  // families' sky is a wall's face, found by the face marked where the march leaves the yard (the
  // 29 family's compilers leave sky leaves, which the fixture writer does not make).
  for (const br::Family family : {br::Family::v38, br::Family::v46}) {
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map m;
    CHECK_MSG(br::write_bsp(br::yard_fixture(), family, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
    const double up[3] = {0, 0, 1}, yard[3] = {320, 800, 32}, hall[3] = {320, -200, 32};
    CHECK(br::march(m, yard, up, 4096, 8) == br::Cell::sky);
    CHECK(br::march(m, hall, up, 4096, 8) == br::Cell::solid);
    CHECK(br::march(m, hall, up, 64, 8) == br::Cell::empty);  // the ceiling out of reach
  }
  // In the 29 family a ceiling with no sky leaf over it is a wall.
  br::Map m = fixture(br::Family::v29);
  const double up[3] = {0, 0, 1}, hall[3] = {256, 192, 32};
  CHECK(br::march(m, hall, up, 4096, 8) == br::Cell::solid);
}

TEST(a_march_ends_where_looking_at_every_step_would) {
  // The march passes over the steps that cannot leave a leaf; the end is the same.
  for (const br::Family family : {br::Family::v29, br::Family::v38, br::Family::v46}) {
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map m;
    CHECK_MSG(br::write_bsp(br::yard_fixture(), family, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
    ge::core::Rng rng = ge::core::make_rng(7);
    int met = 0;
    for (int i = 0; i < 400; ++i) {
      const double from[3] = {ge::core::range(rng, 0, 640), ge::core::range(rng, -400, 1000),
                              ge::core::range(rng, 0, 160)};
      double dir[3] = {ge::core::range(rng, -1, 1), ge::core::range(rng, -1, 1),
                       ge::core::range(rng, -1, 1)};
      if (i % 4 == 0) dir[0] = dir[1] = 0, dir[2] = 1;
      const double len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
      for (double& v : dir) v /= len;
      const double step = 8, reach = 1024;
      bool stops = false, sky = false;
      for (int k = 1; k <= int(reach / step) && !stops; ++k) {
        const float p[3] = {float(from[0] + dir[0] * step * k), float(from[1] + dir[1] * step * k),
                            float(from[2] + dir[2] * step * k)};
        const br::Cell c = br::leaf_cell(m, m.leaves[br::leaf_at(m, p)]);
        sky = c == br::Cell::sky;
        stops = sky || c == br::Cell::solid;
      }
      const br::Cell got = br::march(m, from, dir, reach, step);
      CHECK((got != br::Cell::empty) == stops);
      if (sky) CHECK(got == br::Cell::sky);
      met += stops ? 1 : 0;
    }
    CHECK(met > 40);
  }
}

TEST(a_clear_line_stays_in_the_hall_and_a_wall_or_ceiling_blocks_it) {
  // The halls' middle is open: a line across it is clear, one up through the ceiling and on out of
  // the map is not, nor is one from the middle to the rock beyond the box's far corner.
  for (br::Family f : {br::Family::v29, br::Family::v38}) {
    const br::Map m = fixture(f);
    const double hall[3] = {256, 192, 32}, across[3] = {288, 200, 40}, up[3] = {256, 192, 4096};
    CHECK(br::line_clear(m, hall, across));
    CHECK(br::line_clear(m, across, hall));
    CHECK(!br::line_clear(m, hall, up));
    CHECK(!br::line_clear(m, up, hall));
  }
  CHECK(br::line_clear(br::Map{}, std::array<double, 3>{0, 0, 0}.data(),
                       std::array<double, 3>{1, 1, 1}.data()));
}

TEST(cell_at_reads_a_points_liquid_in_either_family) {
  // A hall's leaf in each family filled with lava by its own code (29: -5; 38: the lava bit): a
  // point in it reads lava either way, as a body burning or a player wading asks.
  for (const br::Family family : {br::Family::v29, br::Family::v38}) {
    br::Map m = fixture(family);
    bool found = false;
    for (uint32_t i = 1; i < m.leaves.size() && !found; ++i) {
      const br::Leaf& l = m.leaves[i];
      const float c[3] = {(l.mins[0] + l.maxs[0]) / 2, (l.mins[1] + l.maxs[1]) / 2,
                          (l.mins[2] + l.maxs[2]) / 2};
      if (br::leaf_cell(m, l) != br::Cell::empty || br::leaf_at(m, c) != i) continue;
      found = true;
      CHECK(br::cell_at(m, c) == br::Cell::empty);
      m.leaves[i].contents = family == br::Family::v38 ? 0x8 : -5;
      CHECK(br::cell_at(m, c) == br::Cell::lava);
      m.leaves[i].contents = family == br::Family::v38 ? 0x10 : -4;
      CHECK(br::cell_at(m, c) == br::Cell::slime);
    }
    CHECK(found);
  }
}

TEST(a_46_maps_liquid_is_read_off_its_brushes) {
  // A 46 map's leaves keep no contents: a lava brush put round a point of an open leaf makes the
  // point read lava (a point beside the brush still empty), and that brush is the map's one
  // liquid body.
  br::Map m = fixture(br::Family::v46);
  bool found = false;
  for (uint32_t i = 1; i < m.leaves.size() && !found; ++i) {
    const br::Leaf l = m.leaves[i];
    const float c[3] = {(l.mins[0] + l.maxs[0]) / 2, (l.mins[1] + l.maxs[1]) / 2,
                        (l.mins[2] + l.maxs[2]) / 2};
    if (l.solid || br::leaf_at(m, c) != i || l.maxs[0] - l.mins[0] < 40) continue;
    found = true;
    CHECK(br::cell_at(m, c) == br::Cell::empty);
    br::Brush lava{uint32_t(m.brush_sides.size()), 6, 0x8};
    for (int ax = 0; ax < 3; ++ax) {
      for (const float sign : {1.0f, -1.0f}) {
        br::Plane p;
        p.n[ax] = sign;
        p.d = sign * c[ax] + 8;  // 8 units out from the point on each side
        m.brush_sides.push_back(br::BrushSide{uint32_t(m.planes.size())});
        m.planes.push_back(p);
      }
    }
    const auto first = uint32_t(m.leaf_brushes.size());
    for (uint32_t k = l.first_brush; k < l.first_brush + l.brushes; ++k)
      m.leaf_brushes.push_back(m.leaf_brushes[k]);
    m.leaf_brushes.push_back(uint32_t(m.brushes.size()));
    m.brushes.push_back(lava);
    m.leaves[i].first_brush = first;
    m.leaves[i].brushes = l.brushes + 1;
    CHECK(br::cell_at(m, c) == br::Cell::lava);
    const float beside[3] = {c[0] + 12, c[1], c[2]};
    if (br::leaf_at(m, beside) == i) CHECK(br::cell_at(m, beside) == br::Cell::empty);
  }
  CHECK(found);
  // The added brush is the one body, its box the brush's own.
  const std::vector<br::LiquidBody> bodies = br::liquid_bodies(m);
  CHECK(bodies.size() == 1);
  if (bodies.size() == 1) {
    CHECK(bodies[0].kind == br::Cell::lava && bodies[0].leaves == 1);
    CHECK(std::fabs(bodies[0].depth() - 16) < 1e-3 && std::fabs(bodies[0].narrowest() - 16) < 1e-3);
  }
}
