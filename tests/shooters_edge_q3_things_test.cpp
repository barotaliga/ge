// games/shooters_edge/games/q3/client/q3_things.hpp: an item's clocks, a barrel's turn and coast, a
// shot's axes; and on the fixture set a frame's scene as meshes and lights: a figure's parts
// with what it holds, an item with what goes with it, a rocket and its light, a shell a power,
// the viewer's own figure left out of its own view, a figure not read stood in for, and a
// crowd held to the room asked for at load.
//
// ge:summary Tests for Quake III's things in the classic picture: clocks, axes, a frame's meshes
// ge:keywords test q3 q3-things item-clock barrel-spin shot-axes figure item shot shell stood-in
// ge:skill render shooter testing
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "bsp/app/material_scene.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"
#include "shooters_edge/games/q3/client/q3_things.hpp"
#include "shooters_edge/games/q3/client/q3_worn_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "shooters_edge/view/hand.hpp"
#include "shooters_edge_q3_stage.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace gc = ge::classic;
namespace ba = ge::bsp::app;
namespace br = ge::bsp;
namespace sc = shooters_edge::client;

bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }

using q3_stage::Stage;
using q3_stage::standing;

// A figure's frames as the first game names them, cut into runs by stem.
std::vector<std::string> quake_like_names() {
  std::vector<std::string> n;
  const auto add = [&](const char* stem, int count) {
    for (int i = 1; i <= count; ++i) n.push_back(std::string(stem) + std::to_string(i));
  };
  add("axrun", 6), add("rockrun", 6), add("stand", 5), add("axstnd", 12), add("deatha", 11),
      add("deathb", 9), add("axatt", 6), add("shotatt", 6), add("crstnd", 4);
  return n;
}

}  // namespace

TEST(another_games_figure_is_cut_into_runs_by_its_frames_stems) {
  using shooters_edge::models::FrameKind;
  const std::vector<std::string> names = quake_like_names();
  const std::vector<sc::Q3FigureRun> runs = sc::q3_figure_runs(names);
  CHECK(runs.size() == 9);
  CHECK(runs[1].stem == "rockrun" && runs[1].first == 6 && runs[1].count == 6);
  CHECK(runs[1].kind == FrameKind::run && runs[3].kind == FrameKind::stand);
  CHECK(runs[5].kind == FrameKind::death && runs[7].kind == FrameKind::attack);
  CHECK(runs[8].kind == FrameKind::none);
}

TEST(a_worn_figure_plays_the_run_its_clips_name_axe_or_gun_and_holds_a_death) {
  const std::vector<std::string> names = quake_like_names();
  const std::vector<sc::Q3FigureRun> runs = sc::q3_figure_runs(names);
  sc::Q3WornClock clock;
  // Running with a gun: the gun's run, a frame a tenth of a second, looping.
  sc::Q3WornPose p = sc::q3_worn_pose(runs, gc::kQ3LegsRun, gc::kQ3TorsoStand, clock, 1000);
  CHECK(p.before == 6 && p.frame == 7 && near(p.back, 1));
  p = sc::q3_worn_pose(runs, gc::kQ3LegsRun, gc::kQ3TorsoStand, clock, 1650);
  CHECK(p.before == 12 - 6 && p.frame == 7 && near(p.back, 0.5f));
  // The gauntlet out: the axe's run and stand.
  p = sc::q3_worn_pose(runs, gc::kQ3LegsRun, gc::kQ3TorsoStand2, clock, 2000);
  CHECK(p.before == 0);
  p = sc::q3_worn_pose(runs, gc::kQ3LegsIdle, gc::kQ3TorsoStand2, clock, 2100);
  CHECK(p.before == 17);
  // Firing a gun: its attack, held at its last frame.
  p = sc::q3_worn_pose(runs, gc::kQ3LegsIdle, gc::kQ3TorsoAttack, clock, 3000);
  CHECK(p.before == 55);
  p = sc::q3_worn_pose(runs, gc::kQ3LegsIdle, gc::kQ3TorsoAttack, clock, 9000);
  CHECK(p.before == 60 && p.frame == 60);
  // Crouched: the run named for it.
  p = sc::q3_worn_pose(runs, gc::kQ3LegsIdleCrouched, gc::kQ3TorsoStand, clock, 9100);
  CHECK(p.before == 61);
  // The second death plays the second death run and lies on its last frame once dead.
  p = sc::q3_worn_pose(runs, gc::kQ3AnimDeath2, gc::kQ3AnimDeath2, clock, 10000);
  CHECK(p.before == 40 && p.frame == 41);
  p = sc::q3_worn_pose(runs, gc::kQ3AnimDead2, gc::kQ3AnimDead2, clock, 10100);
  CHECK(p.before == 48 && p.frame == 48);
}

TEST(a_railgun_glows_in_its_holders_first_colour_and_recharges_after_a_shot) {
  sc::Q3SceneFigure fig;
  fig.weapon = gc::kQ3Railgun;
  fig.glow = {0, 0, 255};
  uint8_t colour[4] = {255, 255, 255, 255};
  sc::q3_rail_glow(fig, colour);  // no shot known: the whole colour
  CHECK(colour[0] == 0 && colour[1] == 0 && colour[2] == 255 && colour[3] == 255);
  fig.fired_ms = 0;
  sc::q3_rail_glow(fig, colour);
  CHECK(colour[2] == 0);
  fig.fired_ms = 750;
  sc::q3_rail_glow(fig, colour);
  CHECK(colour[2] == 127);
  fig.fired_ms = 1500;
  sc::q3_rail_glow(fig, colour);
  CHECK(colour[2] == 255);
  // Another weapon is left as it was.
  uint8_t other[4] = {1, 2, 3, 4};
  fig.weapon = gc::kQ3Shotgun;
  sc::q3_rail_glow(fig, other);
  CHECK(other[0] == 1 && other[3] == 4);
}

