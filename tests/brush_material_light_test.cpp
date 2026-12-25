// Tests: the classic picture's moving lights on a 46 map (kits/brush/app/material_light.hpp).
// The blob is white at its middle and dark at its rim; a material takes the lights by its sort
// and its script's word, but one drawn by its lightmap and a picture is not asked; a surface is
// claimed by the first leaf of the view that marks it, front side first, so a light wholly
// behind a node's plane misses a floor that lies on both sides; a flat face loses a light
// farther from its plane than the radius, a patch one clear of its box, a mesh none; a claim
// with no light leaves what the surface held; a face seen from behind and a leaf off the
// picture are left alone; a brush model's surfaces hold every light near its box and are asked
// about the first one alone, by its place in the map; and a light's record carries its place,
// radius and colour.
//
// ge:summary Test: the moving lights' walk of a 46 map: the first leaf claims, what is held
// ge:summary stays, a model asks its first light; the blob; which materials take them
// ge:keywords test brush material moving-light dynamic-light walk_world_lights
// ge:keywords mark_model_lights takes_moving_lights light_picture fill_light_pass v46
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_light.hpp"
#include "brush/app/material_scene.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

// Two leaves either side of the plane x = 0, the front one (x >= 0) walked first. Surface 0 is
// a floor both leaves mark; 1 a wall at x = -200 facing -x, 2 a mesh and 3 a patch, all in
// the back leaf's marks, the patch also in the front's. Model 1 is a door of one face that
// looks along its own -x.
struct Halls {
  br::Map map;
  std::vector<ba::LightSurface> surfaces;
};

Halls halls() {
  Halls h;
  br::Map& m = h.map;
  m.family = br::Family::v46;
  m.version = 46;
  br::Plane split;
  split.n[0] = 1;
  m.planes.push_back(split);
  br::Node root;
  root.child[0] = -2;  // leaf 1, in front
  root.child[1] = -1;  // leaf 0, behind
  m.nodes.push_back(root);
  br::Leaf back, front;
  back.cluster = 0;
  front.cluster = 1;
  for (int k = 0; k < 3; ++k) back.mins[k] = front.mins[k] = -400;
  for (int k = 0; k < 3; ++k) back.maxs[k] = front.maxs[k] = 400;
  back.maxs[0] = 0;
  front.mins[0] = 0;
  back.first_mark = 0, back.marks = 4;
  front.first_mark = 4, front.marks = 2;
  m.marks = {0, 1, 2, 3, 0, 3};
  m.leaves = {back, front};
  m.surfaces.resize(5);
  br::Model world, door;
  world.surface_count = 4;
  door.first_surface = 4;
  door.surface_count = 1;
  for (int k = 0; k < 3; ++k) door.mins[k] = -16, door.maxs[k] = 16;
  m.models = {world, door};

  h.surfaces.resize(5);
  ba::LightSurface& floor = h.surfaces[0];
  floor.kind = br::SurfaceKind::planar;
  floor.plane[2] = 1;  // z = 0, facing up
  ba::LightSurface& wall = h.surfaces[1];
  wall.kind = br::SurfaceKind::planar;
  wall.plane[0] = -1;
  wall.plane[3] = 200;
  ba::LightSurface& mesh = h.surfaces[2];
  mesh.kind = br::SurfaceKind::mesh;
  ba::LightSurface& patch = h.surfaces[3];
  patch.kind = br::SurfaceKind::patch;
  ba::LightSurface& panel = h.surfaces[4];
  panel.kind = br::SurfaceKind::planar;
  panel.plane[0] = -1;  // the door's face at its own x = 0
  for (ba::LightSurface* s : {&mesh, &patch}) {
    s->lo[0] = -120, s->lo[1] = -20, s->lo[2] = 0;
    s->hi[0] = -100, s->hi[1] = 20, s->hi[2] = 40;
  }
  return h;
}

