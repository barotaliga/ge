// games/shooters_edge/games/q3/client/q3_worn_effects.hpp and client/effects/speck_size.hpp:
// another game's specks in Quake III Arena's classic picture: each a dot facing the eye where it
// flies, in its colour, Quake II's fainter the older it is, no more than a frame has room for; and
// a far speck thrown larger than a near one, a puff of smoke kept as it is.
//
// ge:summary Tests for worn weapons' specks as the classic picture's meshes and their size by depth
// ge:keywords test q3 q3-worn-effects specks add_q3_specks size_classic_specks
// ge:skill render shooter testing
#include <cmath>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/effects/speck_size.hpp"
#include "shooters_edge/games/q3/client/q3_worn_effects.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gr = ge::render;

gr::Particle speck(float x, float y, float z) {  // map units
  gr::Particle q{};
  constexpr auto kUnit = float(ge::bsp::kUnitM);
  q.p[0] = x * kUnit, q.p[1] = z * kUnit, q.p[2] = y * kUnit;
  q.life = 1;
  q.size = 2 * kUnit;
  q.opacity = 1;
  q.kelvin = -1;
  q.tint[0] = 1, q.tint[1] = 0, q.tint[2] = 0;
  return q;
}

TEST(a_speck_is_a_dot_facing_the_eye_where_it_flies) {
  ge::classic::app::Q3MeshList list;
  const ge::bsp::app::SceneEye eye;  // along x, its left y, its up z
  const std::vector<gr::Particle> specks = {speck(100, 20, 30)};
  cl::add_q3_specks(list, eye, specks, 7, false);
  const auto meshes = list.placed();
  CHECK(meshes.size() == size_t{1});
  CHECK(meshes[0].material == 7u);
  CHECK(meshes[0].vertices.size() == size_t{4});
  CHECK(meshes[0].indices.size() == size_t{6});
  const ge::bsp::app::SceneVertex& corner = meshes[0].vertices[0];
  CHECK(std::abs(corner.pos[0] - 100) < 0.01f);
  CHECK(std::abs(corner.pos[1] - 21) < 0.01f);  // half its size to the eye's left
  CHECK(std::abs(corner.pos[2] - 31) < 0.01f);  // and up
  CHECK(int(corner.rgba[0]) == 255);
  CHECK(int(corner.rgba[1]) == 0);
  CHECK(int(corner.rgba[3]) == 255);
}

TEST(quake_twos_specks_fade_with_their_age) {
  std::vector<gr::Particle> specks = {speck(100, 0, 0)};
  specks[0].age = 0.75f;
  for (const bool fades : {false, true}) {
    ge::classic::app::Q3MeshList list;
    cl::add_q3_specks(list, {}, specks, 1, fades);
    CHECK(int(list.placed()[0].vertices[2].rgba[3]) == (fades ? 64 : 255));
  }
}

TEST(a_frame_takes_no_more_specks_than_it_has_room_for) {
  ge::classic::app::Q3MeshList list;
  cl::add_q3_specks(list, {}, std::vector<gr::Particle>(cl::kQ3SpeckMost + 9, speck(9, 0, 0)), 1,
                    false);
  CHECK(list.placed()[0].vertices.size() == cl::kQ3SpeckMost * 4);
  ge::classic::app::Q3MeshList none;
  cl::add_q3_specks(none, {}, {}, 1, false);
  CHECK(none.size() == size_t{0});
}

TEST(a_far_speck_is_drawn_larger_and_a_puff_keeps_its_size) {
  std::vector<gr::Particle> specks = {speck(10, 0, 0), speck(1000, 0, 0), speck(1000, 0, 0)};
  specks[2].grow = 1;
  const float thrown = specks[2].size;
  for (const bool quake : {true, false}) {
    std::vector<gr::Particle> seen = specks;
    cl::size_classic_specks(seen, {.forward = {1, 0, 0}, .quake = quake});
    CHECK(seen[1].size > 4 * seen[0].size);
    CHECK(seen[2].size == thrown);
  }
}

}  // namespace