TEST(an_item_bobs_and_turns_on_the_frames_clock) {
  const sc::Q3ItemClock at_start = sc::q3_item_clock(0, 0);
  CHECK(near(at_start.lift, 4 + 4 * std::cos(5.0f)));
  CHECK(near(at_start.turn, 0));
  // A whole turn in 2048 ms, a health's in 1024, a ring's as fast the other way.
  const sc::Q3ItemClock half = sc::q3_item_clock(1024, 0);
  CHECK(near(half.turn, 180));
  CHECK(near(sc::q3_item_clock(512, 0).turn_fast, 180));
  CHECK(near(sc::q3_item_clock(512, 0).ring, -180));
  CHECK(near(sc::q3_item_clock(2048, 0).turn, 0));
  // It lies between where it rests and 8 units over it, and two items do not rise as one.
  for (int32_t ms = 0; ms < 4000; ms += 37) {
    const float lift = sc::q3_item_clock(ms, 7).lift;
    CHECK(lift >= 0 && lift <= 8);
  }
  CHECK(!near(sc::q3_item_clock(60000, 1).lift, sc::q3_item_clock(60000, 90).lift));
}

TEST(a_barrel_turns_while_the_trigger_is_held_and_coasts_to_rest) {
  // One that never turned rests where a whole coast from nothing leaves it: a turn and a quarter.
  sc::Q3BarrelSpin spin;
  CHECK(near(sc::q3_barrel_angle(spin, 1000, false), 450, 0.05f));
  CHECK(near(sc::q3_barrel_angle(spin, 1000, true), 450, 0.05f));
  CHECK(spin.turning);
  CHECK(near(spin.from, 90, 0.05f));
  // Held: nine tenths of a degree a millisecond.
  CHECK(near(sc::q3_barrel_angle(spin, 1100, true), 180, 0.05f));
  // Let go: it runs on a turn and a quarter over the next second, then stays.
  CHECK(near(sc::q3_barrel_angle(spin, 1100, false), 180, 0.05f));
  CHECK(!spin.turning);
  const float half_way = sc::q3_barrel_angle(spin, 1600, false);
  CHECK(half_way > 180 + 225 && half_way < 180 + 450);
  CHECK(near(sc::q3_barrel_angle(spin, 2100, false), 630, 0.05f));
  CHECK(near(sc::q3_barrel_angle(spin, 9000, false), 630, 0.05f));
  // Held again from where it stopped, kept within one turn.
  CHECK(near(sc::q3_barrel_angle(spin, 9000, true), 630, 0.05f));
  CHECK(near(spin.from, 270, 0.05f));
}

TEST(a_shot_points_along_its_flight_and_spins_about_it) {
  float axis[3][3];
  const float east[3] = {300, 0, 0};
  sc::q3_shot_axes(east, 0, axis);
  CHECK(near(axis[0][0], 1) && near(axis[1][1], 1) && near(axis[2][2], 1));
  sc::q3_shot_axes(east, 90, axis);
  CHECK(near(axis[0][0], 1) && near(axis[1][2], 1) && near(axis[2][1], -1));
  // One at rest stands on end; whatever the flight, the axes stay square to one another.
  const float still[3] = {0, 0, 0};
  sc::q3_shot_axes(still, 0, axis);
  CHECK(near(axis[0][2], 1));
  const float away[3] = {120, -340, 77};
  sc::q3_shot_axes(away, 211, axis);
  for (int a = 0; a < 3; ++a) {
    for (int b = 0; b < 3; ++b) {
      const float dot = axis[a][0] * axis[b][0] + axis[a][1] * axis[b][1] + axis[a][2] * axis[b][2];
      CHECK(near(dot, a == b ? 1.0f : 0.0f));
    }
  }
}

TEST(a_frames_scene_becomes_meshes_and_lights) {
  Stage stage;
  CHECK(stage.open());
  CHECK(stage.things->room().meshes > 0 && stage.things->room().lights > 0);
  // No scene: nothing.
  CHECK(stage.frame(sc::Q3Scene{}).meshes.empty());
  stage.fx.q3 = nullptr;

  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure figure = standing(3, 0, 64);
  figure.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(figure);
  const int32_t armour = gc::q3_find_item("item_armor_combat");
  const int32_t mega = gc::q3_find_item("item_health_mega");
  CHECK(armour > 0 && mega > 0);
  // The map lays out neither, so neither was read: an item's models are read off the map's own
  // entities and the weapons alone.
  scene.items.push_back({.entity = 40, .item = armour, .origin = {160, 64, 16}});
  const int32_t rocket_gun = gc::q3_find_item(gc::kQ3ItemWeapon, gc::kQ3RocketLauncher);
  scene.items.push_back({.entity = 41, .item = rocket_gun, .origin = {200, 64, 16}});
  scene.shots.push_back({.entity = 60,
                         .weapon = gc::kQ3RocketLauncher,
                         .origin = {96, 96, 40},
                         .velocity = {900, 0, 0}});
  scene.lights.push_back({.entity = 41, .origin = {200, 64, 16}, .colour = {1, 1, 1}, .reach = 90});
  const sc::ThingsDrawn drawn = stage.frame(scene);
  // Legs, torso, head, the weapon and its barrel; the weapon lying about; the rocket.
  CHECK(drawn.meshes.size() == size_t{7});
  CHECK(!stage.things->stood_in());
  // The item's own light where the scene has it, then the rocket's.
  CHECK(drawn.lights.size() == size_t{2});
  CHECK(near(drawn.lights[0].radius, 90));
  CHECK(near(drawn.lights[1].radius, 200) && near(drawn.lights[1].origin[0], 96));
  // The rocket flies nose first from where the scene has it.
  const ba::PlacedMesh& rocket = drawn.meshes.back();
  CHECK(near(rocket.place.origin[0], 96) && near(rocket.place.axis[0][0], 1));
  // A weapon lying about is half as large again.
  const ba::PlacedMesh& lying = drawn.meshes[5];
  const float* forward = lying.place.axis[0];
  CHECK(near(std::sqrt(forward[0] * forward[0] + forward[1] * forward[1]), 1.5f));
}