// An eye well back in the hall, looking along +x over the floor.
ba::LightView looking(const br::Map& map, float x = -390, float z = 50) {
  ba::LightView v;
  v.map = &map;
  v.whole = true;
  ba::SceneEye eye;
  eye.at[0] = x, eye.at[2] = z;
  std::copy_n(eye.at, 3, v.eye);
  ba::view_edges(eye, 90, 90, v.edges);
  return v;
}

ba::MovingLight light_at(float x, float y, float z, float radius) {
  ba::MovingLight l;
  l.origin[0] = x, l.origin[1] = y, l.origin[2] = z;
  l.radius = radius;
  return l;
}

br::Stage pictured() {
  br::Stage s;
  s.layers[0].frames.push_back({});
  s.layers[0].coords = br::CoordsFrom::texture;
  s.colour = br::ColourFrom::identity;
  return s;
}

TEST(the_blob_is_white_at_its_middle_and_dark_at_its_rim) {
  const ba::ScenePicture blob = ba::light_picture();
  CHECK(blob.width == 16 && blob.height == 16 && blob.clamp && !blob.mipmaps);
  CHECK(blob.levels.size() == 1 && blob.levels[0].size() == size_t{16} * 16 * 4);
  const auto at = [&](int x, int y) { return blob.levels[0][size_t(y * 16 + x) * 4]; };
  CHECK(at(7, 7) == 255 && at(8, 8) == 255 && at(4, 7) == 255);
  CHECK(at(1, 7) == 94);  // 4000 over 42.5, the fraction dropped
  CHECK(at(0, 7) == 0);   // 70: under 75 is dark
  for (int i = 0; i < 16; ++i) CHECK(at(i, 0) == 0 && at(0, i) == 0 && at(15, i) == 0);
  CHECK(blob.levels[0][3] == 255);
}

TEST(a_light_is_laid_on_the_frame_by_its_kind) {
  // What a grey light of a half's strength leaves of a frame at 0.8.
  const auto laid = [](const ba::MovingLight& light) {
    const float blob = 0.5f, there = 0.8f;
    const ba::LightBlend b = ba::light_blend(light);
    const auto share = [&](br::Factor f) {
      switch (f) {
        case br::Factor::one:
          return 1.0f;
        case br::Factor::dst_colour:
          return there;
        case br::Factor::one_minus_src_colour:
          return 1 - blob;
        default:
          return 0.0f;
      }
    };
    return blob * share(b.src) + there * share(b.dst);
  };
  ba::MovingLight light;
  CHECK(std::fabs(laid(light) - 1.2f) < 1e-6f);  // the frame lifted by its own product
  light.additive = true;
  CHECK(std::fabs(laid(light) - 1.3f) < 1e-6f);  // the blob added as it is
  light.darkens = true;
  CHECK(std::fabs(laid(light) - 0.4f) < 1e-6f);  // one less the blob of it left, whatever else
}

TEST(a_material_takes_the_lights_by_its_sort_and_its_word_unless_its_lightmap_draws_it) {
  br::Material wall;
  wall.sort = br::sort_class::kOpaque;
  wall.stages = {pictured(), pictured()};
  CHECK(ba::takes_moving_lights(wall));
  wall.surface_flags = 0x20000;  // its script says no moving light
  CHECK(!ba::takes_moving_lights(wall));
  // The same word on a picture under its lightmap, drawn as one stage: it is not asked.
  br::Material lit;
  lit.sort = br::sort_class::kOpaque;
  lit.stages = {pictured()};
  lit.stages[0].layers[1].lightmap = true;
  lit.combine = br::Combine::modulate;
  lit.surface_flags = 0x20000;
  CHECK(ba::takes_moving_lights(lit));
  lit.polygon_offset = true;  // a decal goes the long way round, and is asked
  CHECK(!ba::takes_moving_lights(lit));
  br::Material glass = wall;
  glass.surface_flags = 0;
  glass.sort = br::sort_class::kBlend;
  CHECK(!ba::takes_moving_lights(glass));
  br::Material sky = wall;
  sky.surface_flags = 0;
  sky.sky = true;
  CHECK(!ba::takes_moving_lights(sky));
}

