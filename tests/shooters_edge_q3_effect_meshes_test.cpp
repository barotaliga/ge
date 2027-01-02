// games/shooters_edge/games/q3/client/q3_effect_meshes.hpp: a strip's side and corners, a picture
// wound to face its eye, a ball of fire's and a puff's size and fade, a line met by a body's box
// and cut at a wall; and on the fixture set a frame's effects as meshes: a ball of fire off its
// wall, a bullet's flash turned to it, blood, a rail's strip, the teleport's flash, a bolt cut at a
// body with its crackle, a pellet's burst kept for its life, smoke behind a rocket, an item growing
// as it comes back, a grenade along the way it left and lying still.
//
// ge:summary Tests for Quake III's effects in the classic picture: shapes, cuts, a frame's meshes
// ge:keywords test q3 q3-effect-meshes strip burst blood rail bolt crackle pellet smoke item-grow
// ge:skill render shooter testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "bsp/app/material_draw.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_effect_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge_q3_stage.hpp"

namespace {

namespace gc = ge::classic;
namespace ba = ge::bsp::app;
namespace sc = shooters_edge::client;
using ge::shooter::Vec3f;
using q3_stage::Stage;
using q3_stage::standing;

bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }
bool near(const Vec3f& a, const Vec3f& b, float within = 1e-3f) {
  return near(a.x, b.x, within) && near(a.y, b.y, within) && near(a.z, b.z, within);
}

// The middle of a mesh's vertices where it stands in the world.
Vec3f middle_of(const ba::PlacedMesh& mesh) {
  Vec3f sum{};
  for (const ba::SceneVertex& v : mesh.vertices) {
    for (int k = 0; k < 3; ++k) {
      const float in_world = mesh.place.origin[size_t(k)] + v.pos[0] * mesh.place.axis[0][k] +
                             v.pos[1] * mesh.place.axis[1][k] + v.pos[2] * mesh.place.axis[2][k];
      (k == 0 ? sum.x : k == 1 ? sum.y : sum.z) += in_world;
    }
  }
  return sum * (1.0f / float(mesh.vertices.size()));
}

// How far a picture's first corner lies from its middle, over the square root of two: half its
// side.
float half_side_of(const ba::PlacedMesh& mesh) {
  const Vec3f mid = middle_of(mesh);
  const ba::SceneVertex& v = mesh.vertices[0];
  return ge::shooter::length(Vec3f{v.pos[0], v.pos[1], v.pos[2]} - mid) / std::sqrt(2.0f);
}

sc::Q3Scene at_time(int32_t ms) {
  sc::Q3Scene scene;
  scene.time_ms = ms;
  return scene;
}

}  // namespace

TEST(a_strip_spreads_square_to_the_lines_of_sight_to_its_ends) {
  const Vec3f from{0, 0, 0}, to{100, 0, 0};
  const Vec3f side = sc::q3_strip_side(from, to, {50, -100, 0});
  CHECK(near(std::fabs(side.z), 1) && near(side.x, 0) && near(side.y, 0));
  // An eye on the strip's own line sees no side of it.
  CHECK(sc::q3_strip_side(from, to, {-40, 0, 0}) == Vec3f{});
  // Turned about its length: a quarter turn lays it flat, a half turn over; what lies along the
  // length stays there.
  const Vec3f up{0, 0, 1};
  CHECK(near(sc::q3_side_turned(up, from, to, 90), {0, -1, 0}));
  CHECK(near(sc::q3_side_turned(up, from, to, 180), {0, 0, -1}));
  CHECK(near(sc::q3_side_turned({1, 0, 1}, from, to, 180), {1, 0, -1}));
  // Its corners: the start's two, then the end's; its picture once every 256 units.
  const std::array<sc::Q3StripCorner, 4> corners = sc::q3_strip(from, {512, 0, 0}, up, 6);
  CHECK(near(corners[0].at, {0, 0, 6}) && near(corners[1].at, {0, 0, -6}));
  CHECK(near(corners[2].at, {512, 0, 6}) && near(corners[3].at, {512, 0, -6}));
  CHECK(near(corners[0].s, 0) && near(corners[3].s, 2));
  CHECK(near(corners[0].t, 0) && near(corners[1].t, 1));
}

TEST(a_picture_is_wound_to_face_its_eye_and_reads_left_to_right) {
  // A material that draws one side alone (a score's digit, a drop of blood) shows the side whose
  // corners turn against the clock.
  ba::SceneEye eye;  // at the middle of the map, looking along +x: +y on its left
  ge::classic::app::Q3MeshList list;
  sc::add_q3_picture(list, eye, {100, 0, 0}, 4, 0, ba::PlacedMesh{});
  const auto placed = list.placed();
  CHECK(placed.size() == 1);
  if (placed.size() != 1) return;
  const ba::PlacedMesh& mesh = placed[0];
  CHECK(mesh.vertices.size() == 4 && mesh.indices.size() == 6);
  const auto at = [&](uint32_t i) {
    const ba::SceneVertex& v = mesh.vertices[i];
    return Vec3f{v.pos[0], v.pos[1], v.pos[2]};
  };
  for (size_t t = 0; t < 2; ++t) {
    const Vec3f a = at(mesh.indices[3 * t]), b = at(mesh.indices[3 * t + 1]),
                c = at(mesh.indices[3 * t + 2]);
    const Vec3f out = ge::shooter::cross(b - a, c - a);
    CHECK(ge::shooter::dot(out, Vec3f{0, 0, 0} - Vec3f{100, 0, 0}) > 0);
  }
  // The picture's left edge (s 0) is on the eye's left, its top (t 0) up.
  for (const ba::SceneVertex& v : mesh.vertices) {
    CHECK((v.st[0] < 0.5f) == (v.pos[1] > 0));
    CHECK((v.st[1] < 0.5f) == (v.pos[2] > 0));
  }
}

TEST(a_ball_of_fire_and_a_puff_grow_as_they_thin) {
  CHECK(near(sc::q3_ball_look(0).radius, 30) && sc::q3_ball_look(0).alpha == 84);
  CHECK(near(sc::q3_ball_look(0.5f).radius, 51) && sc::q3_ball_look(0.5f).alpha == 42);
  CHECK(near(sc::q3_ball_look(1).radius, 72) && sc::q3_ball_look(1).alpha == 0);
  CHECK(near(sc::q3_ball_look(3).radius, 72));
  CHECK(near(sc::q3_puff_look(0, 64).radius, 8) && sc::q3_puff_look(0, 64).alpha == 84);
  CHECK(near(sc::q3_puff_look(1, 64).radius, 72) && sc::q3_puff_look(1, 64).alpha == 0);
  CHECK(near(sc::q3_puff_look(0.5f, 32).radius, 24));
}