TEST(a_rocket_leaving_the_tube_is_drawn_where_its_flame_is) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  for (const int entity : {60, 61})
    scene.shots.push_back({.entity = entity,
                           .weapon = gc::kQ3RocketLauncher,
                           .origin = {96, 96, 40},
                           .velocity = {900, 0, 0}});
  stage.fx.launches.push_back({60, {-20, 3, -8}});
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.meshes.size() == size_t{2});
  if (drawn.meshes.size() != 2) return;
  const float* moved = drawn.meshes[0].place.origin;
  CHECK(near(moved[0], 76) && near(moved[1], 99) && near(moved[2], 32));
  CHECK(near(drawn.meshes[1].place.origin[0], 96));
}

// Quake's torch on a Quake map: painted by Quake's palette, for Quake III has none.
TEST(quakes_own_models_keep_its_colours) {
  const ge::morph::Model sample = ge::morph::sample_model();
  std::vector<uint8_t> palette(768), pak;
  for (size_t i = 0; i < palette.size(); i++) palette[i] = uint8_t(i * 7 + 3);
  std::string error;
  CHECK(ge::vfs::write_pak(
      {{"progs/flame.mdl", ge::morph::write_model(sample)}, {"gfx/palette.lmp", palette}}, &pak,
      &error));
  cc::SearchPath files;
  CHECK_MSG(cc::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const sc::GameAdapter& a = sc::q3_adapter();
  sc::OpenedModel m;
  CHECK_MSG(a.open_model(a, files, "progs/flame.mdl", m, error), error);
  CHECK(m.own_colours && m.skins.size() == m.morph.skins.size() && !m.skins.empty());
  if (m.skins.empty()) return;
  const size_t index = m.morph.skins[0].indices[0];
  CHECK(m.skins[0].rgba[0] == palette[index * 3] && m.skins[0].rgba[3] == 255);
}

TEST(a_power_is_a_shell_over_each_part_and_the_unseen_wear_the_shimmer_alone) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure figure = standing(3, 0, 64);
  figure.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(figure);
  const size_t plain = stage.frame(scene).meshes.size();
  CHECK(plain == size_t{5});
  scene.figures[0].powers = 1 << gc::kQ3PowerQuad;
  const sc::ThingsDrawn quad = stage.frame(scene);
  CHECK(quad.meshes.size() == plain * 2);
  CHECK(quad.meshes[1].material != quad.meshes[0].material);
  CHECK(quad.lights.size() == size_t{1});  // the quad's own light
  // r_powerups draws the power itself: no shell, no light of the game's beside it.
  stage.picture.ce.powerups = true;
  const sc::ThingsDrawn told = stage.frame(scene);
  CHECK(told.meshes.size() == plain);
  stage.picture.ce.powerups = false;
  scene.figures[0].powers = 1 << gc::kQ3PowerInvisibility;
  const sc::ThingsDrawn unseen = stage.frame(scene);
  CHECK(unseen.meshes.size() == plain);
  for (const ba::PlacedMesh& mesh : unseen.meshes)
    CHECK(mesh.material == unseen.meshes[0].material);
}

TEST(an_item_coming_back_is_its_hologram_for_the_last_half_second_under_r_respawns) {
  // The game's own clock for an item taken from the map, which a client reads off the pickup.
  gc::Q3Pickup how;
  const auto items = gc::q3_items(true);
  const auto seconds = [&](const char* name) {
    return gc::q3_return_seconds(items[size_t(gc::q3_find_item(name))], how);
  };
  CHECK(seconds("item_armor_combat") == 25 && seconds("item_health_mega") == 35);
  CHECK(seconds("weapon_rocketlauncher") == 5 && seconds("item_quad") == 120);
  how.game_type = gc::kQ3GameTeam;
  CHECK(seconds("weapon_rocketlauncher") == 30);

  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  const int32_t rocket_gun = gc::q3_find_item(gc::kQ3ItemWeapon, gc::kQ3RocketLauncher);
  scene.returning.push_back({.entity = 41, .item = rocket_gun, .origin = {200, 64, 16}});
  // The materials of the meshes drawn (a frame's meshes live until the next frame).
  const auto drawn = [&](int32_t left_ms) {
    scene.returning[0].left_ms = left_ms;
    std::vector<uint32_t> materials;
    for (const ba::PlacedMesh& mesh : stage.frame(scene).meshes) materials.push_back(mesh.material);
    return materials;
  };
  stage.picture.ce.respawns = true;
  CHECK(drawn(800).empty());  // too long left to show
  const std::vector<uint32_t> holo = drawn(250);
  CHECK(holo.size() == size_t{1});  // the likeness alone, in the blue shell
  const std::vector<uint32_t> last = drawn(40);
  CHECK(last.size() == size_t{2});  // and the item itself under it, at the end
  if (holo.size() == 1 && last.size() == 2) {
    CHECK(holo[0] == last[0]);
    CHECK(last[1] != last[0]);
  }
  stage.picture.ce.respawns = false;  // the game's own: nothing until it is back
  CHECK(drawn(250).empty());
}

TEST(the_viewers_own_figure_stands_in_no_view_of_its_own_eyes) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure own = standing(0, 0, 64);
  own.own = true;
  scene.figures.push_back(own);
  CHECK(stage.frame(scene).meshes.empty());
}