TEST(the_first_leaf_to_mark_a_surface_claims_it_with_its_own_lights) {
  Halls h = halls();
  ba::LightMemory memory;
  std::vector<ba::LightTurn> turns;
  // Wholly behind the plane: the front leaf is walked first with no light and claims the
  // floor, though the light stands right over it in the back leaf.
  const ba::MovingLight behind[1] = {light_at(-50, 0, 10, 40)};
  ba::walk_world_lights(looking(h.map), h.surfaces, behind, &memory, &turns);
  CHECK(turns.size() == 5 && memory.held.size() == 5);
  CHECK(turns[0] == ba::LightTurn::plain && memory.held[0] == 0);
  CHECK(turns[2] == ba::LightTurn::lit && memory.held[2] == 1);  // the back leaf's mesh
  CHECK(turns[4] == ba::LightTurn::unseen);                      // a model's: not the walk's
  // Its radius across the plane: both leaves have it, and the floor is lit.
  const ba::MovingLight across[1] = {light_at(-30, 0, 10, 40)};
  ba::walk_world_lights(looking(h.map), h.surfaces, across, &memory, &turns);
  CHECK(turns[0] == ba::LightTurn::lit && memory.held[0] == 1);
}

TEST(a_flat_face_asks_its_plane_a_patch_its_box_and_a_mesh_nothing) {
  Halls h = halls();
  ba::LightMemory memory;
  std::vector<ba::LightTurn> turns;
  // Two lights in the back leaf: the first near the wall and far from the patch, the second
  // the other way round and high over the floor.
  const ba::MovingLight lights[2] = {light_at(-180, 0, 300, 30), light_at(-110, 0, 60, 25)};
  ba::walk_world_lights(looking(h.map), h.surfaces, lights, &memory, &turns);
  CHECK(memory.held[1] == 1);  // the wall: 20 from the first, 90 from the second
  CHECK(memory.held[3] == 0);  // the patch was claimed by the front leaf, which has neither
  CHECK(memory.held[2] == 3);  // the mesh keeps both
  CHECK(turns[1] == ba::LightTurn::lit && turns[3] == ba::LightTurn::plain);
  // With the patch marked by the back leaf alone, its box keeps the second light only.
  h.map.leaves[1].marks = 1;
  ba::walk_world_lights(looking(h.map), h.surfaces, lights, &memory, &turns);
  CHECK(memory.held[3] == 2 && turns[3] == ba::LightTurn::lit);
  // The floor is the front leaf's still: claimed with no light, and told nothing.
  CHECK(memory.held[0] == 0 && turns[0] == ba::LightTurn::plain);
}

TEST(a_claim_with_no_light_leaves_what_the_surface_held) {
  Halls h = halls();
  ba::LightMemory memory;
  std::vector<ba::LightTurn> turns;
  const ba::MovingLight near[1] = {light_at(-30, 0, 10, 40)};
  ba::walk_world_lights(looking(h.map), h.surfaces, near, &memory, &turns);
  CHECK(turns[0] == ba::LightTurn::lit && memory.held[0] == 1);
  const ba::MovingLight gone[1] = {light_at(-300, 0, 10, 40)};
  ba::walk_world_lights(looking(h.map), h.surfaces, gone, &memory, &turns);
  CHECK(turns[0] == ba::LightTurn::plain);
  CHECK(memory.held[0] == 1);  // still held: its run draws the light where the blob reaches
  memory.forget();
  ba::walk_world_lights(looking(h.map), h.surfaces, gone, &memory, &turns);
  CHECK(memory.held[0] == 0);
}

