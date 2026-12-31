// games/shooters_edge/client/figures/fallen_meshes.hpp: a body as meshes of a frame's list. Every
// surface of its figure in its own material where the body lies, kept while it lies still and lit
// again when the light changes; torn, its cut triangles and what is inside besides; the viewer's
// own left out of his own view; and none past the room there is.
//
// ge:summary Tests of the dead drawn as meshes: surfaces, torn pieces, own body, light, room
// ge:keywords test ragdoll fallen fallen-meshes placed-mesh stump torn own-body mesh-room
// ge:skill render shooter testing
#include "shooters_edge/client/figures/fallen_meshes.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "check.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace cl = shooters_edge::client;
namespace ba = ge::bsp::app;
using ge::core::Vec3;

namespace {

constexpr float kUnit = float(ge::bsp::kUnitM);

// The man lying on a floor under a plain light, in two surfaces: the first half of his triangles in
// material 3, the rest in material 4.
struct Scene {
  ge::bsp::Map map;
  ba::MaterialLook look;
  cl::ThingsFrame frame;
  ge::gen3::FrameEyes eyes;
  ge::test::Floor floor;
  cl::FallenWorld world;
  cl::FallenBodies bodies;
  cl::FallenLookMeshes man;
  cl::FallenMeshes drawer;
  ge::gen3::MeshList list;
  ba::MeshRoom most;
  double t = 0;
  int32_t own = -1;
  bool own_shown = false;
  float ambient = -1;
  std::vector<uint8_t> left_out;
  std::vector<cl::FallenOver> over;

  explicit Scene(const cl::FallenMeshRules& rules = {}) : drawer(rules) {
    frame.map = &map;
    frame.look = &look;
    world.hull = &floor.hull;
    const cl::Makeup& m = *ge::test::man().makeup;
    const auto verts = uint32_t(ge::test::man().mesh.verts);
    const auto half = uint32_t(m.tris.size() / 6 * 3), all = uint32_t(m.tris.size());
    man.surfaces = {{3, 0, verts, 0, half}, {4, 0, verts, half, all - half}};
    man.surface_of.assign(all / 3, 1);
    std::fill_n(man.surface_of.begin(), half / 3, 0);
    for (uint32_t v = 0; v < verts; ++v) man.st.insert(man.st.end(), {float(v), 0.5f});
    most = cl::FallenMeshes::room({2, verts * 2, all});
  }
  int32_t drop(const Vec3& at) { return ge::test::drop_man(bodies, world, at, t); }
  void step(double seconds) {
    const double eye[3] = {0, 1, 0};
    for (const double end = t + seconds; t < end;) {
      t += 1.0 / 60;
      cl::begin_fallen(bodies, t);
      cl::step_fallen(bodies, world, eye, t);
    }
  }
  std::span<const ba::PlacedMesh> draw() {
    list.clear();
    drawer.draw({frame, bodies, list, most, eyes, own, own_shown, ambient},
                [&](const cl::Fallen&) { return cl::FallenDress{&man, left_out, over}; });
    return list.placed();
  }
};

size_t indices_of(std::span<const ba::PlacedMesh> meshes) {
  size_t n = 0;
  for (const ba::PlacedMesh& m : meshes) n += m.indices.size();
  return n;
}

}  // namespace

TEST(a_whole_body_is_its_figures_surfaces_where_it_lies) {
  Scene s;
  CHECK(s.drop({10, 0.01, -4}) == 0);
  s.step(0.5);
  const std::span<const ba::PlacedMesh> drawn = s.draw();
  CHECK(drawn.size() == 2 && s.drawer.drawn().size() == 1);
  CHECK(drawn[0].material == 3 && drawn[1].material == 4);
  const cl::FallenMeshes::Drawn& d = s.drawer.drawn()[0];
  CHECK(d.first == 0 && d.count == 2 && d.entity == 4);  // the game's number is one under a body's
  CHECK(d.serial == s.bodies.bodies[0].serial);
  CHECK(indices_of(drawn) == ge::test::man().makeup->tris.size());
  // In the map's units and axes: x, then the world's z, then up.
  for (const ba::SceneVertex& v : drawn[0].vertices) {
    CHECK(std::fabs(v.pos[0] * kUnit - 10) < 2.5f && std::fabs(v.pos[1] * kUnit + 4) < 2.5f);
    CHECK(v.pos[2] * kUnit > -0.2f && v.pos[2] * kUnit < 2.2f);
  }
  CHECK(drawn[0].vertices[7].st[0] == 7 && drawn[0].vertices[7].st[1] == 0.5f);
}

TEST(a_body_is_lit_again_when_the_light_on_it_changes) {
  Scene s;
  s.drop({0, 0.01, 0});
  s.step(0.1);
  const auto brightest = [&] {
    int most = 0;
    for (const ba::SceneVertex& v : s.draw()[0].vertices) most = std::max(most, int(v.rgba[0]));
    return most;
  };
  const int before = brightest();
  CHECK(brightest() == before);
  const ba::MovingLight lamp{.origin = {0, 0, 60}, .radius = 400, .colour = {1, 1, 1}};
  s.list.lights = {&lamp, 1};
  CHECK_MSG(brightest() > before, std::to_string(before) + " and not brighter by a lamp");
  // The light goes with the mesh, for a skin with bumps of its own.
  const ba::PlacedMesh& skin = s.draw()[0];
  CHECK(skin.lit && skin.light.directed[0] > 0);
  s.list.lights = {};
  CHECK(brightest() == before);
}