TEST(bubbles_line_a_way_under_water_and_rise_as_they_thin) {
  const std::vector<sc::Q3Mote> shot = sc::q3_bubbles_along({0, 0, 0}, {320, 0, 0}, 32, 7);
  CHECK(shot.size() == 10u);  // one a space, the first within the first space
  CHECK(shot[0].at.x == 7 && near(shot[1].at.x - shot[0].at.x, 32));
  for (const sc::Q3Mote& b : shot) {
    CHECK(b.drift.z > 0 && b.drift.z <= 11 && b.drift.x >= -5 && b.drift.x <= 5);
    CHECK(b.life_ms >= 1000 && b.life_ms <= 1250);
  }
  CHECK(sc::q3_bubbles_along({0, 0, 0}, {0, 0, 0}, 8, 1).empty());
  CHECK(sc::q3_bubbles_along({0, 0, 0}, {10000, 0, 0}, 8, 3).size() == 64u);  // at most
  CHECK(sc::q3_bubble_look(0).alpha == 255 && near(sc::q3_bubble_look(0.5f).radius, 3));
  CHECK(sc::q3_bubble_look(1).alpha == 0);
}

TEST(a_rails_rings_wind_round_it_from_20_out_and_drift_away_from_it) {
  const std::vector<sc::Q3Mote> rings = sc::q3_rail_rings({0, 0, 4}, {200, 0, 0});
  CHECK(rings.size() == 20u);  // every other 5-unit step along 200 units
  float turned = 0;
  for (size_t i = 0; i < rings.size(); ++i) {
    const sc::Q3Mote& r = rings[i];
    // 4 out from the line (dropped 4 at the muzzle), 10 apart along it.
    CHECK(near(r.at.x, 20 + 10 * float(i)));
    CHECK(near(std::sqrt(r.at.y * r.at.y + r.at.z * r.at.z), 4));
    CHECK(near(r.drift.x, 0) && near(ge::shooter::length(r.drift), 6));
    CHECK(r.life_ms == 600 + 5 * int32_t(i));
    if (i > 0) {
      const float dot = (r.at.y * rings[i - 1].at.y + r.at.z * rings[i - 1].at.z) / 16;
      turned = dot;
    }
  }
  CHECK(near(turned, 0.9396926f));  // the next ring 20 degrees further round
  CHECK(sc::q3_rail_rings({0, 0, 0}, {0, 0, -4}).empty());
}

TEST(a_plasma_spark_is_flung_mostly_up_and_falls_slower_in_water) {
  float up = 0;
  for (uint32_t seed = 1; seed < 200; ++seed) {
    const sc::Q3Mote spark = sc::q3_plasma_spark({0, 0, 0}, {0, 0, 0}, seed * 7919u, false);
    CHECK(near(spark.at, {2, 2, 2}) && spark.life_ms == 600);
    CHECK(spark.drift.x >= -60.01f && spark.drift.x <= 180.01f);   // ahead
    CHECK(spark.drift.y >= -40.01f && spark.drift.y <= 120.01f);   // to the left
    CHECK(spark.drift.z >= -100.01f && spark.drift.z <= 300.01f);  // up
    up += spark.drift.z;
    const sc::Q3Mote wet = sc::q3_plasma_spark({0, 0, 0}, {0, 0, 0}, seed * 7919u, true);
    CHECK(near(wet.drift, spark.drift * 0.1f, 0.01f));
  }
  CHECK(up / 199 > 50 && up / 199 < 150);
  // Gravity pulls it down 400 t squared.
  const sc::Q3Mote m{{0, 0, 0}, {0, 0, 100}, 600};
  CHECK(near(sc::q3_mote_at(m, 500, true), {0, 0, -50}));
  CHECK(near(sc::q3_mote_at(m, 500, false), {0, 0, 50}));
}

TEST(a_rockets_film_runs_its_frames_over_its_time_and_widens) {
  const sc::Q3FilmFrame first = sc::q3_rocket_film(0);
  CHECK(first.frame == 0 && near(first.half_wide, 20) && near(first.half_tall, 28.1f));
  const sc::Q3FilmFrame middle = sc::q3_rocket_film(700);
  CHECK(middle.frame == 11 && middle.half_wide > first.half_wide);
  const sc::Q3FilmFrame last = sc::q3_rocket_film(1399);
  CHECK(last.frame == sc::kQ3RocketFilmFrames - 1 && near(last.half_tall, 30, 0.01f));
  CHECK(sc::q3_rocket_film(1400).frame == -1 && sc::q3_rocket_film(-1).frame == -1);
}

TEST(a_line_meets_a_bodys_box_where_it_enters_it) {
  const float mins[3] = {-15, -15, -24}, maxs[3] = {15, 15, 32};
  CHECK(near(sc::q3_line_meets_box({-100, 0, 0}, {100, 0, 0}, {}, mins, maxs), 0.425f));
  // Past it, short of it, and beside it along an axis it does not move on.
  CHECK(near(sc::q3_line_meets_box({-100, 40, 0}, {100, 40, 0}, {}, mins, maxs), 1));
  CHECK(near(sc::q3_line_meets_box({-100, 0, 0}, {-50, 0, 0}, {}, mins, maxs), 1));
  CHECK(near(sc::q3_line_meets_box({0, 0, 50}, {0, 0, 90}, {}, mins, maxs), 1));
  // From inside it is met at once; a box stood elsewhere is met there.
  CHECK(near(sc::q3_line_meets_box({0, 0, 0}, {100, 0, 0}, {}, mins, maxs), 0));
  CHECK(near(sc::q3_line_meets_box({0, 0, 0}, {200, 0, 0}, {115, 0, 0}, mins, maxs), 0.5f));
}

TEST(a_line_is_cut_at_the_first_wall_or_the_first_body_not_its_shooters) {
  ge::bsp::Map hall;
  CHECK(Stage::solid_hall(&hall));
  ge::bsp::BrushTracer world(hall);
  sc::Q3Scene scene = at_time(5000);
  const sc::Q3SceneLine line{
      .weapon = gc::kQ3LightningGun, .owner = 0, .from = {100, 100, 100}, .to = {100, -300, 100}};
  // The hall's south wall stands at y 0 and faces north.
  const sc::Q3LineCut wall = sc::q3_line_cut(&world, scene, line);
  CHECK(wall.wall && !wall.body);
  CHECK(near(wall.end, {100, 0, 100}, 0.5f) && near(wall.facing, {0, 1, 0}));
  // No world asked: it runs its length.
  const sc::Q3LineCut free = sc::q3_line_cut(nullptr, scene, line);
  CHECK(!free.wall && !free.body && near(free.end, line.to));
  // The shooter's own body and a dead one let it by; a living other stops it short of the wall.
  sc::Q3SceneFigure own = standing(0, 0, 100);
  own.origin = {100, 100, 100};
  sc::Q3SceneFigure dead = standing(1, 1, 100);
  dead.origin = {100, 70, 100};
  dead.pose.dead = true;
  scene.figures = {own, dead};
  CHECK(sc::q3_line_cut(&world, scene, line).wall);
  sc::Q3SceneFigure other = standing(2, 2, 100);
  other.origin = {100, 50, 100};
  scene.figures.push_back(other);
  const sc::Q3LineCut body = sc::q3_line_cut(&world, scene, line);
  CHECK(body.body && !body.wall);
  CHECK(near(body.end, {100, 65, 100}, 0.01f) && body.facing == Vec3f{});
}