TEST(a_face_seen_from_behind_and_a_leaf_off_the_picture_are_left_alone) {
  Halls h = halls();
  ba::LightMemory memory;
  std::vector<ba::LightTurn> turns;
  const ba::MovingLight near[1] = {light_at(-30, 0, 10, 40)};
  // From under the floor (past the slack) it is turned away; from just under, it is not.
  ba::walk_world_lights(looking(h.map, -390, -9), h.surfaces, near, &memory, &turns);
  CHECK(turns[0] == ba::LightTurn::culled && memory.held[0] == 0);
  ba::walk_world_lights(looking(h.map, -390, -7), h.surfaces, near, &memory, &turns);
  CHECK(turns[0] == ba::LightTurn::lit);
  // A two-sided material's face is never turned away.
  h.surfaces[0].cull = br::Cull::none;
  memory.forget();
  ba::walk_world_lights(looking(h.map, -390, -9), h.surfaces, near, &memory, &turns);
  CHECK(turns[0] == ba::LightTurn::lit);
  // An eye past everything, looking on along +x: the back leaf's box is wholly behind an edge.
  ba::walk_world_lights(looking(h.map, 500, 50), h.surfaces, near, &memory, &turns);
  CHECK(turns[1] == ba::LightTurn::unseen && turns[2] == ba::LightTurn::unseen);
  CHECK(turns[0] == ba::LightTurn::lit);  // the front leaf still marks the floor
  // A leaf the eye's cluster cannot see is not in the view either.
  h.map.clusters = 2;
  h.map.row_bytes = 1;
  h.map.pvs = {1, 2};  // each cluster sees itself alone
  ba::LightView own = looking(h.map);
  own.whole = false;
  own.leaf = 0;
  ba::walk_world_lights(own, h.surfaces, near, &memory, &turns);
  CHECK(turns[1] == ba::LightTurn::plain);  // the back leaf's wall: in the view, no light
  CHECK(turns[3] == ba::LightTurn::plain);  // the patch, now by the back leaf
}

TEST(a_brush_model_holds_the_lights_near_its_box_and_asks_the_first_alone) {
  Halls h = halls();
  ba::LightMemory memory;
  std::vector<ba::LightTurn> turns;
  ba::ScenePlace place;
  place.origin[0] = 100;
  const ba::LightView view = looking(h.map);
  // The first light is far from the door, the second beside it: the door's face is asked
  // about the first, whose place in the map (x = 0) lies on the face's own plane (its x = 0).
  const ba::MovingLight lights[2] = {light_at(0, 300, 0, 20), light_at(110, 0, 0, 30)};
  ba::walk_world_lights(view, h.surfaces, lights, &memory, &turns);
  ba::mark_model_lights(view, 1, place, h.surfaces, lights, &memory, &turns);
  CHECK(turns[4] == ba::LightTurn::lit && memory.held[4] == 1);
  // The first light's place in the map far from the face's plane: nothing, though the second
  // light stands beside the door.
  const ba::MovingLight off[2] = {light_at(50, 300, 0, 20), light_at(110, 0, 0, 30)};
  ba::walk_world_lights(view, h.surfaces, off, &memory, &turns);
  ba::mark_model_lights(view, 1, place, h.surfaces, off, &memory, &turns);
  CHECK(turns[4] == ba::LightTurn::plain && memory.held[4] == 0);
  // No light near the box: it holds none and is not asked.
  const ba::MovingLight far[1] = {light_at(0, 300, 0, 20)};
  ba::walk_world_lights(view, h.surfaces, far, &memory, &turns);
  ba::mark_model_lights(view, 1, place, h.surfaces, far, &memory, &turns);
  CHECK(turns[4] == ba::LightTurn::plain && memory.held[4] == 0);
  // Its face turned to look along +x, away from the eye: it is not asked, and keeps every
  // light near the box.
  h.surfaces[4].plane[0] = 1;
  ba::walk_world_lights(view, h.surfaces, lights, &memory, &turns);
  ba::mark_model_lights(view, 1, place, h.surfaces, lights, &memory, &turns);
  CHECK(turns[4] == ba::LightTurn::culled && memory.held[4] == 2);
}