TEST(the_viewers_own_weapon_hangs_before_the_eye_in_the_frames_own_view_alone) {
  Stage stage;
  CHECK(stage.open());
  stage.eye.eye[0] = 0, stage.eye.eye[1] = 64, stage.eye.eye[2] = 50;
  sc::Q3Scene scene;
  scene.time_ms = 0;
  sc::Q3SceneFigure own = standing(0, 0, 0);
  own.own = true;
  own.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(own);
  // The weapon and its barrel, on the hands' grip: 10 ahead, 6 right and 8 under the eye. The
  // clock at 0 and a player at rest: no sway.
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.meshes.size() == size_t{2});
  for (const ba::PlacedMesh& mesh : drawn.meshes) CHECK(mesh.shown == 1);
  const ba::PlacedMesh& gun = drawn.meshes[0];
  CHECK(near(gun.place.origin[0], 10) && near(gun.place.origin[1], 64 - 6) &&
        near(gun.place.origin[2], 50 - 8));
  CHECK(near(gun.place.axis[0][0], 1));
  CHECK(near(drawn.meshes[1].place.origin[0], 10 + 22));
  // It turns with the view.
  stage.eye.yaw = 90;
  const sc::ThingsDrawn turned = stage.frame(scene);
  CHECK(near(turned.meshes[0].place.origin[0], 6) && near(turned.meshes[0].place.origin[1], 74));
  stage.eye.yaw = 0;
  // A shot just left it: the flash at the muzzle, a third mesh, gone again once the shot is old.
  // Holding the trigger alone flashes nothing on a weapon of single shots.
  scene.figures[0].flash_ms = 10;
  const sc::ThingsDrawn flashed = stage.frame(scene);
  CHECK(flashed.meshes.size() == size_t{3});
  CHECK(near(flashed.meshes[2].place.origin[0], 10 + 30));
  scene.figures[0].flash_ms = 60;
  CHECK(stage.frame(scene).meshes.size() == size_t{2});
  scene.figures[0].flash_ms = -1;
  scene.figures[0].firing = true;
  CHECK(stage.frame(scene).meshes.size() == size_t{2});
  scene.figures[0].firing = false;
  // A quad is a shell over each part; a weapon whose hands were not read is not drawn, nor is
  // a dead player's.
  scene.figures[0].powers = 1 << gc::kQ3PowerQuad;
  CHECK(stage.frame(scene).meshes.size() == size_t{4});
  scene.figures[0].powers = 0;
  scene.figures[0].weapon = gc::kQ3Shotgun;
  CHECK(stage.frame(scene).meshes.empty());
  scene.figures[0].weapon = gc::kQ3Machinegun;
  scene.figures[0].pose.dead = true;
  CHECK(stage.frame(scene).meshes.empty());
}

TEST(the_player_moves_their_own_weapon_or_hides_it) {
  Stage stage;
  CHECK(stage.open());
  stage.eye.eye[0] = 0, stage.eye.eye[1] = 64, stage.eye.eye[2] = 50;
  sc::Q3Scene scene;
  scene.time_ms = 0;
  sc::Q3SceneFigure own = standing(0, 0, 0);
  own.own = true;
  own.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(own);
  // r_viewmodel_x, _y and _z (the game's cg_gunY, cg_gunZ and cg_gunX): right, up and ahead
  // along the view.
  shooters_edge::view::ViewSettings held;
  held.gun_units[0] = -4, held.gun_units[1] = 5, held.gun_units[2] = 3;
  stage.fx.held = &held;
  const sc::ThingsDrawn moved = stage.frame(scene);
  CHECK(moved.meshes.size() == size_t{2});
  CHECK(near(moved.meshes[0].place.origin[0], 10 + 3) &&
        near(moved.meshes[0].place.origin[1], 64 - 6 + 4) &&
        near(moved.meshes[0].place.origin[2], 50 - 8 + 5));
  // Through a lens of its own (r_viewmodel_fov) it is wider across and up the view by the two
  // lenses' tangents, as far ahead as before, and what hangs on it with it; past 90 it hangs a
  // fifth of a unit lower a degree.
  held = {};
  held.fov_deg = 100;
  const float k = float(shooters_edge::view::gun_lens_k(held, stage.eye.fov_y * 3.14159265 / 180));
  CHECK(k > 0 && k != 1);
  const sc::ThingsDrawn lens = stage.frame(scene);
  CHECK(lens.meshes.size() == size_t{2});
  CHECK(near(lens.meshes[0].place.origin[0], 10) &&
        near(lens.meshes[0].place.origin[1], 64 - 6 * k) &&
        near(lens.meshes[0].place.origin[2], 50 - (8 + 2) * k));
  // At rest it drifts on the game's clock; r_viewmodel_sway 0 holds it still, whatever
  // r_viewmodel_idle says.
  const auto turned = [&](double sway) {
    held = {};
    held.sway = sway;
    scene.time_ms = 0;
    const auto before = stage.frame(scene).meshes[0].place;
    scene.time_ms = 700;
    const auto after = stage.frame(scene).meshes[0].place;
    scene.time_ms = 0;
    for (int axis = 0; axis < 3; ++axis)
      if (!near(before.origin[axis], after.origin[axis])) return true;
    return false;
  };
  CHECK(turned(1));
  CHECK(!turned(0));
  // A hard landing 150 ms ago: the dip at its deepest, the weapon a quarter of it lower.
  stage.fx.held = nullptr;
  scene.figures[0].landed_ms = -150, scene.figures[0].land_dip = -16;
  const sc::ThingsDrawn landed = stage.frame(scene);
  CHECK(!landed.meshes.empty() && near(landed.meshes[0].place.origin[2], 50 - 8 - 4));
  // r_viewmodel 0 (the game's cg_drawGun 0): no weapon, its barrel or its flash.
  held = {};
  held.draw = false;
  stage.fx.held = &held;
  scene.figures[0].flash_ms = 10;
  CHECK(stage.frame(scene).meshes.empty());
  stage.fx.held = nullptr;
}

