// Quake III models as meshes of the classic picture
// (shooters_edge/q3/client/q3_model_meshes.hpp), on the fixture figure: a model's look in a
// scene, a model on a frame (its level, its frames, its light, its materials), a figure's three
// parts where its pose puts them.
//
// ge:summary Tests: Quake III models built as lit meshes for the classic picture, a figure's parts
// ge:keywords test q3 q3-figure q3_model_look add_q3_model add_q3_figure mesh-list detail-level
// ge:skill classic brush morph
#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "brush/app/grid_light.hpp"
#include "brush/app/material_morph_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/material.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/q3/defs/q3_figure_fixture.hpp"
#include "vfs/zip.hpp"

namespace {

namespace ca = ge::classic::app;
namespace ct = ge::classic::content;
namespace ba = ge::brush::app;
namespace br = ge::brush;

// A picture source that has every file.
bool any_picture(std::string_view, ge::assets::Image* out) {
  out->width = out->height = 4;
  out->rgba.assign(64, 180);
  return true;
}

// A mesh played on the GPU, each vertex's colour as its vertex stage makes it: the direction
// from the kept frames (blended and its length set by the quick inverse root, or the newer frame
// alone), lit by the mesh's light.
std::vector<std::array<uint8_t, 4>> lit_as_drawn(const ba::MaterialScene& scene,
                                                 const ba::PlacedMesh& mesh) {
  std::vector<std::array<uint8_t, 4>> out;
  if (mesh.morph.surface < 0) return out;
  const ba::SceneMorph& m = scene.morphs.surfaces[size_t(mesh.morph.surface)];
  const ba::StageMorph record = ba::stage_morph(scene.morphs, mesh.morph, mesh.light);
  for (uint32_t v = 0; v < m.vertex_count; ++v) {
    const uint32_t seen = m.first_vertex + v;
    const float* newer = &scene.morphs.frames[size_t(seen + record.offsets[1]) * 6 + 3];
    float dir[3] = {newer[0], newer[1], newer[2]};
    if (record.offsets[3] == 2) {
      const float* older = &scene.morphs.frames[size_t(seen + record.offsets[0]) * 6 + 3];
      const float back = mesh.morph.back, rest = 1.0f - back;
      for (int k = 0; k < 3; ++k) dir[k] = older[k] * back + newer[k] * rest;
      const float shrink =
          ge::morph::quick_inverse_root(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
      for (float& d : dir) d *= shrink;
    }
    std::array<uint8_t, 4> rgba{};
    ba::lit_colour(mesh.light, dir, rgba.data());
    out.push_back(rgba);
  }
  return out;
}

ct::Q3FigureFiles fixture_figure(bool coarser) {
  ct::SearchPath path;
  std::string error;
  CHECK_MSG(
      ct::add_archive(path, "pak0.pk3",
                      ge::vfs::write_stored_zip(ct::q3_figure_fixture("sarge", coarser)), error),
      error);
  ct::Q3FigureFiles figure;
  CHECK_MSG(ct::open_q3_figure(path, {}, figure, error), error);
  return figure;
}

const br::LightGrid kNoGrid;

TEST(a_models_look_is_a_material_a_surface_at_each_level) {
  const ct::Q3FigureFiles figure = fixture_figure(true);
  ba::MaterialScene scene;
  const br::MaterialBook book;
  const ca::Q3FigureLook look = ca::q3_figure_look(scene, book, any_picture, figure);
  CHECK(look.legs.rows.size() == 2 && look.torso.rows.size() == 1 && look.head.rows.size() == 1);
  CHECK(look.legs.rows[0].size() == 1 && look.legs.rows[0] == look.legs.rows[1]);
  // Three pictures, three materials, each lit by the light the figure stands in.
  CHECK(scene.materials.size() == 3);
  CHECK(look.legs.rows[0][0] != look.torso.rows[0][0] &&
        look.torso.rows[0][0] != look.head.rows[0][0]);
  const br::Material& legs = scene.materials[look.legs.rows[0][0]].material;
  CHECK(legs.stages.size() == 1 && legs.stages[0].colour == br::ColourFrom::diffuse_light);

  // A surface its skin file does not name is drawn with the stand-in.
  ge::morph::SkinFile other;
  other.pairs.push_back({"h_other", "models/players/sarge/face.tga"});
  const ca::Q3ModelLook bare = ca::q3_model_look(scene, book, any_picture, figure.head, &other);
  CHECK(bare.rows.size() == 1 && bare.rows[0][0] != ca::kQ3NoMaterial);
  if (bare.rows[0][0] != ca::kQ3NoMaterial) {
    const br::Material& stand_in = scene.materials[bare.rows[0][0]].material;
    CHECK(stand_in.stages.size() == 1 &&
          stand_in.stages[0].layers[0].frames[0].kind == br::PictureKind::stand_in);
  }
  // A skin file's material that is neither a script nor a picture draws nothing.
  const ba::PictureSource no_picture = [](std::string_view, ge::assets::Image*) { return false; };
  ge::morph::SkinFile lost;
  lost.pairs.push_back({figure.head.levels[0].surfaces[0].name, "models/players/sarge/lost.tga"});
  const ca::Q3ModelLook gone = ca::q3_model_look(scene, book, no_picture, figure.head, &lost);
  CHECK(gone.rows[0][0] == ca::kQ3NoMaterial);
  // With no skin file a surface is drawn with the model's own material, and one that names none
  // with the stand-in again.
  const size_t before = scene.materials.size();
  const ca::Q3ModelLook own = ca::q3_model_look(scene, book, any_picture, figure.head, nullptr);
  CHECK(own.rows[0][0] == bare.rows[0][0] && scene.materials.size() == before);

  // A skin file's material whose definition did not read is the stages read before the fault
  // (none: not drawn); the model's own material in that state is the scene's stand-in.
  const br::ScriptFile script{
      "scripts/hat.shader",
      "models/players/sarge/hat\n{\n  nosuchword\n}\n"
      "models/players/sarge/cap\n{\n  cull none\n"
      "  {\n    map models/players/sarge/face.tga\n  }\n"
      "  {\n    map models/players/sarge/glow.tga\n    nosuchword\n  }\n}\n"};
  const br::MaterialBook written = br::read_materials(std::span(&script, 1), {}, {});
  const br::Material* hat = written.find("models/players/sarge/hat.tga");
  CHECK(hat != nullptr && hat->refused() && written.find_part_read(hat->name) == nullptr);
  const std::string& surface = figure.head.levels[0].surfaces[0].name;
  ge::morph::SkinFile hatted;
  hatted.pairs.push_back({surface, "models/players/sarge/hat.tga"});
  const ca::Q3ModelLook none = ca::q3_model_look(scene, written, any_picture, figure.head, &hatted);
  CHECK(none.rows[0][0] == ca::kQ3NoMaterial);
  ge::morph::SkinFile capped;
  capped.pairs.push_back({surface, "models/players/sarge/cap.tga"});
  const ca::Q3ModelLook part = ca::q3_model_look(scene, written, any_picture, figure.head, &capped);
  CHECK(part.rows[0][0] != ca::kQ3NoMaterial);
  const br::Material& cap = scene.materials[part.rows[0][0]].material;
  CHECK(!cap.refused() && cap.stages.size() == 1 && cap.cull == br::Cull::none);
  ct::Q3Model own_cap = figure.head;
  own_cap.levels[0].surfaces[0].materials.assign(1, "models/players/sarge/cap");
  const ca::Q3ModelLook stood = ca::q3_model_look(scene, written, any_picture, own_cap, nullptr);
  CHECK(stood.rows[0][0] != ca::kQ3NoMaterial && stood.rows[0][0] != part.rows[0][0]);
  CHECK(scene.materials[stood.rows[0][0]].material.name != cap.name);
}

TEST(a_model_on_a_frame_is_its_surfaces_blended_lit_and_placed) {
  const ct::Q3FigureFiles figure = fixture_figure(false);
  ba::MaterialScene scene;
  const br::MaterialBook book;
  const ca::Q3FigureLook look = ca::q3_figure_look(scene, book, any_picture, figure);
  const ba::MaterialLook lit;
  ca::Q3MeshList list;
  ca::Q3ModelOnFrame on;
  on.model = &figure.legs;
  on.look = &look.legs;
  on.before = 0;
  on.frame = 1;  // lifted a unit
  on.back = 0.25f;
  on.place.origin = {100, 200, 50};
  on.place.axis = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};  // turned a quarter to its left
  on.lit_at = {100, 200, 50};
  on.colour[0] = 9;
  on.clock_from = 2.5f;
  on.shown = 2;
  ca::add_q3_model(list, kNoGrid, lit, on);
  std::span<const ba::PlacedMesh> placed = list.placed();
  CHECK(placed.size() == 1);
  if (placed.size() != 1) return;
  const ba::PlacedMesh& mesh = placed[0];
  CHECK(mesh.material == look.legs.rows[0][0]);
  CHECK(mesh.vertices.size() == 24 && mesh.indices.size() == 36);
  CHECK(mesh.place.origin[1] == 200 && mesh.place.axis[0][1] == 1 && mesh.place.axis[1][0] == -1);
  CHECK(mesh.colour[0] == 9 && mesh.clock_from == 2.5f && mesh.shown == 2);
  CHECK(list.room().meshes == 1 && list.room().vertices == 24 && list.room().indices == 36);
  // Its vertices stand three quarters of the way to the second frame, in the model's own space.
  float low = 1e9f, high = -1e9f;
  for (const ba::SceneVertex& v : mesh.vertices) {
    low = std::min(low, v.pos[2]);
    high = std::max(high, v.pos[2]);
  }
  CHECK_BITS(low, -23.25f);
  CHECK_BITS(high, 0.75f);
  for (const uint32_t i : mesh.indices) CHECK(i < 24);
  // Each vertex carries the light of the place on its own direction: the light comes from one
  // side, so the box's sides differ, and one that faces away keeps the light from all round.
  float axis[3][3];
  for (int a = 0; a < 3; ++a) {
    for (int k = 0; k < 3; ++k) axis[a][k] = on.place.axis[size_t(a)][size_t(k)];
  }
  // It is played on the GPU: the frames it stands between and the light it is lit by go with it.
  const ba::EntityLight light = ba::entity_light(kNoGrid, lit, on.lit_at.data(), axis);
  CHECK(mesh.morph.surface == look.legs.morphs[0][0] && mesh.morph.surface >= 0);
  CHECK(mesh.morph.before == 0 && mesh.morph.frame == 1 && mesh.morph.back == 0.25f);
  for (int k = 0; k < 3; ++k) {
    CHECK(mesh.light.ambient[k] == light.ambient[k] && mesh.light.directed[k] == light.directed[k]);
    CHECK(mesh.light.toward[k] == light.toward[k] &&
          mesh.light.ambient_bytes[k] == light.ambient_bytes[k]);
  }
  int facing_away = 0;
  const std::vector<std::array<uint8_t, 4>> drawn = lit_as_drawn(scene, mesh);
  CHECK(drawn.size() == 24);
  for (const std::array<uint8_t, 4>& rgba : drawn) {
    facing_away += std::memcmp(rgba.data(), light.ambient_bytes, 3) == 0 ? 1 : 0;
    CHECK(rgba[3] == 255);
  }
  CHECK(facing_away == 12);  // three of the six sides

  // A frame outside the model: both are its first. A material of the caller's own covers every
  // surface; a surface with no material is left out.
  list.clear();
  on.frame = 400;
  on.material = 7;
  ca::add_q3_model(list, kNoGrid, lit, on);
  placed = list.placed();
  CHECK(placed.size() == 1 && placed[0].material == 7);
  high = -1e9f;
  for (const ba::SceneVertex& v : placed[0].vertices) high = std::max(high, v.pos[2]);
  CHECK_BITS(high, 0.0f);
  list.clear();
  ca::Q3ModelLook none;
  none.rows = {{ca::kQ3NoMaterial}};
  on.material = -1;
  on.look = &none;
  ca::add_q3_model(list, kNoGrid, lit, on);
  CHECK(list.placed().empty());
}

TEST(a_figure_is_its_three_parts_where_its_pose_puts_them) {
  const ct::Q3FigureFiles figure = fixture_figure(true);
  ba::MaterialScene scene;
  const br::MaterialBook book;
  const ca::Q3FigureLook look = ca::q3_figure_look(scene, book, any_picture, figure);
  ge::classic::Q3FigurePose pose;
  pose.legs = pose.torso = pose.head = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  pose.legs_before = pose.legs_frame = 1;  // the lifted frame: the torso's tag rises with it
  ca::Q3MeshList list;
  ca::Q3FigureOnFrame on;
  on.eye.at[0] = -100;
  const ge::classic::Q3FigurePlaces at =
      ca::add_q3_figure(list, kNoGrid, {}, figure, look, pose, {0, 0, 24}, on);
  const std::span<const ba::PlacedMesh> placed = list.placed();
  CHECK(placed.size() == 3);
  if (placed.size() != 3) return;
  CHECK(placed[0].material == look.legs.rows[0][0] && placed[1].material == look.torso.rows[0][0] &&
        placed[2].material == look.head.rows[0][0]);
  CHECK_BITS(placed[0].place.origin[2], 24.0f);
  CHECK_BITS(placed[1].place.origin[2], 25.0f);
  CHECK_BITS(placed[2].place.origin[2], 47.0f);
  CHECK_BITS(at.head.origin[2], 47.0f);
  // Every part is lit where the figure stands, so sides that face the same way are lit alike.
  CHECK(std::memcmp(placed[0].vertices[0].rgba, placed[2].vertices[0].rgba, 4) == 0);

  // The legs come with a coarser level: full detail near the eye, the coarser one far off.
  const std::array<float, 3> near_by = {0, 0, 0}, far_off = {4000, 0, 0};
  CHECK(ca::q3_detail_level(figure.legs, 0, near_by, on.eye, 73.74f) == 0);
  CHECK(ca::q3_detail_level(figure.legs, 0, far_off, on.eye, 73.74f) == 1);
  CHECK(ca::q3_detail_level(figure.torso, 0, far_off, on.eye, 73.74f) == 0);
  // r_lodscale 0 draws the coarsest; r_lodbias 1 one coarser, never past the coarsest.
  CHECK(ca::q3_detail_level(figure.legs, 0, near_by, on.eye, 73.74f, 0) == 1);
  CHECK(ca::q3_detail_level(figure.legs, 0, near_by, on.eye, 73.74f, 5, 1) == 1);
  CHECK(ca::q3_detail_level(figure.legs, 0, far_off, on.eye, 73.74f, 5, 2) == 1);
}

TEST(a_limp_figure_is_its_full_detail_vertices_where_they_lie) {
  const ct::Q3FigureFiles figure = fixture_figure(true);
  ba::MaterialScene scene;
  const br::MaterialBook book;
  const ca::Q3FigureLook look = ca::q3_figure_look(scene, book, any_picture, figure);
  ge::classic::Q3FigurePose pose;
  pose.legs = pose.torso = pose.head = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  // Its points: every part's full-detail vertices in the world, the parts' triangles into them.
  std::vector<float> points;
  std::vector<uint32_t> tris;
  ge::morph::Blended scratch;
  ca::q3_figure_points(figure, pose, {0, 0, 24}, points, tris, scratch);
  const uint32_t legs = figure.legs.levels[0].vertex_count();
  const uint32_t all =
      legs + figure.torso.levels[0].vertex_count() + figure.head.levels[0].vertex_count();
  CHECK(points.size() == size_t(all) * 3);
  CHECK(tris.size() == figure.legs.levels[0].indices.size() +
                           figure.torso.levels[0].indices.size() +
                           figure.head.levels[0].indices.size());
  CHECK(std::all_of(tris.begin(), tris.end(), [&](uint32_t i) { return i < all; }));
  // The legs stand at the origin: their first point is the model's own, lifted by 24.
  ge::morph::blend_frames(figure.legs.levels[0], 0, 0, 0, &scratch);
  CHECK_BITS(points[2], scratch.positions[2] + 24.0f);
  // Drawn limp: far off it keeps the full detail, every part at its points, unturned in the world.
  for (size_t i = 0; i < points.size(); i += 3) points[i + 2] -= 10;  // fallen 10 units
  std::vector<float> directions(points.size(), 0);
  for (size_t i = 2; i < directions.size(); i += 3) directions[i] = 1;
  ca::Q3MeshList list;
  ca::Q3FigureOnFrame on;
  on.eye.at[0] = -100;
  on.eye.ahead[0] = 1;
  on.limp_positions = points;
  on.limp_directions = directions;
  ca::add_q3_figure(list, kNoGrid, {}, figure, look, pose, {4000, 0, 24}, on);
  const std::span<const ba::PlacedMesh> placed = list.placed();
  CHECK(placed.size() == 3);
  if (placed.size() != 3) return;
  CHECK(placed[0].vertices.size() == legs);
  CHECK_BITS(placed[0].place.origin[2], 0.0f);
  CHECK_BITS(placed[0].vertices[0].pos[2], points[2]);
  CHECK_BITS(placed[1].vertices[0].pos[0], points[size_t(legs) * 3]);
  CHECK_BITS(placed[0].vertices[0].nrm[2], 1.0f);
}

TEST(meshes_kept_from_one_list_are_added_to_another_as_they_were) {
  ca::Q3MeshList built;
  ba::PlacedMesh a, b;
  a.material = 3;
  b.material = 5;
  const ca::Q3MeshList::Open one = built.add(a, 3, 3);
  for (uint32_t i = 0; i < 3; ++i) one.vertices[i].pos[0] = float(i), one.indices[i] = 2 - i;
  const ca::Q3MeshList::Open two = built.add(b, 4, 6);
  for (uint32_t i = 0; i < 4; ++i) two.vertices[i].pos[1] = float(10 + i);
  for (uint32_t i = 0; i < 6; ++i) two.indices[i] = i % 4;
  // A list that holds a mesh already takes the second mesh alone: its vertices, its indices.
  ca::Q3MeshList frame;
  frame.add(a, 2, 2);
  const std::span<ba::SceneVertex> added = frame.append(built, 1);
  CHECK(added.size() == 4);
  CHECK_BITS(added[3].pos[1], 13.0f);
  const std::span<const ba::PlacedMesh> placed = frame.placed();
  CHECK(placed.size() == 2);
  if (placed.size() != 2) return;
  CHECK(placed[1].material == 5);
  CHECK(placed[1].vertices.data() == added.data());
  CHECK(placed[1].indices.size() == 6 && placed[1].indices[5] == 1);
  // From the start: every mesh, after what the list holds.
  const std::span<ba::SceneVertex> all = frame.append(built);
  CHECK(all.size() == 7);
  CHECK(frame.room().meshes == 4 && frame.room().vertices == 13 && frame.room().indices == 17);
  CHECK(frame.placed()[2].indices[0] == 2);
}

TEST(each_view_picks_its_own_level_of_detail_and_a_model_in_fog_is_drawn_in_it) {
  ct::Q3FigureFiles figure = fixture_figure(true);
  ba::MaterialScene scene;
  const br::MaterialBook book;
  const ca::Q3FigureLook look = ca::q3_figure_look(scene, book, any_picture, figure);
  // The coarser level is told from the full one by where it lies: a long way along +x.
  CHECK(figure.legs.levels.size() == 2);
  if (figure.legs.levels.size() != 2) return;
  for (ge::morph::Frame& f : figure.legs.levels[1].frames) {
    for (size_t i = 0; i < f.positions.size(); i += 3) f.positions[i] += 1000;
  }
  const auto coarse = [](const ba::PlacedMesh& m) { return m.vertices[0].pos[0] > 500; };
  ca::Q3MeshList list;
  ca::Q3ModelOnFrame legs;
  legs.model = &figure.legs;
  legs.look = &look.legs;
  legs.place.axis = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  ca::Q3FrameEyes eyes;
  eyes.eye.at[0] = -100;  // looking along +x at legs 100 units ahead: full detail
  ba::SceneEye far_eye = eyes.eye;
  far_eye.at[0] = -4000;  // the same legs from far behind: the coarser level

  // No view through a portal: one mesh at the eye's own level, in every view.
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  std::span<const ba::PlacedMesh> placed = list.placed();
  CHECK(placed.size() == 1 && placed[0].shown == 0 && !coarse(placed[0]));

  // A portal's view that picks another level: a mesh for each view, each its own level.
  list.clear();
  eyes.through = &far_eye;
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  placed = list.placed();
  CHECK(placed.size() == 2);
  if (placed.size() != 2) return;
  CHECK(placed[0].shown == 1 && !coarse(placed[0]));
  CHECK(placed[1].shown == 2 && coarse(placed[1]));

  // What only the portal's view shows (the figure the eye looks out of) is drawn by its eye
  // alone, and what only the frame's own view shows by the frame's.
  list.clear();
  legs.shown = 2;
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  legs.shown = 1;
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  placed = list.placed();
  CHECK(placed.size() == 2);
  if (placed.size() != 2) return;
  CHECK(placed[0].shown == 2 && coarse(placed[0]));
  CHECK(placed[1].shown == 1 && !coarse(placed[1]));

  // A portal's view that picks the same level: one mesh for both.
  list.clear();
  legs.shown = 0;
  ba::SceneEye near_eye = eyes.eye;
  near_eye.at[0] = -120;
  eyes.through = &near_eye;
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  CHECK(list.placed().size() == 1 && list.placed()[0].shown == 0);

  // Fog: the ball its frame's file gives the model, set at the model's place and not turned
  // with it, against the map's volumes.
  br::Fog pit;
  pit.mins[0] = pit.mins[1] = -50, pit.mins[2] = -200;
  pit.maxs[0] = pit.maxs[1] = 50, pit.maxs[2] = -100;
  for (ge::morph::Frame& f : figure.legs.levels[0].frames) {
    f.middle = {0, 0, -60};
    f.radius = 30;
  }
  list.clear();
  list.fogs = {&pit, 1};
  eyes.through = nullptr;
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);  // the ball's foot at -90: clear of it
  legs.place.origin[2] = -20;                              // at -110: in it
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  // Turned upside down the ball stays below the model's place.
  legs.place.axis = {{{1, 0, 0}, {0, -1, 0}, {0, 0, -1}}};
  ca::add_q3_model_by_eye(list, kNoGrid, {}, legs, eyes);
  placed = list.placed();
  CHECK(placed.size() == 3);
  if (placed.size() != 3) return;
  CHECK(placed[0].fog == -1 && placed[1].fog == 0 && placed[2].fog == 0);
}

