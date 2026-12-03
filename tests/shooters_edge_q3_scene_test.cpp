// Tests: Quake III Arena's frame sorted for a drawer (games/shooters_edge/q3/client/q3_scene.cpp):
// each kind lands in its list at its place on its path, hidden things in none, a carried light
// read off its four bytes, and the viewer's own figure off the player state.
//
// ge:summary Tests: Quake III Arena's snapshot entities sorted into figures, items, shots, lights
// ge:keywords test q3 scene q3_scene_add q3_scene_own figure item missile light
// ge:skill shooter testing
// ge:test tests/shooters_edge_q3_scene_test.cpp
#include "check.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace {

namespace client = shooters_edge::client;
namespace cl = ge::classic;

cl::Q3EntityState entity(int number, int kind) {
  cl::Q3EntityState e = {};
  e.number = number;
  e.type = kind;
  e.pos.kind = cl::kQ3TrStationary;
  e.apos.kind = cl::kQ3TrStationary;
  return e;
}

TEST(a_player_becomes_a_figure_ready_to_pose) {
  client::Q3Scene scene;
  scene.time_ms = 4000;
  cl::Q3EntityState e = entity(3, cl::kQ3KindPlayer);
  e.client = 3;
  e.pos.kind = cl::kQ3TrInterpolate;
  e.pos.base[0] = 100, e.pos.base[2] = 24;
  e.pos.delta[0] = 320;
  e.apos.kind = cl::kQ3TrInterpolate;
  e.apos.base[1] = 90;
  e.angles2[1] = 2;
  e.legs_anim = cl::kQ3LegsRun;
  e.torso_anim = cl::kQ3TorsoAttack;
  e.weapon = cl::kQ3Railgun;
  e.powerups = 1 << cl::kQ3PowerHaste;
  e.flags = cl::kQ3EfFiring;
  client::q3_scene_add(scene, e);
  CHECK(scene.figures.size() == 1);
  const client::Q3SceneFigure& f = scene.figures[0];
  CHECK(f.entity == 3 && f.client == 3 && !f.own && f.firing && f.weapon == cl::kQ3Railgun);
  CHECK(f.origin.x == 100 && f.origin.z == 24);
  CHECK(f.pose.view[1] == 90 && f.pose.velocity[0] == 320 && f.pose.move_dir == 2);
  CHECK(f.pose.legs_anim == cl::kQ3LegsRun && f.pose.torso_anim == cl::kQ3TorsoAttack);
  CHECK(f.pose.haste && !f.pose.dead && f.pose.now_ms == 4000);

  e.flags = cl::kQ3EfDead;
  e.number = 70;  // a corpse wears its player's look
  client::q3_scene_add(scene, e);
  CHECK(scene.figures.size() == 2 && scene.figures[1].pose.dead && scene.figures[1].client == 3);
}

TEST(an_item_a_shot_and_a_hook_land_in_their_lists_where_their_paths_put_them) {
  client::Q3Scene scene;
  scene.time_ms = 2500;
  cl::Q3EntityState item = entity(40, cl::kQ3KindItem);
  item.model = 7;
  item.pos.base[1] = -64;
  client::q3_scene_add(scene, item);
  CHECK(scene.items.size() == 1 && scene.items[0].item == 7 && scene.items[0].origin.y == -64);

  cl::Q3EntityState rocket = entity(41, cl::kQ3KindMissile);
  rocket.weapon = cl::kQ3RocketLauncher;
  rocket.other_entity = 2;
  rocket.pos.kind = cl::kQ3TrLinear;
  rocket.pos.time = 2000;
  rocket.pos.delta[0] = 900;
  client::q3_scene_add(scene, rocket);
  cl::Q3EntityState hook = entity(42, cl::kQ3KindGrapple);
  client::q3_scene_add(scene, hook);
  CHECK(scene.shots.size() == 2);
  CHECK(scene.shots[0].origin.x == 450 && scene.shots[0].velocity.x == 900);
  CHECK(scene.shots[0].weapon == cl::kQ3RocketLauncher && scene.shots[0].owner == 2);
  CHECK(!scene.shots[0].hook && scene.shots[1].hook);
}

TEST(what_is_hidden_or_only_an_event_or_a_trigger_is_in_no_list) {
  client::Q3Scene scene;
  cl::Q3EntityState gone = entity(40, cl::kQ3KindItem);
  gone.flags = cl::kQ3EfNoDraw;
  gone.constant_light = 0x10ffffff;
  client::q3_scene_add(scene, gone);
  client::q3_scene_add(scene, entity(41, cl::kQ3KindEvents + 12));
  cl::Q3EntityState pad = entity(42, cl::kQ3KindPushTrigger);
  pad.constant_light = 0x10ffffff;
  client::q3_scene_add(scene, pad);
  client::q3_scene_add(scene, entity(43, cl::kQ3KindMover));
  CHECK(scene.figures.empty() && scene.items.empty() && scene.shots.empty());
  CHECK(scene.lights.empty());
}

TEST(a_carried_light_is_its_colour_and_four_units_a_step_of_reach) {
  client::Q3Scene scene;
  cl::Q3EntityState door = entity(50, cl::kQ3KindMover);
  door.pos.base[2] = 8;
  door.constant_light = 255 | 0 << 8 | 51 << 16 | 50 << 24;
  client::q3_scene_add(scene, door);
  CHECK(scene.lights.size() == 1);
  const client::Q3SceneLight& l = scene.lights[0];
  CHECK(l.entity == 50 && l.origin.z == 8 && l.reach == 200);
  CHECK(l.colour[0] == 1 && l.colour[1] == 0 && l.colour[2] == 0.2f);
  // The top bit set is still a reach, never a negative one.
  door.constant_light = int32_t(0xff000000u);
  client::q3_scene_add(scene, door);
  CHECK(scene.lights[1].reach == 1020);
}

TEST(the_viewers_own_figure_comes_off_the_player_state_and_not_while_watching_bodiless) {
  client::Q3Scene scene;
  scene.time_ms = 9000;
  cl::Q3PlayerState me = {};
  me.client = 5;
  me.stats[cl::kQ3StatHealth] = 80;
  me.origin[0] = 10, me.origin[1] = 20, me.origin[2] = 30;
  me.view_angles[0] = 15, me.view_angles[1] = 180;
  me.velocity[1] = -200;
  me.movement_dir = 6;
  me.weapon = cl::kQ3Shotgun;
  me.powerups[cl::kQ3PowerQuad] = 12000;
  client::q3_scene_own(scene, me);
  CHECK(scene.figures.size() == 1);
  const client::Q3SceneFigure& f = scene.figures[0];
  CHECK(f.own && f.entity == 5 && f.client == 5 && f.weapon == cl::kQ3Shotgun);
  CHECK(f.origin.x == 10 && f.origin.y == 20 && f.origin.z == 30);
  CHECK(f.pose.view[0] == 15 && f.pose.view[1] == 180 && f.pose.velocity[1] == -200);
  CHECK(f.pose.move_dir == 6 && !f.pose.dead && f.powers == 1 << cl::kQ3PowerQuad);

  me.stats[cl::kQ3StatHealth] = 0;
  client::q3_scene_own(scene, me);
  CHECK(scene.figures.size() == 2 && scene.figures[1].pose.dead);
  me.move_type = cl::kQ3MoveSpectator;
  client::q3_scene_own(scene, me);
  CHECK(scene.figures.size() == 2);
}

}  // namespace