TEST(a_level_read_before_anyone_is_known_still_draws_its_things) {
  // A server just joined: the level is read before the first snapshot names a player.
  Stage stage;
  stage.figures.clear();
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 0;
  sc::Q3SceneFigure own = standing(0, 0, 0);
  own.own = true;
  own.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(own);
  sc::Q3SceneFigure other = standing(1, 1, 96);
  scene.figures.push_back(other);
  // The viewer's weapon and its barrel, and the other player in the default figure's three parts.
  CHECK(stage.frame(scene).meshes.size() == size_t{5});
}

TEST(a_figure_back_in_the_frame_stands_whole_and_faces_the_way_it_looks) {
  // The legs' forward axis in the frame at `time_ms`, the figure looking along `yaw`.
  const auto legs_ahead = [](Stage& stage, int32_t time_ms, float yaw, bool there) {
    sc::Q3Scene scene;
    scene.time_ms = time_ms;
    if (there) {
      sc::Q3SceneFigure figure = standing(3, 0, 64);
      figure.pose.view = {0, yaw, 0};
      scene.figures.push_back(figure);
    }
    const sc::ThingsDrawn drawn = stage.frame(scene);
    return drawn.meshes.empty() ? std::array<float, 2>{0, 0}
                                : std::array<float, 2>{drawn.meshes[0].place.axis[0][0],
                                                       drawn.meshes[0].place.axis[0][1]};
  };
  // Seen from one frame to the next, the legs are left behind a view that swings round.
  Stage stayed;
  CHECK(stayed.open());
  CHECK(near(legs_ahead(stayed, 5000, 0, true)[0], 1));
  const std::array<float, 2> trailing = legs_ahead(stayed, 5016, 60, true);
  CHECK(trailing[0] > 0.95f);
  // Gone for a frame and back, they face the view at once, as one first seen does.
  Stage left;
  CHECK(left.open());
  legs_ahead(left, 5000, 0, true);
  legs_ahead(left, 5016, 0, false);
  const std::array<float, 2> back = legs_ahead(left, 5032, 60, true);
  Stage fresh;
  CHECK(fresh.open());
  const std::array<float, 2> first = legs_ahead(fresh, 5032, 60, true);
  CHECK(near(back[0], first[0]) && near(back[1], first[1]));
  CHECK(back[0] < 0.6f);
}

TEST(a_figure_runs_on_after_a_recording_jumps_back) {
  // A figure running since 60 s, sought back to 5 s where it runs the same clip.
  const auto legs = [](Stage& stage, int32_t time_ms) {
    sc::Q3Scene scene;
    scene.time_ms = time_ms;
    scene.figures.push_back(standing(3, 0, 64));
    scene.figures[0].pose.legs_anim = gc::kQ3LegsRun;
    const sc::ThingsDrawn drawn = stage.frame(scene);
    std::vector<float> at;
    if (!drawn.meshes.empty())
      for (const ba::SceneVertex& v : drawn.meshes[0].vertices)
        at.insert(at.end(), {v.pos[0], v.pos[1], v.pos[2]});
    return at;
  };
  Stage stage;
  CHECK(stage.open());
  for (int32_t t = 60000; t < 60200; t += 16) legs(stage, t);
  stage.fx.jumps++;
  int moved = 0;
  std::vector<float> was = legs(stage, 5000);
  CHECK(!was.empty());
  for (int32_t t = 5016; t < 6000; t += 16) {
    std::vector<float> now = legs(stage, t);
    if (now != was) moved++;
    was = std::move(now);
  }
  CHECK_MSG(moved > 3, "moved in " + std::to_string(moved) + " of 62 frames");
}

TEST(the_debug_switches_tell_each_figure_set_afresh_and_each_clip_it_starts) {
  Stage stage;
  CHECK(stage.open());
  stage.picture.q3fx.debug_anim = stage.picture.q3fx.debug_position = true;
  sc::q3_things_said().clear();
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure figure = standing(3, 0, 64);
  figure.pose.view = {0, 90, 0};
  scene.figures.push_back(figure);
  stage.frame(scene);
  CHECK(sc::q3_things_said().size() == 1u);
  CHECK(sc::q3_things_said()[0] == "3 figure set afresh facing 90\n");
  scene.time_ms = 5016;
  scene.figures[0].pose.legs_anim = ge::classic::kQ3LegsWalk;
  stage.frame(scene);
  CHECK(sc::q3_things_said().size() == 2u);
  CHECK(sc::q3_things_said()[1] ==
        "3 figure starts animation " + std::to_string(ge::classic::kQ3LegsWalk) + "\n");
  // Switched off, nothing is said.
  stage.picture.q3fx = {};
  scene.time_ms = 5032;
  scene.figures[0].pose.legs_anim = ge::classic::kQ3LegsIdle;
  stage.frame(scene);
  CHECK(sc::q3_things_said().size() == 2u);
  sc::q3_things_said().clear();
}

TEST(a_figure_that_was_not_read_wears_one_that_was) {
  Stage stage;
  CHECK(stage.open());
  stage.names = {"sarge", "visor"};
  stage.skins = {"", "blue"};
  stage.fx.q3_figures = stage.names;
  stage.fx.q3_skins = stage.skins;
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  scene.figures.push_back(standing(3, 1, 64));
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.meshes.size() == size_t{3});
  CHECK(stage.things->stood_in());
  // The next frame without it says so no longer.
  scene.figures[0].client = 0;
  stage.frame(scene);
  CHECK(!stage.things->stood_in());
}