TEST(a_shell_draws_each_part_once_more_and_moving_lights_reach_the_figure) {
  const ct::Q3FigureFiles figure = fixture_figure(true);
  ba::MaterialScene scene;
  const br::MaterialBook book;
  const ca::Q3FigureLook look = ca::q3_figure_look(scene, book, any_picture, figure);
  ge::classic::Q3FigurePose pose;
  pose.legs = pose.torso = pose.head = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  ca::Q3MeshList list;
  ca::Q3FigureOnFrame on;
  on.eye.at[0] = -100;
  ca::add_q3_figure(list, kNoGrid, {}, figure, look, pose, {0, 0, 24}, on);
  const std::array<uint8_t, 4> unlit = lit_as_drawn(scene, list.placed()[0])[0];

  // The shell: legs, their shell, torso, its shell, head, its shell.
  list.clear();
  on.shell = 77;
  ca::add_q3_figure(list, kNoGrid, {}, figure, look, pose, {0, 0, 24}, on);
  std::span<const ba::PlacedMesh> placed = list.placed();
  CHECK(placed.size() == 6);
  if (placed.size() != 6) return;
  CHECK(placed[0].material == look.legs.rows[0][0] && placed[1].material == 77);
  CHECK(placed[2].material == look.torso.rows[0][0] && placed[3].material == 77);
  CHECK(placed[4].material == look.head.rows[0][0] && placed[5].material == 77);
  CHECK(placed[1].vertices.size() == placed[0].vertices.size());
  CHECK_BITS(placed[3].place.origin[2], placed[2].place.origin[2]);

  // A red light where the figure stands: every lit side turns red, none loses light.
  ba::MovingLight worn;
  worn.origin[2] = 24;
  worn.radius = 200;
  worn.colour[0] = 1, worn.colour[1] = 0, worn.colour[2] = 0;
  list.clear();
  list.lights = {&worn, 1};
  on.shell = -1;
  ca::add_q3_figure(list, kNoGrid, {}, figure, look, pose, {0, 0, 24}, on);
  placed = list.placed();
  CHECK(placed.size() == 3);
  if (placed.size() != 3) return;
  bool redder = false;
  const std::vector<std::array<uint8_t, 4>> drawn = lit_as_drawn(scene, placed[0]);
  for (const std::array<uint8_t, 4>& rgba : drawn) {
    CHECK(rgba[0] >= rgba[1]);
    redder = redder || rgba[0] == 255;
  }
  CHECK(redder && !drawn.empty());
  CHECK(!drawn.empty() && drawn[0][1] == unlit[1]);
}

TEST(a_figure_coming_into_being_carries_its_warp_on_its_own_meshes_alone) {
  ca::Q3MeshList list;
  ba::PlacedMesh mesh;
  for (int i = 0; i < 4; ++i) (void)list.add(mesh, 3, 3);
  ge::render::MorphWarp warp;
  warp.shown = 0.25f;
  warp.axis[2] = 1;
  const float from[3] = {10, 20, 30};
  list.warp(1, 2, warp, from);
  const std::span<const ba::PlacedMesh> placed = list.placed();
  CHECK(placed[0].warp.shown == 1 && placed[3].warp.shown == 1);
  CHECK(placed[1].warp.shown == 0.25f && placed[2].warp.shown == 0.25f);
  CHECK(placed[2].warp_from[0] == 10 && placed[2].warp_from[2] == 30);
  // A record of an unwarped mesh is whole, and unburnt.
  CHECK(ba::StageRecord{}.warp[0] == 1 && ba::StageRecord{}.burn[0] == 0);
  ge::render::MorphBurn burn;
  burn.charred = 0.5f;
  list.burn(3, 1, burn);
  CHECK(list.placed()[3].burn.charred == 0.5f && list.placed()[2].burn.charred == 0);
}

}  // namespace