TEST(a_torn_body_is_its_surfaces_its_cut_triangles_and_what_is_inside) {
  Scene s;
  ba::MaterialScene scene;
  const ge::bsp::MaterialBook book;
  const ba::PictureSource none = [](std::string_view, ge::assets::Image*) { return false; };
  cl::ThingsRead read;
  read.scene = &scene;
  read.book = &book;
  read.pictures = &none;
  s.drawer.read(read);
  const auto flesh = uint32_t(scene.materials.size() - 1);
  s.drop({0, 0.01, 0});
  s.step(0.1);
  const size_t whole = s.draw().size();
  cl::burst_fallen(s.bodies, s.world, 0, s.t);
  s.step(0.2);
  const std::span<const ba::PlacedMesh> torn = s.draw();
  CHECK(whole == 2 && torn.size() > whole);
  CHECK(torn[0].material == 3 && torn[1].material == 4);  // his own surfaces are still the first
  CHECK(torn.back().material == flesh && !torn.back().indices.empty());
  for (const ba::PlacedMesh& m : torn)
    for (const uint32_t i : m.indices) CHECK(i < m.vertices.size());
}

TEST(the_viewers_own_body_is_seen_through_a_mirror_alone_unless_asked_for) {
  Scene s;
  s.drop({0, 0.01, 0});
  s.step(0.1);
  s.own = 4;
  CHECK(s.draw().empty() && s.drawer.drawn().empty());
  const ba::SceneEye mirror{};
  s.eyes.through = &mirror;
  CHECK(s.draw().size() == 2 && s.list.placed()[0].shown == 2);
  s.own_shown = true;
  s.eyes.through = nullptr;
  CHECK(s.draw().size() == 2 && s.list.placed()[0].shown == 0);
}

TEST(a_body_past_the_room_there_is_waits) {
  Scene s;
  s.drop({0, 0.01, 0});
  s.drop({4, 0.01, 0});
  s.step(0.1);
  CHECK(s.draw().size() == 4 && s.drawer.drawn().size() == 2);
  s.most.meshes = 3;
  CHECK(s.draw().size() == 2 && s.drawer.drawn().size() == 1);
}

TEST(a_surface_he_fell_without_is_left_out_whole_and_torn) {
  Scene s;
  s.drop({0, 0.01, 0});
  s.step(0.1);
  CHECK(s.draw().size() == 2);
  s.left_out = {0, 1};
  CHECK(s.draw().size() == 1 && s.list.placed()[0].material == 3);
  cl::burst_fallen(s.bodies, s.world, 0, s.t);
  s.step(0.1);
  CHECK(!s.draw().empty());
  for (const ba::PlacedMesh& m : s.list.placed()) CHECK(m.material == 3);
}

TEST(what_plays_over_him_is_his_meshes_again_in_one_colour_while_there_is_room) {
  Scene s;
  s.drop({0, 0.01, 0});
  s.step(0.1);
  s.list.casts = true;
  s.over = {{.material = 9, .colour = {10, 20, 30, 40}, .rise = {1, 0, 0}}};
  s.most = cl::FallenMeshes::room({2, s.man.surfaces[0].vertices * 2, 100000}, {}, 1);
  const std::span<const ba::PlacedMesh> drawn = s.draw();
  CHECK(drawn.size() == 4 && s.drawer.drawn()[0].count == 2);
  CHECK(drawn[0].cast == 1 && drawn[1].cast == 1 && drawn[2].cast == 0);
  CHECK(drawn[2].material == 9 && drawn[2].rise[0] == 1);
  CHECK(drawn[2].vertices.size() == drawn[0].vertices.size());
  CHECK(drawn[2].vertices[5].rgba[2] == 30 && drawn[2].vertices[5].rgba[3] == 40);
  CHECK(drawn[2].vertices[5].pos[0] == drawn[0].vertices[5].pos[0]);
  s.most.meshes = 3;
  CHECK(s.draw().size() == 2);
  s.over.clear();  // and he is as he was lit
  CHECK(s.draw()[0].vertices[5].rgba[3] == 255);
}

TEST(a_games_rules_set_the_light_all_round_and_how_much_is_added) {
  const auto level = [](const cl::FallenMeshRules& rules, float ambient) {
    Scene s(rules);
    s.ambient = ambient;
    s.drop({0, 0.01, 0});
    s.step(0.1);
    int least = 255;
    for (const ba::SceneVertex& v : s.draw()[0].vertices) least = std::min(least, int(v.rgba[0]));
    return least;
  };
  CHECK(level({}, 245) >= 245);
  CHECK_MSG(level({.least_light = 0}, -1) < level({}, -1), std::to_string(level({}, -1)));
}