TEST(a_prop_is_drawn_where_its_entity_stands) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  // The second model a platform carries: turned as the platform is, at its place.
  scene.props.push_back({.entity = 70, .model = 2, .origin = {96, 64, 40}, .angles = {0, 90, 0}});
  // A number the match gave a brush model, one whose file is missing, one past the list.
  scene.props.push_back({.entity = 71, .model = 1, .origin = {0, 0, 0}});
  scene.props.push_back({.entity = 72, .model = 3, .origin = {0, 0, 0}});
  scene.props.push_back({.entity = 73, .model = 200, .origin = {0, 0, 0}});
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.meshes.size() == size_t{1});
  const ba::PlacedMesh& ring = drawn.meshes[0];
  CHECK(near(ring.place.origin[0], 96) && near(ring.place.origin[2], 40));
  CHECK(near(ring.place.axis[0][1], 1));  // its front along +y
}

TEST(a_carried_flag_stands_behind_its_carriers_back) {
  Stage stage;
  CHECK(stage.open());
  // A map that lays the red flag out has its model read.
  br::Entity base;
  base.pairs = {{"classname", "team_CTF_redflag"}, {"origin", "400 64 0"}};
  stage.map.entities.push_back(base);
  stage.things = sc::make_q3_things(stage.read());
  CHECK(stage.things != nullptr);
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure runner = standing(1, 0, 50);
  runner.pose.view[1] = 90;  // looking along +y
  const size_t bare = [&] {
    sc::Q3Scene alone = scene;
    alone.figures.push_back(runner);
    return stage.frame(alone).meshes.size();
  }();
  runner.powers = 1 << gc::kQ3PowerRedFlag | 1 << gc::kQ3PowerBlueFlag;
  scene.figures.push_back(runner);
  const sc::ThingsDrawn drawn = stage.frame(scene);
  // The red flag's model is there (the blue one's file is not in the set): one mesh more.
  CHECK(drawn.meshes.size() == bare + 1);
  bool found = false;
  for (const ba::PlacedMesh& mesh : drawn.meshes) {
    const auto& o = mesh.place.origin;
    if (!near(o[0], runner.origin.x) || !near(o[1], runner.origin.y - 16) ||
        !near(o[2], runner.origin.z + 16)) {
      continue;
    }
    found = true;
    CHECK(near(mesh.place.axis[0][0], -1));  // side on: its front along -x
  }
  CHECK(found);
}

TEST(the_muzzle_casts_a_light_while_its_flash_shows) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure shooter = standing(1, 0, 50);
  shooter.weapon = gc::kQ3Railgun;
  shooter.flash_ms = 300;  // long after the shot: no flash, no light
  scene.figures.push_back(shooter);
  CHECK(stage.frame(scene).lights.empty());
  scene.figures[0].flash_ms = 0;
  const sc::ThingsDrawn drawn = stage.frame(scene);
  CHECK(drawn.lights.size() == size_t{1});
  const ba::MovingLight& l = drawn.lights[0];
  CHECK(l.radius >= 300 && l.radius < 332);
  CHECK(near(l.colour[0], 1) && near(l.colour[1], 0.5f) && near(l.colour[2], 0));
  CHECK(near(l.origin[0], shooter.origin.x + 30) && near(l.origin[2], shooter.origin.z + 20));
  // One that fires without pause casts it for as long as it fires.
  scene.figures[0].weapon = gc::kQ3LightningGun;
  scene.figures[0].flash_ms = -1;
  CHECK(stage.frame(scene).lights.empty());
  scene.figures[0].firing = true;
  CHECK(stage.frame(scene).lights.size() == size_t{1});
}

TEST(the_red_teams_quad_glows_in_its_own_shell) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure figure = standing(3, 0, 64);
  figure.powers = 1 << gc::kQ3PowerQuad;
  scene.figures.push_back(figure);
  const uint32_t blue = stage.frame(scene).meshes[1].material;
  scene.figures[0].red_team = true;
  const sc::ThingsDrawn red = stage.frame(scene);
  CHECK(red.meshes[1].material != blue);
  CHECK(red.meshes[1].material != red.meshes[0].material);
}

TEST(simple_items_are_their_icons_facing_the_eye) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  const int32_t rocket_gun = gc::q3_find_item(gc::kQ3ItemWeapon, gc::kQ3RocketLauncher);
  scene.items.push_back({.entity = 41, .item = rocket_gun, .origin = {200, 64, 16}});
  const sc::ThingsDrawn model = stage.frame(scene);
  CHECK(model.meshes.size() == size_t{1});
  const uint32_t weapon = model.meshes[0].material;
  stage.picture.q3fx.simple_items = true;
  const sc::ThingsDrawn icon = stage.frame(scene);
  CHECK(icon.meshes.size() == size_t{1});
  const ba::PlacedMesh& flat = icon.meshes[0];
  CHECK(flat.vertices.size() == size_t{4} && flat.material != weapon);
  // Where it rests, 14 units to each side: no bob.
  float lo = 1e9f, hi = -1e9f;
  for (const auto& v : flat.vertices) lo = std::min(lo, v.pos[2]), hi = std::max(hi, v.pos[2]);
  CHECK(near(lo, 2, 0.01f) && near(hi, 30, 0.01f));
}