// A map that stores no brushes (Quake's) answers its shots all the same: open air is dry, and a
// line is cut at its walls.
TEST(a_map_without_brushes_is_dry_in_the_open_and_solid_at_its_walls) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bytes, &error));
  ge::bsp::Map map;
  CHECK(ge::bsp::read_bsp(bytes, &map, &error));
  const std::unique_ptr<ge::bsp::Map> solids = sc::q3_effect_solids(map);
  CHECK(solids != nullptr);
  if (solids == nullptr) return;
  CHECK(sc::q3_effect_solids(*solids) == nullptr);  // brushes of its own: none are made
  ge::bsp::BrushTracer world(*solids);
  const ge::bsp::Fixture fixture = ge::bsp::sample_fixture();
  const ge::bsp::FixtureRoom& room = fixture.rooms[0];
  float mid[3];
  for (int k = 0; k < 3; ++k) mid[k] = float(room.min[k] + room.max[k]) / 2;
  CHECK(world.contents(mid) == 0);
  const sc::Q3SceneLine line{.weapon = gc::kQ3LightningGun,
                             .owner = 0,
                             .from = {mid[0], mid[1], mid[2]},
                             .to = {mid[0], mid[1], float(room.min[2]) - 300}};
  const sc::Q3LineCut cut = sc::q3_line_cut(&world, at_time(5000), line);
  CHECK(cut.wall && near(cut.facing, {0, 0, 1}));
}

TEST(a_burst_s_picture_starts_on_the_frame_s_own_clock_however_far_from_the_game_s) {
  // The window's clock 100 s, the game's 5 s: the ball born half a second ago starts its
  // animated picture half a second back on the window's clock, so it plays from its first frame.
  Stage stage;
  CHECK(stage.open());
  stage.own_clock = true;
  stage.eye.seconds = 100;
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back({.kind = sc::Q3EffectKind::burst,
                           .ball = true,
                           .weapon = gc::kQ3RocketLauncher,
                           .born_ms = 4500,
                           .age = 0.5f,
                           .at = {200, 0, 100},
                           .facing = {0, 1, 0}});
  const sc::ThingsDrawn fire = stage.frame(scene);
  CHECK(fire.meshes.size() == size_t{1});
  const float from = fire.meshes[0].clock_from;
  CHECK(from <= 99.5f + 1e-3f && from >= 99.5f - 0.0641f);
}

TEST(a_burst_is_a_ball_of_fire_off_its_wall_or_a_model_turned_to_it) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back({.kind = sc::Q3EffectKind::burst,
                           .ball = true,
                           .weapon = gc::kQ3RocketLauncher,
                           .born_ms = 4500,
                           .age = 0.5f,
                           .at = {200, 0, 100},
                           .facing = {0, 1, 0}});
  const sc::ThingsDrawn fire = stage.frame(scene);
  CHECK(fire.meshes.size() == size_t{1});
  const ba::PlacedMesh& ball = fire.meshes[0];
  CHECK(ball.vertices.size() == size_t{4} && ball.indices.size() == size_t{6});
  CHECK(near(middle_of(ball), {200, 16, 100}, 0.01f));
  CHECK(near(half_side_of(ball), 51, 0.01f));
  CHECK(ball.vertices[0].rgba[3] == 42 && ball.vertices[0].rgba[0] == 255);
  // Its material's clock starts when it was born or up to 63 ms before.
  CHECK(ball.clock_from <= 4.5f + 1e-4f && ball.clock_from >= 4.5f - 0.0631f);
  // The same frame drawn again is the same picture.
  const Vec3f first{ball.vertices[0].pos[0], ball.vertices[0].pos[1], ball.vertices[0].pos[2]};
  const sc::ThingsDrawn again = stage.frame(scene);
  const ba::SceneVertex& v = again.meshes[0].vertices[0];
  CHECK(near(first, {v.pos[0], v.pos[1], v.pos[2]}));

  // A bullet's flash is a model at the place, its forward the wall's own way.
  scene.effects[0] = {.kind = sc::Q3EffectKind::burst,
                      .weapon = gc::kQ3Machinegun,
                      .age = 0.25f,
                      .at = {200, 0, 100},
                      .facing = {0, 1, 0}};
  const sc::ThingsDrawn flash = stage.frame(scene);
  CHECK(flash.meshes.size() == size_t{1});
  CHECK(flash.meshes[0].vertices.size() > size_t{4});
  CHECK(near(flash.meshes[0].place.origin[1], 0) && near(flash.meshes[0].place.axis[0][1], 1));
  const uint32_t bullet = flash.meshes[0].material;
  // The rail's and the plasma's are the ring, each by its own material; the lightning gun's
  // burst is its light alone.
  scene.effects[0].weapon = gc::kQ3Railgun;
  const uint32_t rail = stage.frame(scene).meshes[0].material;
  scene.effects[0].weapon = gc::kQ3PlasmaGun;
  const uint32_t plasma = stage.frame(scene).meshes[0].material;
  CHECK(rail != plasma && rail != bullet);
  scene.effects[0].weapon = gc::kQ3LightningGun;
  CHECK(stage.frame(scene).meshes.empty());
}