TEST(a_point_goes_into_a_models_place_and_the_edges_bound_the_picture) {
  ba::ScenePlace place;
  place.origin[0] = 10, place.origin[1] = 20, place.origin[2] = 30;
  // Turned a quarter round: its forward is the map's +y, its left the map's -x.
  place.axis[0][0] = 0, place.axis[0][1] = 1;
  place.axis[1][0] = -1, place.axis[1][1] = 0;
  const float at[3] = {10, 25, 33};
  float local[3];
  ba::into_place(place, at, local);
  CHECK(std::fabs(local[0] - 5) < 1e-5f && std::fabs(local[1]) < 1e-5f && local[2] == 3);

  ba::SceneEye eye;
  float edges[4][4];
  ba::view_edges(eye, 90, 60, edges);
  const auto inside = [&](float x, float y, float z) {
    for (int e = 0; e < 4; ++e) {
      if (!(x * edges[e][0] + y * edges[e][1] + z * edges[e][2] - edges[e][3] > 0)) return false;
    }
    return true;
  };
  CHECK(inside(100, 0, 0) && inside(100, 90, 0) && inside(100, 0, 50));
  CHECK(!inside(100, 110, 0) && !inside(100, 0, 60) && !inside(-100, 0, 0));
}

TEST(a_picture_moved_up_sees_less_above_its_middle_and_more_below) {
  ba::MaterialView view;
  view.fov_x = 90, view.fov_y = 60;
  float level[4][4], raised[4][4], edges[4][4];
  ba::eye_clip_rows(ba::eye_of(view), view, 4096, level);
  view.shift_y = 0.2f;
  ba::eye_clip_rows(ba::eye_of(view), view, 4096, raised);
  ba::view_edges(ba::eye_of(view), 90, 60, edges, view.shift_y);
  const auto up_of = [](const float rows[4][4], float z) {  // 100 units ahead, `z` up
    const float y = rows[1][0] * 100 + rows[1][2] * z + rows[1][3];
    return y / (rows[3][0] * 100 + rows[3][2] * z + rows[3][3]);
  };
  CHECK(std::fabs(up_of(level, 0)) < 1e-5f);
  CHECK(std::fabs(up_of(raised, 0) - 0.2f) < 1e-5f);
  // The edges bound just what that picture shows.
  for (int k = -100; k <= 100; ++k) {
    const auto z = float(k);
    const float up = up_of(raised, z);
    if (std::fabs(std::fabs(up) - 1) < 0.01f) continue;
    bool inside = true;
    for (int e = 0; e < 4; ++e)
      inside = inside && 100 * edges[e][0] + z * edges[e][2] - edges[e][3] > 0;
    CHECK(inside == (std::fabs(up) < 1));
  }
}

TEST(a_lights_record_carries_its_place_its_radius_and_its_colour) {
  br::Material wall;
  wall.stages = {pictured()};
  const float at[3] = {10, 20, 30};
  const float colour[3] = {1, 0.75f, 0};
  const ba::StageRecord r = ba::fill_light_pass(wall, 0, at, 200, colour);
  CHECK(r.light == 1 && r.layers[0].coords == 6);
  CHECK(r.layers[0].s_axis[0] == 10 && r.layers[0].s_axis[1] == 20);
  CHECK(r.layers[0].s_axis[2] == 30 && r.layers[0].s_axis[3] == 200);
  CHECK(r.add[0] == 255 && r.add[1] == 191.25f && r.add[2] == 0 && r.add[3] == 255);
  CHECK(r.sign[0] == 0 && r.sign[3] == 0 && r.alpha_test == 0 && r.combine == 0);
}

}  // namespace
