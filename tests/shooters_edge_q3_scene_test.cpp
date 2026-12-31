// Tests: Quake III Arena's frame sorted for a drawer
// (games/shooters_edge/games/q3/client/q3_scene.cpp): each kind lands in its list at its place on
// its path, hidden things in none, a carried light read off its four bytes, and the viewer's own
// figure off the player state.
//
// ge:summary Tests: Quake III Arena's snapshot entities sorted into figures, items, shots, lights
// ge:keywords test q3 scene q3_scene_add q3_scene_own figure item missile light
// ge:skill shooter testing
// ge:test tests/shooters_edge_q3_scene_test.cpp
#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"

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
  // The mark that flips when a figure is put somewhere at once comes through as it stands.
  CHECK(!scene.figures[0].jump_mark && !scene.figures[1].jump_mark);
  e.flags = cl::kQ3EfTeleportBit;
  client::q3_scene_add(scene, e);
  CHECK(scene.figures[2].jump_mark);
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
  CHECK(scene.shots[0].launch.x == 900 && !scene.shots[0].resting && scene.shots[1].resting);
  // A grenade in its arc falls faster than it was thrown, and keeps the way it left.
  cl::Q3EntityState grenade = entity(43, cl::kQ3KindMissile);
  grenade.pos.kind = cl::kQ3TrGravity;
  grenade.pos.time = 2000;
  grenade.pos.delta[0] = 300, grenade.pos.delta[2] = 200;
  client::q3_scene_add(scene, grenade);
  CHECK(scene.shots[2].launch.z == 200 && scene.shots[2].velocity.z < 200);
  CHECK(scene.items.empty() || scene.items[0].back_ms == -1);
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

TEST(a_placed_model_and_what_a_mover_carries_are_props_and_ride_between_snapshots) {
  client::Q3Scene scene;
  scene.time_ms = 1000;
  cl::Q3EntityState lift = entity(50, cl::kQ3KindMover);
  lift.solid = 0xffffff;  // its own model is the map's brushes
  lift.model = 3;
  lift.model2 = 9;
  lift.pos.base[2] = 64;
  client::q3_scene_add(scene, lift);
  cl::Q3EntityState placed = entity(51, cl::kQ3KindGeneral);
  placed.model = 12;
  client::q3_scene_add(scene, placed);
  client::q3_scene_add(scene, entity(52, cl::kQ3KindMover));  // nothing named: no prop
  CHECK(scene.props.size() == 2);
  if (scene.props.size() != 2) return;
  CHECK(scene.props[0].entity == 50 && scene.props[0].model == 9 && scene.props[0].origin.z == 64);
  CHECK(scene.props[1].entity == 51 && scene.props[1].model == 12);
  client::Q3Scene before = scene;
  before.time_ms = 950;
  before.props[0].origin.z = 56;
  before.props[0].angles.y = 350;
  scene.props[0].angles.y = 10;
  client::q3_scene_glide(before, 0.5f, scene);
  CHECK(scene.props[0].origin.z == 60 && scene.props[0].angles.y == 360);
}