TEST(blood_a_rail_and_a_teleport_flash_are_drawn_where_the_scene_has_them) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back({.kind = sc::Q3EffectKind::blood, .age = 0.2f, .at = {200, 100, 60}});
  const sc::ThingsDrawn blood = stage.frame(scene);
  CHECK(blood.meshes.size() == size_t{1});
  CHECK(near(middle_of(blood.meshes[0]), {200, 100, 60}, 0.01f));
  CHECK(near(half_side_of(blood.meshes[0]), 24, 0.01f));
  // The viewer's own blood is not in the view from its own eyes; another's beside it is.
  sc::Q3Scene struck = at_time(5000);
  sc::Q3SceneFigure self = standing(3, 0, 100);
  self.own = true;
  self.client = 3;
  struck.figures.push_back(self);
  const size_t unhurt = stage.frame(struck).meshes.size();
  struck.effects.push_back(
      {.kind = sc::Q3EffectKind::blood, .owner = 3, .age = 0.2f, .at = {200, 100, 60}});
  CHECK(stage.frame(struck).meshes.size() == unhurt);
  struck.effects[0].owner = 4;
  CHECK(stage.frame(struck).meshes.size() == unhurt + 1);

  // A rail's strip runs from where it ended back to the muzzle, lower than the shot went, in a
  // colour that falls with its life; the first corner is drawn at a quarter of it.
  scene.effects[0] = {.kind = sc::Q3EffectKind::rail,
                      .weapon = gc::kQ3Railgun,
                      .owner = 0,
                      .colour = {0, 0, 1},
                      .age = 0.5f,
                      .at = {100, 100, 100},
                      .to = {100, 356, 100}};
  const sc::ThingsDrawn rail = stage.frame(scene);
  CHECK(rail.meshes.size() == size_t{1});
  const std::span<const ba::SceneVertex> strip = rail.meshes[0].vertices;
  CHECK(strip.size() == size_t{4});
  CHECK(near((strip[0].pos[1] + strip[1].pos[1]) * 0.5f, 356, 0.01f));
  CHECK(near((strip[2].pos[1] + strip[3].pos[1]) * 0.5f, 100, 0.01f));
  CHECK(near((strip[0].pos[2] + strip[1].pos[2]) * 0.5f, 92, 0.01f));
  CHECK(near((strip[2].pos[2] + strip[3].pos[2]) * 0.5f, 88, 0.01f));
  const Vec3f across = Vec3f{strip[0].pos[0], strip[0].pos[1], strip[0].pos[2]} -
                       Vec3f{strip[1].pos[0], strip[1].pos[1], strip[1].pos[2]};
  CHECK(near(ge::shooter::length(across), 12, 0.01f));
  CHECK(near(strip[2].st[0], 1) && near(strip[1].st[1], 1));
  CHECK(strip[1].rgba[2] == 95 && strip[0].rgba[2] == 23 && strip[1].rgba[3] == 127);
  CHECK(strip[1].rgba[0] == 0 && strip[1].rgba[1] == 0);
  // Another shooter's is in that shooter's colour.
  scene.effects[0].colour = {1, 0.5f, 0};
  const sc::ThingsDrawn orange = stage.frame(scene);
  CHECK(orange.meshes[0].vertices[1].rgba[0] == 95 && orange.meshes[0].vertices[1].rgba[1] == 47 &&
        orange.meshes[0].vertices[1].rgba[2] == 0);

  // The teleport's model stands 24 units under the place and fades with its colour.
  scene.effects[0] = {
      .kind = sc::Q3EffectKind::flash, .born_ms = 4625, .age = 0.75f, .at = {300, 200, 24}};
  const sc::ThingsDrawn flash = stage.frame(scene);
  CHECK(flash.meshes.size() == size_t{1});
  CHECK(near(flash.meshes[0].place.origin[2], 0) && near(flash.meshes[0].place.origin[0], 300));
  CHECK(flash.meshes[0].colour[0] == 63 && flash.meshes[0].colour[3] == 63);
  CHECK(near(flash.meshes[0].clock_from, 5.0f - 0.375f));
}

TEST(a_tracer_is_a_strip_along_its_streak_as_wide_as_asked) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back(
      {.kind = sc::Q3EffectKind::tracer, .width = 1, .at = {100, 100, 100}, .to = {100, 200, 100}});
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.meshes.size() == size_t{1});
  const std::span<const ba::SceneVertex> strip = drawn.meshes[0].vertices;
  CHECK(strip.size() == size_t{4});
  CHECK(near((strip[0].pos[1] + strip[1].pos[1]) * 0.5f, 100, 0.01f));
  CHECK(near((strip[2].pos[1] + strip[3].pos[1]) * 0.5f, 200, 0.01f));
  const Vec3f across = Vec3f{strip[0].pos[0], strip[0].pos[1], strip[0].pos[2]} -
                       Vec3f{strip[1].pos[0], strip[1].pos[1], strip[1].pos[2]};
  CHECK(near(ge::shooter::length(across), 2, 0.01f));
  CHECK(strip[0].rgba[0] == 255 && strip[3].rgba[3] == 255);
}

TEST(a_bolt_runs_from_the_weapon_in_the_hands_to_what_it_struck) {
  Stage stage;
  stage.walled = true;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  // Fired by someone the frame does not show, down the hall into its south wall.
  scene.lines.push_back(
      {.weapon = gc::kQ3LightningGun, .owner = 5, .from = {100, 100, 100}, .to = {100, -300, 100}});
  const sc::ThingsDrawn struck = stage.frame(scene);
  // Four strips as one mesh, and the crackle sixteen units short of the wall.
  CHECK(struck.meshes.size() == size_t{2});
  const ba::PlacedMesh& bolt = struck.meshes[0];
  CHECK(bolt.vertices.size() == size_t{16} && bolt.indices.size() == size_t{24});
  CHECK(near(bolt.vertices[0].pos[1], 100) && near(bolt.vertices[2].pos[1], 0, 0.5f));
  for (size_t n = 0; n < 4; ++n) {
    const ba::SceneVertex& a = bolt.vertices[4 * n];
    const ba::SceneVertex& b = bolt.vertices[4 * n + 1];
    CHECK(near(ge::shooter::length(Vec3f{a.pos[0], a.pos[1], a.pos[2]} -
                                   Vec3f{b.pos[0], b.pos[1], b.pos[2]}),
               16, 0.01f));
  }
  // An eighth of a turn from one strip to the next.
  const auto side_of = [&](size_t n) {
    const ba::SceneVertex& a = bolt.vertices[4 * n];
    const ba::SceneVertex& b = bolt.vertices[4 * n + 1];
    return (Vec3f{a.pos[0], a.pos[1], a.pos[2]} - Vec3f{b.pos[0], b.pos[1], b.pos[2]}) *
           (1 / 16.0f);
  };
  CHECK(near(ge::shooter::dot(side_of(0), side_of(1)), std::sqrt(0.5f), 0.01f));
  CHECK(near(ge::shooter::dot(side_of(0), side_of(2)), 0, 0.01f));
  CHECK(near(struck.meshes[1].place.origin[1], 16, 0.5f));

  // Into the open hall it strikes nothing: no crackle.
  scene.lines[0].to = {100, 300, 100};
  CHECK(stage.frame(scene).meshes.size() == size_t{1});
  // Told as cut short (a lent gun's, by its own rules' trace), it crackles where it ends.
  scene.lines[0].struck = true;
  CHECK(stage.frame(scene).meshes.size() == size_t{2});
  scene.lines[0].struck = false;

  // With the shooter in the frame holding the gun, the bolt leaves the gun's muzzle, not the
  // line's own start, and passes its shooter's body by.
  sc::Q3SceneFigure shooter = standing(5, 0, 100);
  shooter.client = 5;
  shooter.origin = {100, 100, 76};
  shooter.weapon = gc::kQ3LightningGun;
  shooter.firing = true;
  stage.names = {"sarge", "", "", "", "", "sarge"};
  stage.skins = {"", "", "", "", "", ""};
  stage.fx.q3_figures = stage.names;
  stage.fx.q3_skins = stage.skins;
  scene.figures.push_back(shooter);
  const sc::ThingsDrawn held = stage.frame(scene);
  const ba::PlacedMesh* from_gun = nullptr;
  for (const ba::PlacedMesh& mesh : held.meshes) {
    if (mesh.vertices.size() == size_t{16}) from_gun = &mesh;
  }
  CHECK(from_gun != nullptr);
  if (from_gun != nullptr) {
    const Vec3f start = (Vec3f{from_gun->vertices[0].pos[0], from_gun->vertices[0].pos[1],
                               from_gun->vertices[0].pos[2]} +
                         Vec3f{from_gun->vertices[1].pos[0], from_gun->vertices[1].pos[1],
                               from_gun->vertices[1].pos[2]}) *
                        0.5f;
    CHECK(!near(start, {100, 100, 100}, 1.0f));
    CHECK(ge::shooter::length(start - Vec3f{100, 100, 100}) < 48);
    CHECK(near(from_gun->vertices[2].pos[1], 300, 12.0f));
  }
}