TEST(one_mark_stands_over_a_figures_head) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  scene.figures.push_back(standing(1, 0, 50));
  const auto marks = [&] {
    size_t n = 0;
    for (const ba::PlacedMesh& mesh : stage.frame(scene).meshes) {
      // A picture facing the eye, 10 units to each side, 48 over the figure's place.
      float lo = 1e9f, hi = -1e9f;
      for (const auto& v : mesh.vertices) lo = std::min(lo, v.pos[2]), hi = std::max(hi, v.pos[2]);
      if (mesh.vertices.size() == 4 && near((lo + hi) / 2, 24 + 48, 0.01f)) ++n;
    }
    return n;
  };
  CHECK(marks() == size_t{0});
  scene.figures[0].marks = gc::kQ3EfTalk | gc::kQ3EfAwardImpressive;
  CHECK(marks() == size_t{1});  // one mark, whatever holds
  // A team mate alive is marked, unless the player's setting says not.
  scene.figures[0].marks = 0;
  scene.figures[0].friend_of_viewer = true;
  CHECK(marks() == size_t{1});
  stage.picture.q3fx.friend_marks = false;
  CHECK(marks() == size_t{0});
  scene.figures[0].marks = gc::kQ3EfAwardExcellent;  // an award is shown all the same
  CHECK(marks() == size_t{1});
  stage.picture.q3fx.friend_marks = true;
  scene.figures[0].marks = gc::kQ3EfDead;
  CHECK(marks() == size_t{0});
  // The viewer's own is not drawn before the eye.
  scene.figures[0].marks = gc::kQ3EfTalk;
  scene.figures[0].own = true;
  CHECK(marks() == size_t{0});
}

TEST(a_carriers_flag_icon_stands_over_him_under_r_carrier_mark) {
  Stage stage;
  CHECK(stage.open());
  br::Entity base;  // a map that lays the red flag out has its icon read
  base.pairs = {{"classname", "team_CTF_redflag"}, {"origin", "400 64 0"}};
  stage.map.entities.push_back(base);
  stage.things = sc::make_q3_things(stage.read());
  CHECK(stage.things != nullptr);
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  scene.figures.push_back(standing(1, 0, 50));
  scene.figures[0].powers = 1 << gc::kQ3PowerRedFlag;
  // The heights of the pictures that face the eye, over the figure's place.
  const auto heights = [&] {
    std::vector<float> out;
    for (const ba::PlacedMesh& mesh : stage.frame(scene).meshes) {
      float lo = 1e9f, hi = -1e9f;
      for (const auto& v : mesh.vertices) lo = std::min(lo, v.pos[2]), hi = std::max(hi, v.pos[2]);
      if (mesh.vertices.size() == 4 && (lo + hi) / 2 > 24 + 20) out.push_back((lo + hi) / 2 - 24);
    }
    std::sort(out.begin(), out.end());
    return out;
  };
  CHECK(heights().empty());  // off until asked for
  stage.picture.overhead.carriers = true;
  CHECK(heights().size() == 1 && near(heights()[0], 32 + 5 + 9, 0.01f));
  scene.figures[0].marks = gc::kQ3EfTalk;  // he types too: the balloon hangs above it
  CHECK(heights().size() == 2 && heights()[1] - heights()[0] > 19);
  scene.figures[0].marks = 0;
  scene.figures[0].pose.legs_anim = gc::kQ3LegsIdleCrouched;
  CHECK(heights().size() == 1 && near(heights()[0], 16 + 5 + 9, 0.01f));
  scene.figures[0].own = true;
  CHECK(heights().empty());
}

TEST(a_crowd_is_held_to_the_room_asked_for_at_load) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  for (int32_t i = 0; i < 200; ++i) {
    sc::Q3SceneFigure figure = standing(i + 1, 0, float(i) * 4);
    figure.weapon = gc::kQ3Machinegun;
    figure.powers = 1 << gc::kQ3PowerQuad | 1 << gc::kQ3PowerBattleSuit;
    scene.figures.push_back(figure);
    scene.shots.push_back({.entity = 400 + i, .weapon = gc::kQ3PlasmaGun, .origin = {0, 0, 0}});
  }
  const sc::ThingsDrawn drawn = stage.frame(scene);
  const ba::MeshRoom room = stage.things->room();
  CHECK(!drawn.meshes.empty());
  CHECK(drawn.meshes.size() <= room.meshes);
  uint64_t vertices = 0, indices = 0;
  for (const ba::PlacedMesh& mesh : drawn.meshes) {
    vertices += mesh.vertices.size();
    indices += mesh.indices.size();
  }
  CHECK(vertices <= room.vertices && indices <= room.indices);
  CHECK(drawn.lights.size() <= room.lights);
}

TEST(a_figure_throws_its_shadow_from_its_meshes_and_the_unseen_throw_none) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure figure = standing(3, 0, 64);
  figure.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(figure);
  const sc::ThingsDrawn drawn = stage.frame(scene);
  // Legs, torso, head, the weapon and its barrel: one caster.
  CHECK(drawn.casters.size() == size_t{1});
  CHECK(drawn.casters[0].first == 0 && drawn.casters[0].count == 5);
  // Where it stands and its feet go with it, for the water at its steps.
  CHECK(near(drawn.casters[0].stands_at, (figure.origin.z - 24) * float(br::kUnitM)));
  for (int i = 0; i < drawn.casters[0].foot_count; ++i)
    CHECK(near(drawn.casters[0].foot[size_t(i)].at[0], figure.origin.x * float(br::kUnitM), 1));
  scene.figures[0].powers = 1 << gc::kQ3PowerInvisibility;
  CHECK(stage.frame(scene).casters.empty());
}

