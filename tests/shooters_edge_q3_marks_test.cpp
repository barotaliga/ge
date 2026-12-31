// games/shooters_edge/games/q3/client/q3_marks.hpp: a mark's colour through its life, the shadow
// under a figure by how near the floor is, and on the fixture set a frame's marks as meshes: a
// burst stamps its mark once on the wall it struck, the mark is kept after the burst is gone, dims
// in its last second and is let go; a frame held still stamps nothing twice; the oldest pieces make
// way; a shadow lies under a figure and under nothing that stands too high.
//
// ge:summary Tests for Quake III's wall marks and shadows: colour by age, stamps kept, shadows
// ge:keywords test q3 q3-marks mark-colour stamp kept fade shadow blob-shadow pellet-dent
// ge:skill render shooter testing
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "bsp/app/material_draw.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/q3/client/q3_marks.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge_q3_stage.hpp"

namespace {

namespace gc = ge::classic;
namespace ba = ge::bsp::app;
namespace br = ge::bsp;
namespace ca = ge::classic::app;
namespace sc = shooters_edge::client;
using ge::shooter::Vec3f;
using q3_stage::Stage;

bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }

constexpr std::array<float, 3> kWhite{1, 1, 1};

// A mesh's area, its triangles summed.
float area_of(const ba::PlacedMesh& mesh) {
  float area = 0;
  for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
    const ba::SceneVertex& a = mesh.vertices[mesh.indices[i]];
    const ba::SceneVertex& b = mesh.vertices[mesh.indices[i + 1]];
    const ba::SceneVertex& c = mesh.vertices[mesh.indices[i + 2]];
    const Vec3f ab{b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2]};
    const Vec3f ac{c.pos[0] - a.pos[0], c.pos[1] - a.pos[1], c.pos[2] - a.pos[2]};
    area += 0.5f * ge::shooter::length(ge::shooter::cross(ab, ac));
  }
  return area;
}

// The frame's mesh that lies flat on the plane where coordinate `axis` is `where`; null: none.
const ba::PlacedMesh* lying_on(std::span<const ba::PlacedMesh> meshes, int axis, float where) {
  for (const ba::PlacedMesh& mesh : meshes) {
    bool flat = !mesh.vertices.empty();
    for (const ba::SceneVertex& v : mesh.vertices) {
      flat = flat && near(mesh.place.origin[size_t(axis)] + v.pos[axis], where, 0.01f);
    }
    if (flat) return &mesh;
  }
  return nullptr;
}

// A bullet's burst on the hall's south wall (y 0, facing north), on its first frame or a later;
// born at `born_ms` (left out: at the frame's own moment).
sc::Q3Scene burst_at(int32_t ms, bool fresh, int32_t born_ms = INT32_MIN) {
  sc::Q3Scene scene;
  scene.time_ms = ms;
  sc::Q3SceneEffect e;
  e.born_ms = born_ms == INT32_MIN ? ms : born_ms;
  e.kind = sc::Q3EffectKind::burst;
  e.weapon = gc::kQ3Machinegun;
  e.mark = sc::Q3Mark::bullet;
  e.mark_radius = 8;
  e.fresh = fresh;
  e.at = {200, 0, 100};
  e.facing = {0, 1, 0};
  scene.effects.push_back(e);
  return scene;
}

sc::Q3Scene empty_at(int32_t ms) {
  sc::Q3Scene scene;
  scene.time_ms = ms;
  return scene;
}

}  // namespace