TEST(a_laser_is_a_red_six_sided_tube_added_in_white_and_a_hook_line_is_not_cut) {
  Stage stage;
  stage.walled = true;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.beams.push_back({.entity = 30, .from = {100, 100, 100}, .to = {100, -300, 100}});
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.meshes.size() == size_t{1});
  const ba::PlacedMesh& tube = drawn.meshes[0];
  CHECK(tube.vertices.size() == size_t{24} && tube.indices.size() == size_t{36});
  CHECK(tube.colour[0] == 255 && tube.colour[1] == 0 && tube.colour[2] == 0);
  // Four units round the line, its whole length: the wall it would reach is not asked.
  for (const ba::SceneVertex& v : tube.vertices) {
    CHECK(near(std::hypot(v.pos[0] - 100, v.pos[2] - 100), 4, 0.01f));
    CHECK(near(v.pos[1], 100) || near(v.pos[1], -300));
  }
  const ge::bsp::Material& m = stage.scene.materials[tube.material].material;
  CHECK(m.stages.size() == size_t{1} && m.stages[0].src == ge::bsp::Factor::one &&
        m.stages[0].dst == ge::bsp::Factor::one);

  // A hook's line runs end to end through the wall: a bolt, no crackle.
  scene.beams.clear();
  scene.lines.push_back({.weapon = gc::kQ3GrapplingHook,
                         .owner = 5,
                         .from = {100, 100, 100},
                         .to = {100, -300, 100}});
  const sc::ThingsDrawn hook = stage.frame(scene);
  CHECK(hook.meshes.size() == size_t{1} && hook.meshes[0].vertices.size() == size_t{16});
  CHECK(near(hook.meshes[0].vertices[2].pos[1], -300, 0.5f));
}

TEST(a_jump_pads_puff_stands_one_size_and_thins_over_a_second) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back(
      {.kind = sc::Q3EffectKind::pad_puff, .fresh = true, .born_ms = 5000, .at = {300, 300, 0}});
  const sc::ThingsDrawn thrown = stage.frame(scene);
  CHECK(thrown.meshes.size() == size_t{1});
  CHECK(near(middle_of(thrown.meshes[0]), {300, 300, 0}, 0.01f));
  CHECK(near(half_side_of(thrown.meshes[0]), 32, 0.01f));
  CHECK(thrown.meshes[0].colour[3] == 84);
  // Half a second on, as large and half as thick; gone at the second.
  const sc::ThingsDrawn half = stage.frame(at_time(5500));
  CHECK(half.meshes.size() == size_t{1} && near(half_side_of(half.meshes[0]), 32, 0.01f));
  CHECK(half.meshes[0].colour[3] == 42);
  CHECK(stage.frame(at_time(6000)).meshes.empty());
}

TEST(a_figure_running_under_haste_leaves_a_puff_at_its_feet_every_tenth_of_a_second) {
  Stage stage;
  CHECK(stage.open());
  const auto with_runner = [](int32_t ms, bool haste, int32_t legs) {
    sc::Q3Scene scene = at_time(ms);
    sc::Q3SceneFigure runner = standing(4, 0, 300);
    runner.pose.haste = haste;
    runner.pose.legs_anim = legs;
    scene.figures.push_back(runner);
    return scene;
  };
  // The puffs: meshes about the runner's feet (16 under its place) no wider than a puff grows.
  const auto puffs = [](const sc::ThingsDrawn& drawn) {
    std::vector<float> sizes;
    for (const ba::PlacedMesh& m : drawn.meshes)
      if (near(middle_of(m), {300, 64, 8}, 0.01f) && half_side_of(m) <= 16.01f)
        sizes.push_back(half_side_of(m));
    std::sort(sizes.begin(), sizes.end());
    return sizes;
  };
  const std::vector<float> first = puffs(stage.frame(with_runner(5000, true, gc::kQ3LegsRun)));
  CHECK(first.size() == 1 && near(first[0], 8, 0.01f));
  CHECK(puffs(stage.frame(with_runner(5050, true, gc::kQ3LegsRun))).size() == 1);
  // A tenth of a second on, a new one, the first wider as it clears.
  const std::vector<float> two =
      puffs(stage.frame(with_runner(5100, true, gc::kQ3LegsBack | gc::kQ3AnimToggle)));
  CHECK(two.size() == 2 && near(two[0], 8, 0.01f) && near(two[1], 9.6f, 0.01f));
  // Standing, or running without haste: no more; the last thin away at half a second.
  CHECK(puffs(stage.frame(with_runner(5200, true, gc::kQ3LegsIdle))).size() == 2);
  CHECK(puffs(stage.frame(with_runner(5300, false, gc::kQ3LegsRun))).size() == 2);
  CHECK(puffs(stage.frame(with_runner(5650, false, gc::kQ3LegsRun))).empty());
}

TEST(a_pellets_burst_is_kept_for_its_life_though_the_scene_lists_it_once) {
  Stage stage;
  stage.walled = true;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  // The shot the pellets are of, new this frame.
  const auto shot = [](int32_t born_ms) {
    return sc::Q3SceneEffect{.kind = sc::Q3EffectKind::spread,
                             .fresh = true,
                             .weapon = gc::kQ3Shotgun,
                             .owner = 5,
                             .born_ms = born_ms,
                             .at = {100, 100, 100}};
  };
  scene.effects.push_back(shot(5000));
  scene.lines.push_back(
      {.weapon = gc::kQ3Shotgun, .owner = 5, .from = {100, 100, 100}, .to = {100, -300, 100}});
  // One that ends in the air leaves nothing.
  scene.lines.push_back(
      {.weapon = gc::kQ3Shotgun, .owner = 5, .from = {100, 100, 100}, .to = {160, 100, 100}});
  const sc::ThingsDrawn fired = stage.frame(scene);
  CHECK(fired.meshes.size() == size_t{1});
  CHECK(near(fired.meshes[0].place.origin[1], 0, 0.5f));
  CHECK(near(fired.meshes[0].place.axis[0][1], 1));
  const uint32_t burst = fired.meshes[0].material;
  // The frames after, with no line listed: there until its six tenths of a second are up.
  CHECK(stage.frame(at_time(5300)).meshes.size() == size_t{1});
  CHECK(stage.frame(at_time(5599)).meshes.size() == size_t{1});
  CHECK(stage.frame(at_time(5600)).meshes.empty());

  // On a body it is blood, for half a second.
  sc::Q3Scene bled = at_time(7000);
  bled.effects.push_back(shot(7000));
  bled.lines.push_back(scene.lines[0]);
  sc::Q3SceneFigure other = standing(2, 0, 100);
  other.origin = {100, 50, 100};
  bled.figures.push_back(other);
  const size_t figure_alone = 3;
  const sc::ThingsDrawn hit = stage.frame(bled);
  CHECK(hit.meshes.size() == figure_alone + 1);
  const ba::PlacedMesh& blood = hit.meshes.back();
  CHECK(blood.vertices.size() == size_t{4} && blood.material != burst);
  CHECK(near(middle_of(blood), {100, 65, 100}, 0.01f));
  CHECK(stage.frame(at_time(7499)).meshes.size() == size_t{1});
  CHECK(stage.frame(at_time(7500)).meshes.empty());
}

