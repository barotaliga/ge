// The thin strips along a classic gun's sharp edges, seen while it is clear glass
// (games/shooters_edge/client/held/glass_edges.hpp).
//
// ge:summary A classic gun's edge strips: which edges, how they lie, hidden as hands, the budget
// ge:keywords glass_edges glass_edges_as_hands ends_in_glass_edge bevel crease edge-strips cloak
// ge:skill shooter held-weapons
#include "shooters_edge/client/held/glass_edges.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooter/vec.hpp"

namespace cl = shooters_edge::client;
namespace vm = ge::viewmodel;

namespace {

bool near(double a, double b, double by = 1e-3) { return std::abs(a - b) < by; }

// Two sides that meet along +z at the origin, the second one falling away by `drop` for each 1
// across; each has its own corners on the edge, as a file splits them by smooth group.
vm::HeldModel roof(float drop) {
  vm::HeldModel m;
  vm::HeldFrame f;
  f.positions = {0, 0, 0, 0, 0, 1, -1, 0, 0, 0, 0, 0, 0, 0, 1, 1, -drop, 0};
  f.normals = {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0};
  m.frames.push_back(f);
  m.indices = {0, 2, 1, 3, 4, 5};
  m.uv.assign(12, 0.5f);
  return m;
}

}  // namespace

TEST(a_sharp_edge_gets_a_rounded_strip_over_it_and_a_shallow_one_none) {
  vm::HeldModel shallow = roof(0.2f), sharp = roof(1);
  cl::glass_edges(shallow);
  cl::glass_edges(sharp);
  CHECK(shallow.vertex_count() == 6 && shallow.indices.size() == 6);
  CHECK(sharp.vertex_count() == 12 && sharp.indices.size() == 18 && sharp.uv.size() == 24);
  if (sharp.vertex_count() != 12) return;
  // The ridge looks out between the two sides and lies just over the edge; all wound outward.
  const auto& p = sharp.frames[0].positions;
  const auto& n = sharp.frames[0].normals;
  constexpr size_t kRidge = 24;  // the ninth corner
  CHECK(near(n[kRidge], 0.38268, 1e-3) && near(n[kRidge + 1], 0.92388, 1e-3));
  CHECK(p[kRidge + 1] > 0 && p[kRidge + 1] < 0.001f);
  for (size_t t = 6; t < sharp.indices.size(); t += 3) {
    ge::shooter::Vec3f c[3];
    for (size_t k = 0; k < 3; ++k) {
      const size_t v = size_t(sharp.indices[t + k]) * 3;
      c[k] = {p[v], p[v + 1], p[v + 2]};
    }
    CHECK(ge::shooter::cross(c[1] - c[0], c[2] - c[0]).y > 0);
  }
}

TEST(a_gun_drawn_solid_too_hides_its_strips_as_hands) {
  std::vector<vm::HeldModel> set{roof(1), roof(0.2f), {}, roof(1)};
  set[3].hand = {0, 1};  // one with hands of its own
  cl::glass_edges_as_hands(set);
  CHECK(cl::ends_in_glass_edge(set[0]) && set[0].vertex_count() == 12);
  CHECK(set[0].hand == std::vector<uint8_t>({0, 0, 1, 1, 1, 1}));
  CHECK(!cl::ends_in_glass_edge(set[1]) && set[1].hand.empty());  // no edge sharp enough
  CHECK(set[2].frames.empty());
  CHECK(!cl::ends_in_glass_edge(set[3]) && set[3].vertex_count() == 6);
  // The gun itself is as it was read.
  const vm::HeldModel plain = roof(1);
  CHECK(std::equal(plain.indices.begin(), plain.indices.end(), set[0].indices.begin()));
  CHECK(std::equal(plain.frames[0].positions.begin(), plain.frames[0].positions.end(),
                   set[0].frames[0].positions.begin()));
}

TEST(a_set_that_would_weigh_too_much_keeps_its_guns_as_they_are) {
  std::vector<vm::HeldModel> set{roof(1), roof(1)};
  cl::glass_edges_as_hands(set, (12 + 6) * shooters_edge::view::kPoseVertexBytes);
  CHECK(set[0].vertex_count() == 12 && set[1].vertex_count() == 6);
}

TEST(the_edges_are_lit_only_once_all_of_the_gun_is_glass) {
  CHECK(cl::glass_edge_light(0, 0) == 0 && cl::glass_edge_light(0.85f, 0) == 0);
  CHECK(cl::glass_edge_light(1, 0) == cl::kGlassEdgeLight);
  CHECK(cl::glass_edge_light(1, 1) == 0 && cl::glass_edge_light(1, 0.5f) < cl::kGlassEdgeLight);
}