TEST(a_mark_keeps_its_colour_for_nine_seconds_and_fades_in_its_tenth) {
  using sc::Q3Mark;
  const auto full = std::array<uint8_t, 4>{255, 255, 255, 255};
  CHECK(sc::q3_mark_colour(Q3Mark::bullet, 0, kWhite) == full);
  CHECK(sc::q3_mark_colour(Q3Mark::burn, 9000, kWhite) == full);
  // A mark that darkens the wall fades by its colour falling, solid to the end.
  CHECK((sc::q3_mark_colour(Q3Mark::hole, 9500, kWhite) ==
         std::array<uint8_t, 4>{127, 127, 127, 255}));
  CHECK((sc::q3_mark_colour(Q3Mark::hole, 10000, kWhite) == std::array<uint8_t, 4>{0, 0, 0, 255}));
  CHECK((sc::q3_mark_colour(Q3Mark::hole, 10001, kWhite) == std::array<uint8_t, 4>{0, 0, 0, 0}));
  CHECK((sc::q3_mark_colour(Q3Mark::hole, -1, kWhite) == std::array<uint8_t, 4>{0, 0, 0, 0}));
  // In its own colour.
  CHECK((sc::q3_mark_colour(Q3Mark::hole, 0, {1, 0.5f, 0}) ==
         std::array<uint8_t, 4>{255, 127, 0, 255}));
  // The plasma's glows, cools to black by its third second, and fades by growing clear.
  CHECK(sc::q3_mark_colour(Q3Mark::energy, 0, kWhite) == full);
  CHECK(sc::q3_mark_colour(Q3Mark::energy, 1300, kWhite) == full);
  CHECK((sc::q3_mark_colour(Q3Mark::energy, 2000, kWhite) ==
         std::array<uint8_t, 4>{150, 150, 150, 255}));
  CHECK((sc::q3_mark_colour(Q3Mark::energy, 3000, kWhite) == std::array<uint8_t, 4>{0, 0, 0, 255}));
  CHECK((sc::q3_mark_colour(Q3Mark::energy, 9500, kWhite) == std::array<uint8_t, 4>{0, 0, 0, 127}));
}

TEST(a_shadow_falls_on_the_floor_in_reach_darker_the_nearer_it_is) {
  br::Map hall;
  CHECK(Stage::solid_hall(&hall));
  br::BrushTracer world(hall);
  sc::Q3Shadow shadow;
  // Standing: the feet 24 under the figure's place.
  CHECK(sc::q3_shadow_under(world, {100, 64, 24}, &shadow));
  CHECK(near(shadow.at.x, 100) && near(shadow.at.y, 64) && near(shadow.at.z, 0, 0.2f));
  CHECK(near(shadow.facing.z, 1));
  CHECK(near(shadow.dark, 1 - 24.0f / 128.0f, 0.01f));
  // In the air: fainter.
  sc::Q3Shadow high;
  CHECK(sc::q3_shadow_under(world, {100, 64, 100}, &high));
  CHECK(high.dark < shadow.dark && near(high.dark, 1 - 100.0f / 128.0f, 0.01f));
  // Too high, and inside a solid: none.
  CHECK(!sc::q3_shadow_under(world, {100, 64, 140}, &shadow));
  CHECK(!sc::q3_shadow_under(world, {100, 64, -8}, &shadow));
}