TEST(a_team_base_is_a_base_with_its_side_its_obelisks_state_and_its_own_angles) {
  client::Q3Scene scene;
  cl::Q3EntityState marker = entity(60, cl::kQ3KindTeam);
  marker.model = cl::kQ3TeamBlue;
  marker.frame = 2;  // destroyed
  marker.model2 = 140;
  marker.angles[1] = 270;  // as the map turned it; its turning path stays still
  marker.pos.base[0] = -480;
  client::q3_scene_add(scene, marker);
  CHECK(scene.bases.size() == 1);
  if (scene.bases.size() != 1) return;
  const client::Q3SceneBase& b = scene.bases[0];
  CHECK(b.entity == 60 && b.team == cl::kQ3TeamBlue && b.state == 2 && b.health == 140);
  CHECK(b.angles.y == 270 && b.origin.x == -480);
  CHECK(scene.props.empty() && scene.items.empty());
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

TEST(a_fresh_spread_gives_eleven_lines_and_a_firing_lightning_gun_one_each_frame) {
  client::Q3Scene scene;
  client::Q3SceneEffect spread;
  spread.kind = client::Q3EffectKind::spread;
  spread.fresh = true;
  spread.at = {100, 0, 50}, spread.to = {8292, 0, 50}, spread.number = 77, spread.owner = 3;
  scene.effects.push_back(spread);
  client::Q3SceneFigure f;
  f.client = 5, f.origin = {0, 0, 0}, f.weapon = cl::kQ3LightningGun, f.firing = true;
  f.pose.view = {0, 90, 0};  // level, along +y
  scene.figures.push_back(f);
  client::q3_scene_lines(scene);
  CHECK(scene.lines.size() == 12);
  for (size_t i = 0; i < 11; i++) {
    const client::Q3SceneLine& l = scene.lines[i];
    CHECK(l.weapon == cl::kQ3Shotgun && l.owner == 3 && l.from.x == 100.0f && l.to.x > 1000.0f);
  }
  CHECK(scene.lines[0].to.y != scene.lines[1].to.y || scene.lines[0].to.z != scene.lines[1].to.z);
  const client::Q3SceneLine& bolt = scene.lines[11];
  CHECK(bolt.weapon == cl::kQ3LightningGun && bolt.owner == 5);
  CHECK(bolt.from.z == 26.0f && bolt.from.y == 14.0f);  // the eye, 14 units along the view
  CHECK(bolt.to.y > 781.9f && bolt.to.y < 782.1f && bolt.to.z == 26.0f);
  // A spread seen before, a dead figure and one not firing give none.
  client::Q3Scene later;
  spread.fresh = false;
  later.effects.push_back(spread);
  f.firing = false;
  later.figures.push_back(f);
  f.firing = true, f.pose.dead = true;
  later.figures.push_back(f);
  client::q3_scene_lines(later);
  CHECK(later.lines.empty());
}

TEST(a_player_sent_moving_on_stands_at_its_start_unless_smooth_clients_draws_it_along) {
  cl::Q3EntityState e = entity(3, cl::kQ3KindPlayer);
  e.pos.kind = cl::kQ3TrLinearStop;
  e.pos.time = 3980, e.pos.duration = 50;
  e.pos.base[0] = 100;
  e.pos.delta[0] = 1000;  // units a second
  client::Q3Scene plain;
  plain.time_ms = 4000;
  client::q3_scene_add(plain, e);
  CHECK(plain.figures[0].origin.x == 100);  // where it was sent from
  client::q3_scene_run_on(plain, 20);       // and it stays there however late the next frame is
  CHECK(plain.figures[0].origin.x == 100);
  client::Q3Scene smooth;
  smooth.time_ms = 4000, smooth.runs_on = true;
  client::q3_scene_add(smooth, e);
  CHECK(std::fabs(smooth.figures[0].origin.x - 120) < 1e-3);  // 20 ms along its line
  client::Q3Scene late = smooth;
  client::q3_scene_run_on(late, 20);
  CHECK(std::fabs(late.figures[0].origin.x - 140) < 1e-3);
  client::q3_scene_run_on(smooth, 500);  // no farther than the line's 50 ms
  CHECK(std::fabs(smooth.figures[0].origin.x - 150) < 1e-3);
}

TEST(true_lightning_turns_the_own_bolt_towards_the_view) {
  client::Q3Scene scene;
  client::Q3SceneFigure own, other;
  own.client = 1, own.own = true, own.weapon = cl::kQ3LightningGun, own.firing = true;
  own.pose.view = {0, 350, 0};  // the server's: 10 degrees to the right of +x
  other = own;
  other.client = 2, other.own = false;
  scene.figures = {own, other};
  client::q3_scene_lines(scene);
  const auto aim_yaw = [](const client::Q3SceneLine& l) {
    return std::atan2(l.to.y - l.from.y, l.to.x - l.from.x) * 180 / 3.14159265;
  };
  CHECK(std::fabs(aim_yaw(scene.lines[0]) + 10) < 0.01);
  // Off: the server's aim kept.
  client::q3_scene_true_bolt(scene, {0, 20, 0}, 0);
  CHECK(std::fabs(aim_yaw(scene.lines[0]) + 10) < 0.01);
  // Half way from 350 to 20 the short way round: 5 degrees; the other player's bolt untouched.
  client::q3_scene_true_bolt(scene, {0, 20, 0}, 0.5f);
  CHECK(std::fabs(aim_yaw(scene.lines[0]) - 5) < 0.01);
  CHECK(std::fabs(aim_yaw(scene.lines[1]) + 10) < 0.01);
  client::q3_scene_true_bolt(scene, {0, 20, 0}, 1);
  CHECK(std::fabs(aim_yaw(scene.lines[0]) - 20) < 0.01);
}

TEST(a_hook_out_past_arms_reach_draws_a_line_back_to_its_holder) {
  client::Q3Scene scene;
  client::Q3SceneFigure holder;
  holder.entity = 5, holder.client = 5, holder.origin = {0, 0, 24};
  scene.figures = {holder};
  client::Q3SceneShot hook;
  hook.hook = true, hook.owner = 5, hook.origin = {40, 0, 44};  // still within arm's reach
  scene.shots = {hook};
  client::q3_scene_lines(scene);
  CHECK(scene.lines.empty());
  scene.shots[0].origin = {300, 0, 44};
  client::q3_scene_lines(scene);
  CHECK(scene.lines.size() == 1 && scene.lines[0].weapon == cl::kQ3GrapplingHook);
  // From six units under the eye (level look: straight down), to the hook.
  CHECK(std::fabs(scene.lines[0].from.z - 44) < 1e-4f && scene.lines[0].to.x == 300);
  CHECK(scene.lines[0].owner == 5);
  // Another's hook, or a shot that is no hook, draws none.
  scene.lines.clear();
  scene.shots[0].owner = 9;
  client::q3_scene_lines(scene);
  CHECK(scene.lines.empty());
}

TEST(a_scene_glides_between_two_snapshots_and_snaps_what_jumped) {
  client::Q3Scene before, after;
  before.time_ms = 1000, after.time_ms = 1100;
  // A figure walking and turning through north, one teleported, one new; the viewer's own.
  client::Q3SceneFigure walker;
  walker.entity = 3, walker.origin = {0, 0, 0}, walker.pose.view = {0, 350, 0};
  client::Q3SceneFigure jumper;
  jumper.entity = 4, jumper.origin = {100, 0, 0};
  before.figures = {walker, jumper};
  walker.origin = {40, 0, 0}, walker.pose.view = {0, 10, 0};
  jumper.origin = {120, 0, 0}, jumper.jump_mark = true;
  client::Q3SceneFigure fresh;
  fresh.entity = 5, fresh.origin = {7, 7, 7};
  after.figures = {walker, jumper, fresh};
  // An item bobbing up that came back 60 ms before the newer snapshot, a rocket, its light, and
  // a thing gone too far to have glided.
  before.items = {{.entity = 70, .item = 10, .origin = {0, 0, 0}}};
  after.items = {{.entity = 70, .item = 10, .origin = {0, 0, 8}, .back_ms = 60}};
  before.shots = {{.entity = 80, .weapon = cl::kQ3RocketLauncher, .origin = {0, 0, 0}},
                  {.entity = 81, .weapon = cl::kQ3RocketLauncher, .origin = {0, 0, 0}}};
  after.shots = {{.entity = 80, .weapon = cl::kQ3RocketLauncher, .origin = {90, 0, 0}},
                 {.entity = 81, .weapon = cl::kQ3RocketLauncher, .origin = {900, 0, 0}}};
  before.lights = {{.entity = 80, .origin = {0, 0, 0}}};
  after.lights = {{.entity = 80, .origin = {90, 0, 0}}, {.entity = -1, .origin = {5, 5, 5}}};
  // A rail a quarter gone that began 200 ms before the newer snapshot, a burst begun between
  // the two, and one the newer snapshot began.
  after.effects = {
      {.born_ms = 900, .age = 0.25f}, {.born_ms = 1080, .age = 0.1f}, {.born_ms = 1100}};
  client::Q3Scene drawn = after;
  client::q3_scene_glide(before, 0.5f, drawn);
  CHECK(drawn.time_ms == 1050);
  CHECK(drawn.effects[0].age == 0.25f * 0.75f && drawn.effects[0].born_ms == 900);
  CHECK(drawn.effects[1].age == 0 && drawn.effects[2].age == 0);  // not begun yet: at its start
  CHECK(drawn.figures[0].origin.x == 20 && drawn.figures[0].pose.view[1] == 360);
  CHECK(drawn.figures[0].pose.now_ms == 1050);
  CHECK(drawn.figures[1].origin.x == 120);  // put there at once: never between
  CHECK(drawn.figures[2].origin.x == 7);
  CHECK(drawn.items[0].origin.z == 4 && drawn.items[0].back_ms == 10);
  CHECK(drawn.shots[0].origin.x == 45 && drawn.shots[1].origin.x == 900);
  CHECK(drawn.lights[0].origin.x == 45 && drawn.lights[1].origin.x == 5);
  // At the newer snapshot's own moment nothing moves.
  client::Q3Scene whole = after;
  client::q3_scene_glide(before, 1.0f, whole);
  CHECK(whole.time_ms == 1100 && whole.figures[0].origin.x == 40);
}

TEST(a_muzzle_flash_starts_at_its_snapshot_and_lasts_twenty_ms_on_the_drawn_clock) {
  // Snapshots 50 ms apart: the shot is new to the one at 1050.
  client::Q3SceneFigure f;
  f.entity = 1, f.client = 1, f.weapon = cl::kQ3Machinegun;
  client::Q3Scene a, b, c;
  a.time_ms = 1000, b.time_ms = 1050, c.time_ms = 1100;
  f.fired_ms = f.flash_ms = 400, f.shot_stamp = 600;
  a.figures = {f};
  f.fired_ms = f.flash_ms = 0, f.shot_stamp = 1050;
  b.figures = {f};
  f.fired_ms = f.flash_ms = 50;
  c.figures = {f};
  const auto flash_at = [](const client::Q3Scene& from, const client::Q3Scene& to, float t) {
    client::Q3Scene drawn = to;
    client::q3_scene_glide(from, t, drawn);
    return drawn.figures[0].flash_ms;
  };
  const auto lit = [](int32_t ms) { return cl::q3_flash_shown(cl::kQ3Machinegun, false, ms); };
  CHECK(!lit(flash_at(a, b, 0.5f)));  // not yet: the drawn clock has not reached the shot
  CHECK(lit(flash_at(a, b, 1.0f)));   // the snapshot's own moment
  CHECK(flash_at(b, c, 0.2f) == 10 && lit(10));
  CHECK(flash_at(b, c, 0.4f) == 20 && lit(20));
  CHECK(!lit(flash_at(b, c, 0.6f)));  // 30 ms on: out, however many frames that was
}

TEST(a_gliding_figures_lightning_starts_from_where_it_is_drawn) {
  client::Q3Scene before, after;
  before.time_ms = 0, after.time_ms = 100;
  client::Q3SceneFigure f;
  f.entity = 1, f.client = 1, f.weapon = cl::kQ3LightningGun, f.firing = true;
  before.figures = {f};
  f.origin = {64, 0, 0};
  after.figures = {f};
  client::q3_scene_lines(after);
  client::Q3Scene drawn = after;
  client::q3_scene_glide(before, 0.25f, drawn);
  CHECK(drawn.lines.size() == 1 && after.lines.size() == 1);
  CHECK(drawn.lines[0].from.x == after.lines[0].from.x - 48);
}
