// The kit's drawn half on its own (kits/gen3/app/model_meshes.hpp): the mesh list gathers its
// meshes' vertices and indices in one place and hands them back as placed meshes, and a model
// with one level of detail is drawn at it whatever the eye. Built with no game module.
//
// ge:summary Tests the model mesh list and a model's level of detail with no game module linked
// ge:keywords test mesh-list placed-mesh mesh-room lod model_detail_level gen3-app
// ge:skill gen3 brush testing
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