TEST(a_burst_stamps_its_mark_once_and_the_mark_outlives_it) {
  Stage stage;
  CHECK(stage.open());
  // No mark before any shot.
  CHECK(lying_on(stage.frame(empty_at(900)).meshes, 1, 0) == nullptr);
  const sc::ThingsDrawn first = stage.frame(burst_at(1000, true));
  const ba::PlacedMesh* mark = lying_on(first.meshes, 1, 0);
  CHECK(mark != nullptr);
  if (mark == nullptr) return;
  // The whole square, 8 to a side's half, on the wall round the place, its picture across it.
  CHECK(near(area_of(*mark), 16.0f * 16.0f, 0.05f));
  const uint32_t points = uint32_t(mark->vertices.size());
  for (const ba::SceneVertex& v : mark->vertices) {
    CHECK(std::fabs(v.pos[0] - 200) <= 8 * std::sqrt(2.0f) + 0.01f);
    CHECK(std::fabs(v.pos[2] - 100) <= 8 * std::sqrt(2.0f) + 0.01f);
    CHECK(v.st[0] >= -1e-3f && v.st[0] <= 1 + 1e-3f && v.st[1] >= -1e-3f && v.st[1] <= 1 + 1e-3f);
    CHECK(v.rgba[0] == 255 && v.rgba[3] == 255);
    CHECK(near(v.nrm[1], 1));
  }
  CHECK(mark->shown == 0);  // in every view of the frame

  // The same moment drawn again (a demo held still): not stamped a second time.
  const sc::ThingsDrawn same = stage.frame(burst_at(1000, true));
  const ba::PlacedMesh* held = lying_on(same.meshes, 1, 0);
  CHECK(held != nullptr && held->vertices.size() == points);
  CHECK(same.meshes.size() == first.meshes.size());
  // Nor in the pictures that follow from the same snapshot, the burst still listed as fresh.
  CHECK(stage.frame(burst_at(1016, true, 1000)).meshes.size() == first.meshes.size());
  CHECK(stage.frame(burst_at(1033, true, 1000)).meshes.size() == first.meshes.size());
  // The burst no longer fresh, then gone: the mark stays, as it was.
  const ba::PlacedMesh* later = lying_on(stage.frame(burst_at(1100, false)).meshes, 1, 0);
  CHECK(later != nullptr && later->vertices.size() == points);
  const ba::PlacedMesh* kept = lying_on(stage.frame(empty_at(6000)).meshes, 1, 0);
  CHECK(kept != nullptr && kept->vertices.size() == points && kept->vertices[0].rgba[0] == 255);
  // Half way through its last second it is half as dark, and after ten seconds it is gone.
  const ba::PlacedMesh* fading = lying_on(stage.frame(empty_at(10500)).meshes, 1, 0);
  CHECK(fading != nullptr && fading->vertices[0].rgba[0] == 127);
  CHECK(lying_on(stage.frame(empty_at(11001)).meshes, 1, 0) == nullptr);
  // A clock run back before a mark was made lets it go too.
  CHECK(lying_on(stage.frame(burst_at(20000, true)).meshes, 1, 0) != nullptr);
  CHECK(lying_on(stage.frame(empty_at(15000)).meshes, 1, 0) == nullptr);
}

TEST(a_rails_hole_is_in_its_shooters_second_colour) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = burst_at(1000, true);
  scene.effects[0].weapon = gc::kQ3Railgun;
  scene.effects[0].mark = sc::Q3Mark::hole;
  scene.effects[0].mark_radius = 24;
  scene.effects[0].colour = {0, 0, 1};
  scene.effects[0].colour2 = {1, 0.5f, 0};
  const sc::ThingsDrawn drawn = stage.frame(scene);
  const ba::PlacedMesh* hole = lying_on(drawn.meshes, 1, 0);
  CHECK(hole != nullptr);
  if (hole == nullptr) return;
  CHECK(hole->vertices[0].rgba[0] == 255 && hole->vertices[0].rgba[1] == 127 &&
        hole->vertices[0].rgba[2] == 0);
  // A burst that names no colours leaves its mark white.
  Stage other;
  CHECK(other.open());
  const sc::ThingsDrawn plain = other.frame(burst_at(1000, true));
  const ba::PlacedMesh* dent = lying_on(plain.meshes, 1, 0);
  CHECK(dent != nullptr);
  if (dent == nullptr) return;
  CHECK(dent->vertices[0].rgba[0] == 255 && dent->vertices[0].rgba[1] == 255 &&
        dent->vertices[0].rgba[2] == 255);
}

TEST(a_burst_in_the_air_or_with_no_mark_stamps_nothing) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = burst_at(1000, true);
  scene.effects[0].mark = sc::Q3Mark::none;
  CHECK(lying_on(stage.frame(scene).meshes, 1, 0) == nullptr);
  // A mark asked for in the middle of the hall, with no wall in its box.
  scene = burst_at(2000, true);
  scene.effects[0].at = {200, 150, 100};
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(lying_on(drawn.meshes, 1, 0) == nullptr && lying_on(drawn.meshes, 1, 150) == nullptr);
}