TEST(at_shadows_2_what_stands_in_the_room_casts_and_what_flies_or_moves_does_not) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  sc::Q3SceneFigure figure = standing(3, 0, 64);
  figure.weapon = gc::kQ3Machinegun;
  scene.figures.push_back(figure);
  scene.props.push_back({.entity = 70, .model = 2, .origin = {96, 64, 40}});
  scene.props.push_back({.entity = 71, .model = 2, .origin = {96, 64, 90}, .moves = true});
  // As the game opens (1: the blob) nothing casts, and the frame does not ask.
  const sc::ThingsDrawn blob = stage.frame(scene);
  CHECK(!blob.casts);
  CHECK(blob.meshes.size() == size_t{7});
  for (const ba::PlacedMesh& mesh : blob.meshes) CHECK(mesh.cast == 0);
  // Each of the figure's parts, what it holds and the standing prop: a body of its own, lit from
  // somewhere; the mover's model none.
  stage.picture.q3fx.shadows = 2;
  const sc::ThingsDrawn cast = stage.frame(scene);
  CHECK(cast.casts);
  CHECK(cast.meshes.size() == size_t{7});
  int bodies = 0;
  uint32_t before = 0;
  for (const ba::PlacedMesh& mesh : cast.meshes) {
    if (mesh.cast == 0) continue;
    CHECK(mesh.cast > before);
    before = mesh.cast;
    ++bodies;
    CHECK(near(std::hypot(mesh.light_from[0], mesh.light_from[1], mesh.light_from[2]), 1, 0.01f));
  }
  CHECK(bodies == 6);
  CHECK(near(cast.meshes.back().place.origin[2], 90) && cast.meshes.back().cast == 0);
  // The viewer's own weapon casts none.
  scene.props.clear();
  scene.figures[0].own = true;
  for (const ba::PlacedMesh& mesh : stage.frame(scene).meshes) CHECK(mesh.cast == 0);
}

TEST(a_wound_is_pinned_to_the_skin_and_rides_the_figure_as_it_moves) {
  Stage stage;
  CHECK(stage.open());
  sc::Q3Scene scene;
  scene.time_ms = 5000;
  scene.figures.push_back(standing(3, 0, 64));
  scene.figures[0].pose.legs_anim = gc::kQ3LegsIdle;
  scene.figures[0].pose.torso_anim = gc::kQ3TorsoStand;
  const size_t bare = stage.frame(scene).meshes.size();
  // A round draws blood at its chest.
  sc::Q3SceneEffect blood;
  blood.kind = sc::Q3EffectKind::blood;
  blood.fresh = true;
  blood.owner = 0;
  blood.born_ms = 5025;
  blood.at = {64, 64, 32};
  scene.time_ms = 5025;
  scene.effects.push_back(blood);
  stage.frame(scene);
  // Its next frames: the hole and the stain round it, two meshes after the figure's own.
  scene.effects.clear();
  scene.time_ms = 5050;
  const auto wound_at = [&](float out[3]) {
    const sc::ThingsDrawn drawn = stage.frame(scene);
    CHECK(drawn.meshes.size() == bare + 2);
    if (drawn.meshes.size() != bare + 2) return;
    const ba::PlacedMesh& hole = drawn.meshes[drawn.casters[0].count + 1];
    CHECK(hole.vertices.size() == size_t{4} && hole.indices.size() == size_t{6});
    for (int k = 0; k < 3; ++k) {
      out[k] = 0;
      for (const ba::SceneVertex& v : hole.vertices) out[k] += v.pos[k] / 4;
    }
  };
  float before[3] = {}, after[3] = {};
  wound_at(before);
  // On the skin near where the blood was struck.
  CHECK(std::fabs(before[0] - 64) < 20 && std::fabs(before[2] - 32) < 20);
  // The figure walks on: the wound goes with it.
  scene.figures[0].origin.x += 32;
  scene.time_ms = 5075;
  wound_at(after);
  CHECK(near(after[0] - before[0], 32, 2) && near(after[2], before[2], 2));
  // Dead, then up again (a respawn): whole.
  scene.figures[0].pose.legs_anim = gc::kQ3AnimDead1;
  scene.time_ms = 5100;
  stage.frame(scene);
  scene.figures[0].pose.legs_anim = gc::kQ3LegsIdle;
  scene.time_ms = 5125;
  CHECK(stage.frame(scene).meshes.size() == bare);
}

TEST(the_things_read_are_listed_for_modellist_and_skinlist) {
  Stage stage;
  CHECK(stage.open());
  std::vector<sc::ThingRow> models, skins;
  stage.things->list_models(models);
  stage.things->list_skins(skins);
  // The figure, its three parts' size together, and its skins' surfaces.
  CHECK(!models.empty() && models[0].name == "figure sarge/default");
  CHECK(models[0].detail.find("vertices") != std::string::npos);
  CHECK(skins.size() == 1 && skins[0].name == "sarge/default");
  CHECK(skins[0].detail.ends_with("surfaces"));
}

// The flame burns at a nozzle behind a rocket's middle: the game's body starts at its origin.
TEST(the_burning_rockets_body_ends_where_the_shared_flame_begins) {
  ge::classic::content::Q3Model model;
  ge::morph::Model& level = model.levels.emplace_back();
  level.surfaces.resize(2);
  level.surfaces[0].name = "flash";
  level.surfaces[0].vertex_count = 1;
  level.surfaces[1].name = "rocket";
  level.surfaces[1].first_vertex = 1;
  level.surfaces[1].vertex_count = 2;
  ge::morph::Frame& frame = level.frames.emplace_back();
  frame.positions = {-13, 0, 11, -0.6f, 1, 0, 11, 0, 0};
  CHECK(shooters_edge::client::q3_stand_rocket(model));
  const std::vector<float>& at = model.levels[0].frames[0].positions;
  CHECK(std::fabs(at[3] + 9.8f) < 0.01f && std::fabs(at[6] - 8.5f) < 0.01f);
  CHECK(at[4] > 1.5f && at[4] < 1.7f);  // as much wider as longer
  // A player's own model of another length keeps its place.
  model.levels[0].frames[0].positions = {0, 0, 0, 0, 0, 0, 4, 0, 0};
  CHECK(!shooters_edge::client::q3_stand_rocket(model));
  CHECK(model.levels[0].frames[0].positions[6] == 4);
}
