// kits/brush/app/figure_cells.hpp: every point whose shadow's search could meet a figure (within
// the search's reach of a figure's cone, between it and the light's reach) lies in the box, in a
// cell that names the light; few cells name any; a view past the shadows leaves them out; which
// pools a light reaches; a caster behind a wall left out.
//
// ge:summary Tests for the cells a figure's shadow can fall in: none missed, few marked
// ge:keywords test brush figure cells mask caster-cone mark_figure_cells reaches_pool
// ge:skill brush testing
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

#include "brush/app/figure_cells.hpp"
#include "check.hpp"
#include "core/prng.hpp"

namespace {

namespace ba = ge::brush::app;

using Words = std::array<uint32_t, ba::kFigureCellWords>;
using Point = std::array<float, 3>;

// The mask at a point, as the shader reads it.
uint32_t mask_at(const ba::FigureCells& c, const Words& words, const Point& p) {
  constexpr std::array<uint32_t, 3> dims = {ba::kFigureCellsX, ba::kFigureCellsY,
                                            ba::kFigureCellsZ};
  std::array<uint32_t, 3> at{};
  for (size_t k = 0; k < 3; ++k) {
    const float x = (p[k] - c.corner[k]) * c.per_m[k];
    if (x < 0 || x >= float(dims[k])) return 0;
    at[k] = uint32_t(x);
  }
  const uint32_t i = at[0] + dims[0] * (at[1] + dims[1] * at[2]);
  return words[i / 2] >> (16 * (i & 1)) & 0xffffu;
}

Point somewhere(ge::core::Rng& rng, float half) {
  Point p{};
  for (float& x : p) x = float((ge::core::next(rng) * 2 - 1) * half);
  return p;
}

// Whether the shader's search at `p` could meet one of `l`'s casters.
bool could_meet(const ba::FigureLight& l, const Point& p) {
  const double q[3] = {double(p[0]) - l.at[0], double(p[1]) - l.at[1], double(p[2]) - l.at[2]};
  const double d = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
  if (d >= l.reach) return false;
  for (const ba::CasterWay& w : l.casters) {
    if (d <= w.nearest) continue;
    if (w.half > 3) return true;
    const double along = (q[0] * w.axis[0] + q[1] * w.axis[1] + q[2] * w.axis[2]) / d;
    if (std::acos(std::fmin(along, 1.0)) <= w.half + ba::search_reach(l.source, d)) return true;
  }
  return false;
}

struct Room {
  std::vector<std::vector<ba::CasterWay>> ways;
  std::vector<ba::FigureLight> lights;
};
Room room_of(ge::core::Rng& rng, size_t lights) {
  Room r;
  r.ways.resize(lights);
  std::vector<ba::CasterBox> boxes(size_t(1 + 6 * ge::core::next(rng)));
  for (ba::CasterBox& b : boxes) {
    const Point mid = somewhere(rng, 10);
    for (size_t k = 0; k < 3; ++k) b.lo[k] = mid[k] - 0.5f, b.hi[k] = mid[k] + 0.5f;
  }
  for (size_t i = 0; i < lights; ++i) {
    ba::FigureLight l;
    l.at = somewhere(rng, 10);
    l.reach = float(3 + 12 * ge::core::next(rng));
    l.source = i % 3 == 0 ? 0.5f : 0.04f;
    ba::GpuLight g{};
    for (size_t k = 0; k < 3; ++k) g.pos[k] = l.at[k];
    g.pos[3] = l.reach;
    ba::caster_ways(g, boxes, &r.ways[i]);
    l.casters = r.ways[i];
    r.lights.push_back(l);
  }
  return r;
}

}  // namespace

TEST(every_point_a_figure_could_hide_is_in_a_cell_that_names_its_light) {
  ge::core::Rng rng = ge::core::make_rng(7);
  Words words;
  size_t met = 0, missed = 0, marked = 0;
  for (size_t round = 0; round < 40; ++round) {
    const Room r = room_of(rng, 1 + round % 16);
    const ba::FigureCells cells = ba::mark_figure_cells(r.lights, {}, words);
    for (const uint32_t w : words) marked += size_t(std::popcount(w));
    for (int n = 0; n < 3000; ++n) {
      const Point p = somewhere(rng, 14);
      const uint32_t mask = mask_at(cells, words, p);
      for (size_t i = 0; i < r.lights.size(); ++i) {
        if (!could_meet(r.lights[i], p)) continue;
        ++met;
        missed += (mask >> i & 1u) == 0;
      }
    }
  }
  CHECK(missed == size_t(0));
  CHECK_MSG(met > 1000, "the fixture's figures hide something of its points");
  CHECK_MSG(marked < size_t{40} * 8 * ba::kFigureCells / 8, "few cells name each light");
}

TEST(a_view_that_looks_away_leaves_the_shadows_out) {
  ge::core::Rng rng = ge::core::make_rng(3);
  Words words;
  const Room r = room_of(rng, 4);
  const float ahead[5][4] = {{0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}};
  const double before[3] = {0, 0, -40}, past[3] = {0, 0, 40};
  const auto marks = [&](const double* eye) {
    ba::mark_figure_cells(r.lights, {ahead, eye}, words);
    size_t n = 0;
    for (const uint32_t w : words) n += size_t(std::popcount(w));
    return n;
  };
  CHECK(marks(before) > 0);
  CHECK(marks(past) == size_t(0));
}