TEST(a_stain_of_blood_is_kept_as_a_mark_is_and_clears_at_its_end) {
  CHECK((sc::q3_stain_colour(0) == std::array<uint8_t, 4>{255, 255, 255, 255}));
  CHECK((sc::q3_stain_colour(9500) == std::array<uint8_t, 4>{255, 255, 255, 127}));
  CHECK((sc::q3_stain_colour(10001) == std::array<uint8_t, 4>{0, 0, 0, 0}));
  CHECK((sc::q3_stain_colour(-1) == std::array<uint8_t, 4>{0, 0, 0, 0}));

  Stage stage;
  CHECK(stage.open());
  sc::Q3Marks marks;
  marks.read(stage.read());
  const sc::Q3ThingSize room = marks.room();
  const ba::MeshRoom most{room.meshes, room.vertices, room.indices, 0};
  // On the side room's floor, beside a burn: a mesh each, the stain's after the burn's.
  marks.stain(stage.map, {600, 200, 0}, {0, 0, 1}, 20, 45, 1000);
  marks.stamp(stage.map, sc::Q3Mark::burn, {700, 200, 0}, {0, 0, 1}, 20, 0, kWhite, 1000);
  ca::Q3MeshList list;
  marks.add(stage.map, nullptr, 2000, {}, {}, list, most);
  CHECK(list.placed().size() == 2);
  const ba::PlacedMesh& stain = list.placed()[1];
  CHECK(stain.material != list.placed()[0].material);
  CHECK(near(area_of(stain), 40.0f * 40.0f, 0.5f));
  for (const ba::SceneVertex& v : stain.vertices) {
    CHECK(std::fabs(v.pos[0] - 600) <= 20 * std::sqrt(2.0f) + 0.01f);
    CHECK(v.rgba[0] == 255 && v.rgba[3] == 255);
  }
  ca::Q3MeshList fading;
  marks.add(stage.map, nullptr, 10500, {}, {}, fading, most);
  CHECK(fading.placed().size() == 2);
  CHECK(fading.placed()[1].vertices[0].rgba[0] == 255);
  CHECK(fading.placed()[1].vertices[0].rgba[3] == 127);
  ca::Q3MeshList gone;
  marks.add(stage.map, nullptr, 11001, {}, {}, gone, most);
  CHECK(gone.placed().empty());
}

TEST(marks_are_kept_up_to_their_room_and_shadows_are_made_anew_each_frame) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Marks marks;
  marks.read(stage.read());
  const sc::Q3ThingSize room = marks.room();
  const ba::MeshRoom most{room.meshes, room.vertices, room.indices, 0};
  br::Map hall;
  CHECK(Stage::solid_hall(&hall));
  br::BrushTracer world(hall);

  // Burns along the floor of the side room, more than the marks' room holds.
  uint32_t most_kept = 0;
  for (int n = 0; n < 200; ++n) {
    const int along = n % 40, row = n / 40;
    marks.stamp(stage.map, sc::Q3Mark::burn,
                {560.0f + float(along) * 7, 80.0f + float(row) * 60, 0}, {0, 0, 1}, 32,
                float(n * 37 % 360), kWhite, 1000 + n);
    CHECK(marks.kept() <= sc::kQ3MarkPieces);
    most_kept = std::max(most_kept, marks.kept());
  }
  CHECK(most_kept > sc::kQ3MarkPieces / 2);
  ca::Q3MeshList list;
  marks.add(stage.map, &world, 2000, {}, {}, list, most);
  CHECK(list.placed().size() == 1);
  CHECK(list.placed()[0].vertices.size() <= room.vertices);
  // A frame with too little room takes none of it.
  ca::Q3MeshList tight;
  marks.add(stage.map, &world, 2000, {}, {}, tight, ba::MeshRoom{1, 8, 12, 0});
  CHECK(tight.placed().empty());

  // Shadows: one under a figure standing in the hall, none under one too high.
  sc::Q3Marks shadows;
  shadows.read(stage.read());
  const sc::Q3Marks::Stands standing[2] = {{{100, 64, 24}, 30}, {{300, 64, 200}, 0}};
  ca::Q3MeshList cast;
  shadows.add(stage.map, &world, 1000, standing, {}, cast, most);
  CHECK(cast.placed().size() == 1);
  const ba::PlacedMesh& shadow = cast.placed()[0];
  CHECK(near(area_of(shadow), 48.0f * 48.0f, 0.5f));
  const auto dark = uint8_t((1 - 24.0f / 128.0f) * 255);
  for (const ba::SceneVertex& v : shadow.vertices) {
    CHECK(near(v.pos[2], 0, 0.01f));
    CHECK(std::fabs(v.pos[0] - 100) <= 24 * std::sqrt(2.0f) + 0.01f);
    CHECK(std::abs(int(v.rgba[0]) - int(dark)) <= 2 && v.rgba[3] == 255);
  }
  CHECK(shadows.kept() == 0);
  // Without a world to stand on, no shadow.
  ca::Q3MeshList none;
  shadows.add(stage.map, nullptr, 1000, standing, {}, none, most);
  CHECK(none.placed().empty());
}

