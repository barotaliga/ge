// The kit's drawn half on its own (kits/gen3/app/model_meshes.hpp): the mesh list gathers its
// meshes' vertices and indices in one place and hands them back as placed meshes, and a model
// with one level of detail is drawn at it whatever the eye. Built with no game module.
//
// ge:summary Tests the model mesh list and a model's level of detail with no game module linked
// ge:keywords test mesh-list placed-mesh mesh-room lod model_detail_level gen3-app
// ge:skill gen3 brush testing
#include <algorithm>
#include <array>
#include <cstdint>

#include "check.hpp"
#include "gen3/app/model_meshes.hpp"

namespace {

namespace ba = ge::brush::app;
namespace gn = ge::gen3;

}  // namespace

TEST(a_mesh_list_hands_back_what_was_added_in_order) {
  gn::MeshList list;
  ba::PlacedMesh first;
  first.material = 3;
  gn::MeshList::Open a = list.add(first, 3, 3);
  for (uint32_t i = 0; i < 3; ++i) {
    a.vertices[i].pos[0] = float(i);
    a.indices[i] = i;
  }
  ba::PlacedMesh second;
  second.material = 7;
  list.add(second, 4, 6);
  const ba::MeshRoom room = list.room();
  CHECK(room.meshes == 2 && room.vertices == 7 && room.indices == 9);
  const auto placed = list.placed();
  CHECK(placed.size() == 2 && placed[0].material == 3 && placed[1].material == 7);
  CHECK(placed[0].vertices.size() == 3 && placed[0].vertices[2].pos[0] == 2.0F);
  CHECK(placed[1].indices.size() == 6);

  gn::MeshList kept;
  const auto copied = kept.append(list, 1);
  CHECK(copied.size() == 4 && kept.size() == 1 && kept.placed()[0].material == 7);
  list.clear();
  CHECK(list.size() == 0 && list.room().vertices == 0);
}

TEST(a_kept_mesh_leaves_out_what_covers_nothing) {
  gn::MeshList list;
  ba::PlacedMesh mesh;
  mesh.material = 3;
  // A triangle, one with two corners at one place, and one folded to a point.
  gn::MeshList::Open a = list.add(mesh, 5, 9);
  const float at[5][2] = {{0, 0}, {5, 5}, {1, 0}, {0, 1}, {5, 5}};
  for (size_t v = 0; v < 5; ++v) a.vertices[v].pos[0] = at[v][0], a.vertices[v].pos[1] = at[v][1];
  const uint32_t corners[9] = {0, 2, 3, 0, 1, 4, 1, 4, 1};
  std::copy_n(corners, 9, a.indices.begin());
  mesh.material = 7;
  a = list.add(mesh, 3, 3);  // all of it at one place
  for (uint32_t i = 0; i < 3; ++i) a.indices[i] = i;

  gn::MeshList kept;
  kept.append_solid(list);
  const auto placed = kept.placed();
  CHECK(placed.size() == 1 && placed[0].material == 3);
  CHECK(placed[0].vertices.size() == 3 && placed[0].indices.size() == 3);
  for (uint32_t i = 0; i < 3; ++i) CHECK(placed[0].indices[i] == i);
  CHECK(placed[0].vertices[1].pos[0] == 1.0F && placed[0].vertices[2].pos[1] == 1.0F);
}

TEST(a_mesh_posed_beforehand_takes_the_light_its_vertices_were_given) {
  gn::LodModel model;
  model.levels.resize(1);
  auto& mesh = model.levels[0];
  mesh.st = {0, 0, 1, 0, 0, 1};
  mesh.indices = {0, 1, 2};
  mesh.surfaces.resize(1);
  mesh.surfaces[0].vertex_count = mesh.surfaces[0].index_count = 3;
  const float positions[] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
  const float directions[] = {0, 0, 1, 0, 0, 1, 0, 0, 1};
  gn::ModelOnFrame on;
  on.model = &model;
  on.positions = positions;
  on.directions = directions;
  on.material = 5;
  const ba::MovingLight lamp{.origin = {0, 0, 60}, .radius = 400, .colour = {1, 1, 1}};
  gn::MeshList list;
  list.lights = {&lamp, 1};
  gn::add_model(list, ge::brush::LightGrid{}, ba::MaterialLook{}, on);
  const auto placed = list.placed();
  CHECK(placed.size() == 1 && placed[0].lit && placed[0].morph.surface == -1);
  uint8_t rgba[4] = {};
  ba::lit_colour(placed[0].light, directions, rgba);
  CHECK(rgba[0] == placed[0].vertices[0].rgba[0] && placed[0].light.toward[2] > 0.9F);
}

TEST(a_model_of_one_level_is_drawn_at_it_and_none_draws_nothing) {
  gn::LodModel model;
  model.levels.resize(1);
  ba::SceneEye eye;
  CHECK(gn::model_detail_level(model, 0, {1000, 0, 0}, eye, 90) == 0);

  gn::MeshList list;
  ge::brush::LightGrid grid;
  ba::MaterialLook look;
  gn::ModelOnFrame on;  // no model
  gn::add_model(list, grid, look, on);
  on.model = &model;  // a level with no surfaces
  gn::add_model_by_eye(list, grid, look, on, gn::FrameEyes{});
  CHECK(list.size() == 0);
}