TEST(a_light_inside_a_figure_marks_all_it_reaches_and_one_with_none_nothing) {
  Words words;
  ba::FigureLight on;
  on.at = {1, 2, 3};
  on.reach = 5;
  CHECK(mask_at(ba::mark_figure_cells({&on, 1}, {}, words), words, {1, 2, 3}) == 0u);
  const ba::CasterWay round{{0, 0, 0}, 4, 0};
  on.casters = {&round, 1};
  const ba::FigureCells cells = ba::mark_figure_cells({&on, 1}, {}, words);
  CHECK(mask_at(cells, words, {1, 2, 3}) == 1u);
  CHECK(mask_at(cells, words, {1, 2, 7.9f}) == 1u);
  CHECK(mask_at(cells, words, {-3.9f, 2, 3}) == 1u);
  CHECK(mask_at(cells, words, {1, 2, 9}) == 0u);
}

TEST(a_light_casts_no_shadow_of_what_a_wall_hides_from_it) {
  namespace br = ge::brush;
  // Two rooms, x under and over 0 (file units), neither seeing the other.
  br::Map m;
  m.family = br::Family::v38;
  m.planes = {br::Plane{{1, 0, 0}, 0, 0}};
  m.nodes = {br::Node{0, {-2, -3}}};
  m.models.resize(1);
  br::Leaf solid, right, left;
  solid.solid = true;
  right.cluster = 0;
  left.cluster = 1;
  m.leaves = {solid, right, left};
  m.clusters = 2;
  m.row_bytes = 1;
  m.pvs = {0x01, 0x02};
  std::vector<ba::CasterBox> boxes(3);
  const float from[3] = {2, -3, -0.5f}, to[3] = {3, -2, 0.5f};  // right, left, in the doorway
  for (size_t i = 0; i < boxes.size(); ++i) {
    boxes[i].first = uint32_t(i);
    for (size_t k = 0; k < 3; ++k) boxes[i].lo[k] = 0, boxes[i].hi[k] = 1;
    boxes[i].lo[0] = from[i], boxes[i].hi[0] = to[i];
  }
  const float at_right[3] = {5, 0, 0}, at_left[3] = {-5, 0, 0};
  const auto seen_from = [&](const float at[3]) {
    std::vector<ba::CasterBox> out;
    ba::CasterRooms(m, boxes).boxes_seen(at, boxes, &out);
    uint32_t bits = 0;
    for (const ba::CasterBox& b : out) bits |= 1u << b.first;
    return bits;
  };
  CHECK(seen_from(at_right) == 0b101u);
  CHECK(seen_from(at_left) == 0b110u);
  m.leaves[2].contents = 32;  // the left room full of water: its light bends out of it
  CHECK(seen_from(at_right) == 0b111u);
  CHECK(seen_from(at_left) == 0b111u);
  m.leaves[2].contents = 0;
  m.pvs.clear();
  CHECK(seen_from(at_right) == 0b111u);  // no visibility hides nothing
}

TEST(a_light_reaches_a_pool_by_its_plan_and_its_level) {
  ba::FigureLight l;
  l.at = {0, 5, 0};
  l.reach = 4;
  const float plan[4] = {2, -1, 6, 1};
  CHECK(!ba::reaches_pool(l, plan, 1));  // 4 over it and 2 beside it
  CHECK(ba::reaches_pool(l, plan, 2));   // 3 over
  CHECK(ba::reaches_pool(l, plan, 9));   // beside its water
  const float far[4] = {5, -1, 6, 1};
  CHECK(!ba::reaches_pool(l, far, 9));
}

TEST(every_way_a_search_could_meet_a_figure_along_says_how_near_it_is) {
  ge::core::Rng rng = ge::core::make_rng(11);
  std::array<uint32_t, ba::kWayWords> ways;
  size_t met = 0, missed = 0, asked = 0;
  for (int round = 0; round < 60; ++round) {
    const Room r = room_of(rng, 1);
    const ba::FigureLight& l = r.lights[0];
    ba::mark_figure_ways(l, {}, ways);
    for (int n = 0; n < 4000; ++n) {
      const Point off = somewhere(rng, l.reach);
      const double d = std::sqrt(double(off[0]) * off[0] + off[1] * off[1] + off[2] * off[2]);
      if (d >= l.reach || d < 1e-3) continue;
      // The texel a way reads, as bsp.wgsl's cube_uv picks it.
      size_t m = 0;
      for (size_t k = 1; k < 3; ++k)
        if (std::fabs(off[k]) > std::fabs(off[m])) m = k;
      const double most = std::fabs(off[m]);
      const double u = off[(m + 1) % 3] / most, v = off[(m + 2) % 3] / most;
      const auto side = [](double t) {
        return std::min(uint32_t(t * ba::kWaySide), ba::kWaySide - 1);
      };
      const uint32_t face = uint32_t(2 * m) + (off[m] < 0 ? 1 : 0);
      const uint32_t at =
          (face * ba::kWaySide + side(0.5 - 0.5 * v)) * ba::kWaySide + side(0.5 + 0.5 * u);
      const uint32_t nearest = ways[at / 2] >> (16 * (at & 1)) & 0xffffu;
      const bool yes = nearest != ba::kNoCaster && d / l.reach * 65534 >= nearest;
      asked += yes;
      if (!could_meet(l, {l.at[0] + off[0], l.at[1] + off[1], l.at[2] + off[2]})) continue;
      ++met;
      missed += !yes;
    }
  }
  CHECK(missed == size_t(0));
  CHECK_MSG(met > 1000, "the fixture's figures hide something of its points");
  CHECK_MSG(asked < 4 * met, "few ways are asked that no search could meet a figure along");
}