TEST(a_figure_wading_rings_the_surface_and_one_under_or_out_of_the_water_does_not) {
  // A pool whose surface is at height 16 over a floor at -64.
  br::BrushWorld pool;
  pool.models.resize(1);
  const float water_lo[3] = {0, 0, -64}, water_hi[3] = {256, 256, 16};
  const float floor_lo[3] = {0, 0, -80}, floor_hi[3] = {256, 256, -64};
  pool.models[0].push_back(br::box_brush(water_lo, water_hi, gc::kQ3Water));
  pool.models[0].push_back(br::box_brush(floor_lo, floor_hi));
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK_MSG(br::write_brush_world(pool, &bytes, &error, br::Family::v46) &&
                br::read_bsp(bytes, &map, &error),
            error);
  br::BrushTracer world(map);
  Vec3f at;
  // Feet in, head out: the ring lies on the surface over the figure.
  CHECK(sc::q3_wake_on(world, {128, 128, 24}, &at));
  CHECK(near(at.x, 128, 0.01f) && near(at.y, 128, 0.01f) && near(at.z, 16, 0.2f));
  CHECK(!sc::q3_wake_on(world, {128, 128, -20}, &at));  // the head under too
  CHECK(!sc::q3_wake_on(world, {128, 128, 60}, &at));   // the feet out
  CHECK(!sc::q3_wake_on(world, {400, 128, 24}, &at));   // beside the pool

  // Drawn as a flat square 64 units across when its material is read; not when wakes are off.
  Stage stage;
  CHECK(stage.open());
  sc::Q3Marks marks;
  marks.read(stage.read());
  const sc::Q3ThingSize room = marks.room();
  const ba::MeshRoom most{room.meshes, room.vertices, room.indices, 0};
  const sc::Q3Marks::Stands wading[1] = {{{128, 128, 24}, 0}};
  sc::Q3MarksShown only_wakes;
  only_wakes.marks = only_wakes.shadows = false;
  ca::Q3MeshList ringed, still;
  marks.add(map, &world, 1000, wading, only_wakes, ringed, most);
  for (const ba::PlacedMesh& mesh : ringed.placed()) {
    CHECK(mesh.vertices.size() == 4 && near(area_of(mesh), 64.0f * 64.0f, 0.5f));
    for (const ba::SceneVertex& v : mesh.vertices) CHECK(near(v.pos[2], 16, 0.2f));
  }
  only_wakes.wakes = false;
  marks.add(map, &world, 1000, wading, only_wakes, still, most);
  CHECK(still.placed().empty());
}

TEST(marks_switched_off_leave_none_and_hide_those_made) {
  Stage stage;
  CHECK(stage.open());
  CHECK(lying_on(stage.frame(burst_at(1000, true)).meshes, 1, 0) != nullptr);
  // Switched off: the mark made is not drawn, and a new burst stamps none.
  stage.picture.q3fx.marks = false;
  CHECK(lying_on(stage.frame(empty_at(1100)).meshes, 1, 0) == nullptr);
  CHECK(lying_on(stage.frame(burst_at(1200, true)).meshes, 1, 0) == nullptr);
  // Back on: the first is there again, the second never was.
  stage.picture.q3fx.marks = true;
  const ba::PlacedMesh* mark = lying_on(stage.frame(empty_at(1300)).meshes, 1, 0);
  CHECK(mark != nullptr);
  if (mark != nullptr) CHECK(near(area_of(*mark), 16.0f * 16.0f, 0.05f));
}