TEST(with_the_shared_trails_on_a_rocket_leaves_no_smoke_of_the_games_own) {
  Stage stage;
  CHECK(stage.open());
  stage.picture.ce.trails = true;  // the window's effects draw its smoke
  const auto flying = [](int32_t ms, float x) {
    sc::Q3Scene scene = at_time(ms);
    scene.shots.push_back({.entity = 60,
                           .weapon = gc::kQ3RocketLauncher,
                           .origin = {x, 200, 120},
                           .velocity = {900, 0, 0},
                           .launch = {900, 0, 0}});
    return scene;
  };
  CHECK(stage.frame(flying(5000, 100)).meshes.size() == size_t{1});
  CHECK(stage.frame(flying(5100, 190)).meshes.size() == size_t{1});  // the rocket alone
}

TEST(a_rocket_and_a_grenade_in_flight_leave_smoke_behind_them) {
  Stage stage;
  CHECK(stage.open());
  const auto flying = [](int32_t ms, int32_t weapon, float x) {
    sc::Q3Scene scene = at_time(ms);
    scene.shots.push_back({.entity = 60,
                           .weapon = weapon,
                           .origin = {x, 200, 120},
                           .velocity = {900, 0, 0},
                           .launch = {900, 0, 0}});
    return scene;
  };
  // First seen: the rocket alone. A tenth of a second on: a puff for each twentieth, where the
  // rocket was then.
  CHECK(stage.frame(flying(5000, gc::kQ3RocketLauncher, 100)).meshes.size() == size_t{1});
  const sc::ThingsDrawn trailed = stage.frame(flying(5100, gc::kQ3RocketLauncher, 190));
  CHECK(trailed.meshes.size() == size_t{3});
  const ba::PlacedMesh& older = trailed.meshes[1];
  const ba::PlacedMesh& newer = trailed.meshes[2];
  CHECK(older.vertices.size() == size_t{4});
  CHECK(near(middle_of(older), {145, 200, 120}, 0.01f));
  CHECK(near(middle_of(newer), {190, 200, 120}, 0.01f));
  // Each grows from 8 units to 72 over two seconds as it thins from a third solid.
  CHECK(near(half_side_of(newer), 8, 0.01f) && newer.vertices[0].rgba[3] == 84);
  CHECK(near(half_side_of(older), 8 + 64 * 0.025f, 0.01f) && older.vertices[0].rgba[3] == 82);
  CHECK(near(older.clock_from, 5.05f));
  // The rocket gone, its smoke stays out its life.
  CHECK(stage.frame(at_time(6000)).meshes.size() == size_t{2});
  CHECK(stage.frame(at_time(7075)).meshes.size() == size_t{1});
  CHECK(stage.frame(at_time(7100)).meshes.empty());

  // A grenade's puffs end half as large in seven tenths of a second; lying still it leaves none.
  Stage lobbed;
  CHECK(lobbed.open());
  lobbed.frame(flying(5000, gc::kQ3GrenadeLauncher, 100));
  const sc::ThingsDrawn arc = lobbed.frame(flying(5050, gc::kQ3GrenadeLauncher, 145));
  CHECK(arc.meshes.size() == size_t{2});
  sc::Q3Scene still = flying(5400, gc::kQ3GrenadeLauncher, 300);
  still.shots[0].resting = true;
  still.shots[0].velocity = {};
  const sc::ThingsDrawn rest = lobbed.frame(still);
  CHECK(rest.meshes.size() == size_t{2});
  CHECK(near(half_side_of(rest.meshes[1]), 8 + 32 * 0.5f, 0.01f));
  CHECK(lobbed.frame(at_time(5750)).meshes.empty());

  // An eye that stands in a puff does not see it.
  Stage inside;
  CHECK(inside.open());
  inside.eye.eye[0] = 190, inside.eye.eye[1] = 200, inside.eye.eye[2] = 120;
  inside.frame(flying(5050, gc::kQ3RocketLauncher, 190));
  // The rocket alone: its one puff is 45 units off, and a rocket's is not seen within 64.
  CHECK(inside.frame(flying(5100, gc::kQ3RocketLauncher, 235)).meshes.size() == size_t{1});
}

TEST(an_item_grows_as_it_comes_back_and_a_grenade_keeps_the_way_it_left) {
  Stage stage;
  CHECK(stage.open());
  const int32_t rocket_gun = gc::q3_find_item(gc::kQ3ItemWeapon, gc::kQ3RocketLauncher);
  const auto forward_of = [&](int32_t back_ms) {
    sc::Q3Scene scene = at_time(5000);
    scene.items.push_back(
        {.entity = 41, .item = rocket_gun, .origin = {200, 64, 16}, .back_ms = back_ms});
    const sc::ThingsDrawn drawn = stage.frame(scene);
    const float* a = drawn.meshes[0].place.axis[0];
    return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  };
  // A weapon lying about is half as large again; back for half a second, it is half grown.
  CHECK(near(forward_of(-1), 1.5f));
  CHECK(near(forward_of(500), 0.75f));
  CHECK(near(forward_of(1000), 1.5f) && near(forward_of(60000), 1.5f));

  // A shot's nose keeps the way it left while its flight bends; at rest it stands on end.
  sc::Q3Scene scene = at_time(5000);
  scene.shots.push_back({.entity = 60,
                         .weapon = gc::kQ3RocketLauncher,
                         .origin = {96, 96, 40},
                         .velocity = {0, 0, -400},
                         .launch = {0, 700, 0}});
  const ba::PlacedMesh along = stage.frame(scene).meshes[0];
  CHECK(near(along.place.axis[0][1], 1) && near(along.place.axis[0][2], 0));
  scene.shots[0].resting = true;
  const ba::PlacedMesh rest = stage.frame(scene).meshes[0];
  CHECK(near(rest.place.axis[0][2], 1));
}

