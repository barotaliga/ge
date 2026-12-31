// engine/render/relight: a guest behind a pillar gives the floor at the pillar's other foot no more
// than the open floor farther out in the same shadow, wherever the lattice falls on the pillar, and
// the soft edge of that shadow is smooth.
//
// ge:summary Tests that a moving light behind a pillar does not shine at its foot on this side
// ge:keywords test render relight pillar foot light-leak soft-edge blotches penumbra guest-lamp
// ge:skill render testing
#include <algorithm>
#include <array>
#include <string>

#include "check.hpp"
#include "relight_wall.hpp"

namespace {

using Vec = std::array<float, 3>;

void quad(ge::bake::Scene& s, const Vec& p, const Vec& a, const Vec& c) {
  const auto at = static_cast<uint32_t>(s.positions.size() / 3);
  const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  for (const auto& w : shares)
    for (size_t k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
  s.tri_material.insert(s.tri_material.end(), 2, 0);
  s.tri_chart.insert(s.tri_chart.end(), 2, ge::bake::kNoChart);
}

constexpr float kHalf = 0.8f;  // of the pillar

// A room 12 m square and 3 m high, dark, with a pillar from floor to ceiling, its middle at x. The
// floor is cut round it, as a map's builder cuts it: the first face lies on its +x side.
ge::bake::Scene pillar_room(float x) {
  ge::bake::Scene s;
  s.materials.push_back({{0.5f, 0.5f, 0.5f}, {0, 0, 0}, false});
  const float lo = x - kHalf, hi = x + kHalf;
  quad(s, {hi, 0, -6}, {0, 0, 12}, {6 - hi, 0, 0});
  quad(s, {-6, 0, -6}, {0, 0, 12}, {lo + 6, 0, 0});
  quad(s, {lo, 0, -6}, {0, 0, 6 - kHalf}, {2 * kHalf, 0, 0});
  quad(s, {lo, 0, kHalf}, {0, 0, 6 - kHalf}, {2 * kHalf, 0, 0});
  quad(s, {-6, 3, -6}, {12, 0, 0}, {0, 0, 12});
  quad(s, {-6, 0, -6}, {0, 3, 0}, {0, 0, 12});
  quad(s, {6, 0, -6}, {0, 0, 12}, {0, 3, 0});
  quad(s, {-6, 0, -6}, {12, 0, 0}, {0, 3, 0});
  quad(s, {-6, 0, 6}, {0, 3, 0}, {12, 0, 0});
  quad(s, {lo, 0, -kHalf}, {0, 0, 2 * kHalf}, {0, 3, 0});
  quad(s, {hi, 0, -kHalf}, {0, 3, 0}, {0, 0, 2 * kHalf});
  quad(s, {lo, 0, -kHalf}, {0, 3, 0}, {2 * kHalf, 0, 0});
  quad(s, {lo, 0, kHalf}, {2 * kHalf, 0, 0}, {0, 3, 0});
  return s;
}

// A blast `off` m from the pillar's far side, at z.
ge::bake::Light blast(float x, double off, double z) {
  ge::bake::Light l;
  l.pos[0] = double{x - kHalf} - off, l.pos[1] = 0.6, l.pos[2] = z;
  for (double& c : l.colour) c = 10;
  l.radius = 0.35;
  l.core = 0.3;
  l.reach = 8;
  return l;
}

}  // namespace

TEST(a_light_behind_a_pillar_does_not_shine_at_its_foot) {
  auto d = ge::test::test_device();
  if (!d) return;
  for (const float x : {0.0f, 0.3f, 0.7f}) {
    ge::test::WallRoom w;
    CHECK(ge::test::make_wall_room(*d, w, pillar_room(x)));
    std::string all;
    double light[3] = {0, 0, 0};
    const float off[3] = {0.02f, 0.1f, 1.2f};
    for (size_t k = 0; k < 3; k++) {
      const auto at = ge::test::wall_at(*d, w, 0, {x + kHalf + off[k], 0, 0.1f});
      light[k] = ge::test::wall_light(*d, w, at, {blast(x, 0.2, 0)}, false, 6);
      all += " " + std::to_string(off[k]) + ": " + std::to_string(light[k]);
    }
    CHECK_MSG(std::max(light[0], light[1]) < light[2] * 1.2,
              "pillar at " + std::to_string(x) + ", out from its foot" + all);
  }
  CHECK(d->errors.load() == 0u);
}

// Beside a low blast at the pillar's corner the floor lies in a wide soft edge. Going away from
// both it only grows darker: a rise is a blotch.
TEST(a_moving_lights_soft_edge_has_no_blotches) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::test::WallRoom w;
  CHECK(ge::test::make_wall_room(*d, w, pillar_room(0)));
  auto low = blast(0, 0.2, 0.5);
  low.pos[1] = 0.25;
  std::string all;
  double least = 1e9, rise = 0;
  for (int k = 0; k < 8; k++) {
    const float z = kHalf + 0.05f + 0.12f * static_cast<float>(k);
    const auto at = ge::test::wall_at(*d, w, 0, {0.32f - kHalf, 0, z});
    const double e =
        ge::test::wall_light(*d, w, at, {low}, false, k == 0 ? 24 : 2);  // its bounce settled
    least = std::min(least, e);
    rise = std::max(rise, e / least);
    all += " " + std::to_string(e);
  }
  CHECK_MSG(rise < 1.1, "away from the pillar" + all);
  CHECK(d->errors.load() == 0u);
}