TEST(blood_and_pieces_are_left_out_by_the_players_switches) {
  const Vec3f from{256, 192, 60};
  const auto burst = [&](bool blood, bool gibs) {
    Stage stage;
    stage.walled = true;
    CHECK(stage.open());
    stage.picture.q3fx.blood = blood;
    stage.picture.q3fx.gibs = gibs;
    sc::Q3Scene scene = at_time(5000);
    scene.effects.push_back({.kind = sc::Q3EffectKind::gibs, .fresh = true, .at = from});
    scene.effects.push_back(
        {.kind = sc::Q3EffectKind::blood, .owner = 3, .age = 0.2f, .at = {200, 100, 60}});
    return stage.frame(scene).meshes.size();
  };
  // The fixture holds four of the pieces' models, the head (skull or brain) among them.
  CHECK(burst(true, true) == size_t{5});
  CHECK(burst(true, false) == size_t{2});  // the head alone, and the blood
  CHECK(burst(false, true) == size_t{0});  // no blood: no pieces either
  CHECK(burst(false, false) == size_t{0});

  // cl_gibfilter: no piece at all, the head too; the blood of a hit stays.
  Stage hidden;
  hidden.walled = true;
  CHECK(hidden.open());
  hidden.picture.gib_filter = true;
  sc::Q3Scene one = at_time(5000);
  one.effects.push_back({.kind = sc::Q3EffectKind::gibs, .fresh = true, .at = from});
  CHECK(hidden.frame(one).meshes.empty());
  one.effects[0] = {.kind = sc::Q3EffectKind::blood, .owner = 3, .age = 0.2f, .at = {200, 100, 60}};
  CHECK(hidden.frame(one).meshes.size() == size_t{1});

  // Switched off mid-flight: what was thrown is gone with its drips.
  Stage stage;
  stage.walled = true;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back({.kind = sc::Q3EffectKind::gibs, .fresh = true, .at = from});
  CHECK(stage.frame(scene).meshes.size() == size_t{4});
  scene.time_ms = 5100;
  scene.effects[0].fresh = false;
  CHECK(stage.frame(scene).meshes.size() > size_t{4});
  stage.picture.q3fx.blood = false;
  CHECK(stage.frame(scene).meshes.empty());
}

TEST(a_shot_throws_shells_that_lie_for_the_players_time) {
  Stage stage;
  stage.walled = true;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  sc::Q3SceneFigure shooter = q3_stage::standing(1, 0, 100);
  shooter.weapon = gc::kQ3Shotgun;
  scene.figures.push_back(shooter);
  const size_t bare = stage.frame(scene).meshes.size();
  scene.time_ms = 5050;
  scene.figures[0].fired_ms = 0;  // the shot is new to this scene
  const size_t fired = stage.frame(scene).meshes.size();
  CHECK(fired >= bare + 2);  // its two shells (and what the shot itself shows)
  CHECK(stage.frame(scene).meshes.size() == fired);  // the same scene again throws no more
  // The shotgun's smoke hangs ahead of the muzzle, one size, thinning as it rises: for nine
  // tenths of a second in the classic look, for a breath in the modern one (this stage's).
  scene.figures[0].fired_ms = 250;
  scene.time_ms = 5300;
  CHECK(stage.frame(scene).meshes.size() == bare + 3);
  scene.figures[0].fired_ms = 400;
  scene.time_ms = 5450;
  CHECK(stage.frame(scene).meshes.size() == bare + 2);
  CHECK(sc::q3_muzzle_smoke_look(0.0f, false).radius ==
        sc::q3_muzzle_smoke_look(0.9f, false).radius);
  CHECK(sc::q3_muzzle_smoke_look(0.5f, false).alpha < sc::q3_muzzle_smoke_look(0.0f, false).alpha);
  CHECK(sc::q3_muzzle_smoke_look(1.0f, false).alpha == 0);
  CHECK(sc::q3_muzzle_smoke_look(0.0f, true).alpha < sc::q3_muzzle_smoke_look(0.5f, false).alpha);
  CHECK(sc::q3_muzzle_smoke_at({1, 2, 3}, 500).z == 7.0f);
  // Long after the flash the shells still lie; after four times the player's time they are gone.
  scene.figures[0].fired_ms = 1000;
  scene.time_ms = 6050;
  CHECK(stage.frame(scene).meshes.size() == bare + 2);
  scene.time_ms = 5050 + 4 * 2500;
  scene.figures[0].fired_ms = 10000;
  CHECK(stage.frame(scene).meshes.size() == bare);
  // The player's time at 0: none are thrown.
  stage.picture.q3fx.shells_ms = 0;
  scene.time_ms += 50;
  scene.figures[0].fired_ms = 0;
  const size_t dry = stage.frame(scene).meshes.size();
  scene.figures[0].fired_ms = 1000;
  scene.time_ms += 1000;
  CHECK(stage.frame(scene).meshes.size() == bare);
  CHECK(dry == fired - 2);
}

TEST(a_body_burst_apart_throws_pieces_that_fly_drip_and_are_gone) {
  Stage stage;
  stage.walled = true;
  stage.picture.blood_gibs = 0;  // the burst's own blood (r_blood_gibs) counted apart
  CHECK(stage.open());
  const Vec3f from{256, 192, 60};
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back({.kind = sc::Q3EffectKind::gibs, .fresh = true, .at = from});
  // The fixture holds four of the ten pieces' models: a head, the abdomen and both legs.
  const sc::ThingsDrawn burst = stage.frame(scene);
  CHECK(burst.meshes.size() == size_t{4});
  for (const ba::PlacedMesh& piece : burst.meshes) {
    CHECK(piece.vertices.size() > size_t{4});
    CHECK(near(Vec3f{piece.place.origin[0], piece.place.origin[1], piece.place.origin[2]}, from));
  }
  // Drawn again at the same moment, it is thrown once.
  CHECK(stage.frame(scene).meshes.size() == size_t{4});

  // A tenth of a second on, the burst listed but new no longer: every piece has gone its own
  // way, and each of the ten has dripped once (the drips' clock steps at 5100).
  scene.time_ms = 5100;
  scene.effects[0].fresh = false;
  scene.effects[0].age = 0.02f;
  const sc::ThingsDrawn flown = stage.frame(scene);
  CHECK(flown.meshes.size() == size_t{4 + 10});
  size_t pieces = 0, drips = 0;
  for (const ba::PlacedMesh& mesh : flown.meshes) {
    if (mesh.vertices.size() == 4) {
      ++drips;
      // New: 16 units to a side's half and solid, within a tenth of a second's flight.
      CHECK(near(half_side_of(mesh), 16, 0.01f) && mesh.vertices[0].rgba[3] == 255);
      CHECK(ge::shooter::length(middle_of(mesh) - from) <= 60);
    } else {
      ++pieces;
      const Vec3f at{mesh.place.origin[0], mesh.place.origin[1], mesh.place.origin[2]};
      CHECK(!near(at, from) && ge::shooter::length(at - from) <= 60);
      // Upright, as it was thrown.
      CHECK(near(mesh.place.axis[2][2], 1));
    }
  }
  CHECK(pieces == 4 && drips == 10);
  // A drip half through its two seconds: grown to 26, half clear.
  const sc::ThingsDrawn later = stage.frame(at_time(6100));
  bool half_gone = false;
  for (const ba::PlacedMesh& mesh : later.meshes) {
    half_gone = half_gone || (mesh.vertices.size() == 4 && near(half_side_of(mesh), 26, 0.01f) &&
                              mesh.vertices[0].rgba[3] == 127);
  }
  CHECK(half_gone);

  // They bounce, lie still or fall off the floor's edge; none lasts past eight seconds, and
  // the last drip two more. About every other piece splats as it first strikes, once.
  (void)sc::drawn_sounds().take_once();
  for (int32_t ms = 6200; ms <= 9000; ms += 100) stage.frame(at_time(ms));
  const std::vector<sc::DemoSound> splats = sc::drawn_sounds().take_once();
  CHECK(!splats.empty() && splats.size() < size_t{10});
  for (const sc::DemoSound& splat : splats)
    CHECK(std::string_view(splat.name).starts_with("player/gibimp") &&
          near(splat.origin.z, 0, 2.0f));
  for (const ba::PlacedMesh& mesh : stage.frame(at_time(13100)).meshes) {
    CHECK(mesh.vertices.size() == size_t{4});
  }
  CHECK(stage.frame(at_time(15200)).meshes.empty());

  // A clock that ran back drops what was in flight.
  Stage back;
  back.walled = true;
  back.picture.blood_gibs = 0;
  CHECK(back.open());
  sc::Q3Scene again = at_time(5000);
  again.effects.push_back({.kind = sc::Q3EffectKind::gibs, .fresh = true, .at = from});
  back.frame(again);
  CHECK(back.frame(at_time(5100)).meshes.size() == size_t{14});
  CHECK(back.frame(at_time(5050)).meshes.empty());
}

TEST(a_fresh_effect_listed_in_several_pictures_begins_once) {
  Stage stage;
  stage.walled = true;
  stage.picture.blood_gibs = 0;  // the burst's own blood (r_blood_gibs) counted apart
  CHECK(stage.open());
  // A snapshot at 5000 brought a body burst apart, a score and a shotgun's shot. Pictures are
  // drawn from it at three moments, the first of them before the snapshot's own time, and each
  // lists all three as fresh.
  const auto snapshot = [](int32_t drawn_ms, int32_t born_ms) {
    sc::Q3Scene scene = at_time(drawn_ms);
    scene.effects.push_back(
        {.kind = sc::Q3EffectKind::gibs, .fresh = true, .born_ms = born_ms, .at = {256, 192, 60}});
    scene.effects.push_back({.kind = sc::Q3EffectKind::plum,
                             .fresh = true,
                             .number = 7,
                             .born_ms = born_ms,
                             .at = {200, 100, 50}});
    scene.effects.push_back({.kind = sc::Q3EffectKind::spread,
                             .fresh = true,
                             .weapon = gc::kQ3Shotgun,
                             .owner = 5,
                             .born_ms = born_ms,
                             .at = {100, 100, 100}});
    scene.lines.push_back(
        {.weapon = gc::kQ3Shotgun, .owner = 5, .from = {100, 100, 100}, .to = {100, -300, 100}});
    return scene;
  };
  // Four pieces of the body, the score's one digit, the pellet's burst on the wall.
  const size_t once = stage.frame(snapshot(4990, 5000)).meshes.size();
  CHECK(once >= size_t{4 + 1 + 1});
  CHECK(stage.frame(snapshot(5007, 5000)).meshes.size() == once);
  CHECK(stage.frame(snapshot(5024, 5000)).meshes.size() == once);
  // The next snapshot's are other effects, though they are of the same kinds at the same
  // places: they begin beside the first, which are kept.
  CHECK(stage.frame(snapshot(5040, 5050)).meshes.size() == 2 * once);
  CHECK(stage.frame(snapshot(5057, 5050)).meshes.size() == 2 * once);
}

TEST(the_score_over_a_kill_is_kept_for_four_seconds_a_picture_a_digit) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene = at_time(5000);
  scene.effects.push_back(
      {.kind = sc::Q3EffectKind::plum, .fresh = true, .number = 25, .at = {200, 100, 50}});
  const sc::ThingsDrawn scored = stage.frame(scene);
  CHECK(scored.meshes.size() == size_t{2});
  const ba::PlacedMesh& two = scored.meshes[0];
  const ba::PlacedMesh& five = scored.meshes[1];
  CHECK(two.vertices.size() == size_t{4} && five.vertices.size() == size_t{4});
  CHECK(two.material != five.material);
  CHECK(near(half_side_of(two), 4, 0.01f));
  // New, it stands 10 units over where it was scored, its digits 8 apart, blue from 20 up.
  CHECK(near(middle_of(two).z, 60, 0.01f) && near(middle_of(five).z, 60, 0.01f));
  CHECK(near(ge::shooter::length(middle_of(two) - middle_of(five)), 8, 0.01f));
  CHECK(two.vertices[0].rgba[0] == 0 && two.vertices[0].rgba[2] == 255);
  CHECK(two.vertices[0].rgba[3] == 255);
  CHECK(stage.frame(scene).meshes.size() == size_t{2});
  // The scene need not list it again: it rises for its four seconds and clears at their end.
  const sc::ThingsDrawn risen = stage.frame(at_time(7000));
  CHECK(risen.meshes.size() == size_t{2});
  CHECK(near(middle_of(risen.meshes[0]).z, 110, 0.01f));
  const sc::ThingsDrawn clearing = stage.frame(at_time(8500));
  CHECK(clearing.meshes.size() == size_t{2} && clearing.meshes[0].vertices[0].rgba[3] == 127);
  CHECK(stage.frame(at_time(9000)).meshes.empty());

  // Two scored at once near the same height: the later starts 20 units lower; one scored well
  // above does not.
  sc::Q3Scene both = at_time(10000);
  both.effects.push_back(
      {.kind = sc::Q3EffectKind::plum, .fresh = true, .number = 1, .at = {200, 100, 300}});
  both.effects.push_back(
      {.kind = sc::Q3EffectKind::plum, .fresh = true, .number = 1, .at = {300, 100, 310}});
  both.effects.push_back(
      {.kind = sc::Q3EffectKind::plum, .fresh = true, .number = 1, .at = {400, 100, 400}});
  const sc::ThingsDrawn three = stage.frame(both);
  CHECK(three.meshes.size() == size_t{3});
  CHECK(near(middle_of(three.meshes[0]).z, 310, 0.01f));
  CHECK(near(middle_of(three.meshes[1]).z, 300, 0.01f));
  CHECK(near(middle_of(three.meshes[2]).z, 410, 0.01f));
}

TEST(the_players_switches_leave_out_scores_and_smoke) {
  // No score rises over a kill.
  Stage scored;
  CHECK(scored.open());
  scored.picture.q3fx.plums = false;
  sc::Q3Scene kill = at_time(5000);
  kill.effects.push_back(
      {.kind = sc::Q3EffectKind::plum, .fresh = true, .number = 25, .at = {200, 100, 50}});
  CHECK(scored.frame(kill).meshes.empty());

  // A rocket flies without its smoke.
  Stage clean;
  CHECK(clean.open());
  clean.picture.q3fx.no_trails = true;
  for (const int32_t ms : {5000, 5100}) {
    sc::Q3Scene scene2 = at_time(ms);
    scene2.shots.push_back({.entity = 60,
                            .weapon = gc::kQ3RocketLauncher,
                            .origin = {100.0f + 0.9f * float(ms - 5000), 200, 120},
                            .velocity = {900, 0, 0},
                            .launch = {900, 0, 0}});
    CHECK(clean.frame(scene2).meshes.size() == size_t{1});
  }
}
