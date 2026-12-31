// Quake III's shots, blasts and hits fed to the shared effects: rockets and grenades fly, the
// other shots and the hook stay the game's own; each blast or bullet's hit is taken once however
// many frames show it, and again after a seek back.
//
// ge:summary Tests: Quake III's rockets, grenades and blasts for the shared enhanced effects
// ge:keywords q3 q3_scene_fx effects_frame shared-effects rocket grenade blast test
// ge:skill shooter render testing

#include <algorithm>
#include <memory>
#include <string>

#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

cl::Q3SceneShot shot_of(int32_t entity, int32_t weapon) {
  cl::Q3SceneShot s;
  s.entity = entity;
  s.weapon = weapon;
  s.origin = {float(entity), 2, 3};
  return s;
}

cl::Q3SceneEffect blast_of(int32_t weapon, int32_t born_ms, bool ball = true) {
  cl::Q3SceneEffect e;
  e.kind = cl::Q3EffectKind::burst;
  e.weapon = weapon;
  e.ball = ball;
  e.born_ms = born_ms;
  e.at = {float(born_ms), 0, 0};
  return e;
}

// The effects but the bubbles' trails.
std::vector<cl::Effect> but_bubbles(const cl::DemoFx& fx) {
  std::vector<cl::Effect> out;
  for (const cl::Effect& e : fx.effects)
    if (e.name != cl::kQ3BubblesTrail) out.push_back(e);
  return out;
}

}  // namespace

TEST(rockets_and_grenades_fly_for_the_shared_effects_and_the_balls_leave_only_a_trail) {
  cl::Q3Scene scene;
  scene.shots = {shot_of(70, gc::kQ3RocketLauncher), shot_of(71, gc::kQ3GrenadeLauncher),
                 shot_of(72, gc::kQ3PlasmaGun), shot_of(73, gc::kQ3Bfg)};
  cl::Q3SceneShot hook = shot_of(74, gc::kQ3GrapplingHook);
  hook.hook = true;
  scene.shots.push_back(hook);
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.missiles.size() == 4);  // the hook flies on its own
  if (fx.missiles.size() != 4) return;
  CHECK(fx.missiles[2].trail_only && fx.missiles[2].plasma && !fx.missiles[2].rocket);
  CHECK(fx.missiles[3].trail_only && fx.missiles[3].bfg && !fx.missiles[3].rocket);
  CHECK(fx.missiles[0].entity == 70 && fx.missiles[0].rocket && !fx.missiles[0].grenade);
  CHECK(fx.missiles[1].entity == 71 && fx.missiles[1].rocket && fx.missiles[1].grenade);
  CHECK(fx.missiles[0].origin.x == 70.0f);
}

TEST(another_games_hook_is_told_as_the_shared_cable_from_its_owner_while_it_flies) {
  cl::Q3Scene scene;
  scene.time_ms = 1000;
  scene.figures.push_back({.entity = 2, .client = 2, .origin = {0, 0, 24}});
  scene.shots.push_back(
      {.weapon = gc::kQ3GrapplingHook, .owner = 2, .origin = {400, 0, 50}, .model = 7});
  cl::q3_scene_lines(scene);
  CHECK(scene.lines.size() == 1u);
  CHECK(scene.lines[0].cable);
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  const auto told = std::ranges::find(fx.effects, cl::kHookCable, &cl::Effect::name);
  CHECK(told != fx.effects.end());
  if (told == fx.effects.end()) return;
  CHECK(told->kind == cl::EffectKind::named_trail);  // what the shared loop takes a cable as
  CHECK(told->entity == 3);
  CHECK(told->end.x == 400.0f);
  // The game's own hook in flight has no line yet, and never this one.
  scene.lines.clear();
  scene.shots[0].model = 0;
  cl::q3_scene_lines(scene);
  CHECK(scene.lines.empty());
}

TEST(our_saw_bites_every_tenth_of_a_second_it_is_held_and_our_bomb_burns_its_fuse) {
  cl::Q3Scene scene;
  scene.wear = shooters_edge::server::q3_wear("se");
  CHECK(scene.wear != nullptr);
  cl::Q3SceneFigure fig;
  fig.entity = fig.client = 3;
  fig.weapon = gc::kQ3Gauntlet;
  fig.firing = true;
  scene.figures = {fig};
  scene.shots = {shot_of(71, gc::kQ3GrenadeLauncher)};
  scene.time_ms = 1000;
  cl::DemoFx fx;
  const auto bites = [&] {
    return std::ranges::count_if(fx.effects,
                                 [](const cl::Effect& e) { return e.round == "round.saw"; });
  };
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.missiles.size() == 1 && fx.missiles[0].fuse && fx.missiles[0].fuse_at.x < 70);
  CHECK(bites() == 1);
  if (fx.effects.empty()) return;
  CHECK_MSG(fx.effects[0].line && fx.effects[0].at.x == 64,  // its reach, ahead of him
            std::string(fx.effects[0].round) + " at " + std::to_string(fx.effects[0].at.x));
  scene.time_ms = 1050;
  cl::q3_scene_fx(scene, fx);
  CHECK(bites() == 1);
  scene.time_ms = 1100;
  cl::q3_scene_fx(scene, fx);
  CHECK(bites() == 2);
  cl::Q3SceneFigure other;  // a body in its way: his own hits say so
  other.entity = other.client = 4;
  other.origin = {40, 0, 0};
  scene.figures.push_back(other);
  scene.time_ms = 1300;
  cl::q3_scene_fx(scene, fx);
  CHECK(bites() == 2);
  scene.figures.pop_back();
  scene.wear = nullptr;  // the game's own: its fist and its grenade
  scene.time_ms = 1500;
  cl::q3_scene_fx(scene, fx);
  CHECK(bites() == 2 && !fx.missiles.back().fuse);
}

TEST(a_burning_body_throws_its_flames_ten_times_a_second_until_it_is_dead) {
  cl::Q3Scene scene;
  cl::Q3SceneFigure fig;
  fig.entity = fig.client = 3;
  fig.marks = gc::kQ3EfAlight;
  scene.figures = {fig};
  cl::DemoFx fx;
  const auto flames = [&] {
    return std::ranges::count_if(fx.effects,
                                 [](const cl::Effect& e) { return e.name == "ge_burning"; });
  };
  for (scene.time_ms = 1000; scene.time_ms < 1500; scene.time_ms += 25) cl::q3_scene_fx(scene, fx);
  CHECK_MSG(flames() == 5, std::to_string(flames()));
  scene.figures[0].pose.dead = true;
  scene.time_ms = 2000;
  cl::q3_scene_fx(scene, fx);
  CHECK_MSG(flames() == 5, std::to_string(flames()));
}

TEST(a_blast_is_taken_once_however_many_frames_show_it_and_again_after_a_seek_back) {
  cl::Q3Scene scene;
  scene.time_ms = 1000;
  scene.effects = {blast_of(gc::kQ3RocketLauncher, 990), blast_of(gc::kQ3PlasmaGun, 990),
                   blast_of(gc::kQ3Machinegun, 995, false)};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.explosions.size() == 1 && fx.explosions[0].x == 990.0f);
  scene.time_ms = 1050;  // the same blast still burning, and a grenade's new one
  scene.effects.push_back(blast_of(gc::kQ3GrenadeLauncher, 1040));
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.explosions.size() == 2 && fx.explosions[1].x == 1040.0f);
  cl::q3_scene_fx(scene, fx);  // the frame drawn again
  CHECK(fx.explosions.size() == 2);
  scene.time_ms = 20;  // a seek back to the start: what goes off from there is new
  scene.effects = {blast_of(gc::kQ3RocketLauncher, 15)};
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.explosions.size() == 3 && fx.explosions[2].x == 15.0f);
}

TEST(a_bullets_hit_on_a_wall_is_a_hit_for_the_shared_effects_once) {
  cl::Q3Scene scene;
  scene.time_ms = 2000;
  scene.effects = {blast_of(gc::kQ3Machinegun, 1990, false),
                   blast_of(gc::kQ3PlasmaGun, 1990, false), blast_of(gc::kQ3Nailgun, 1995, false)};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 3 && fx.explosions.empty());  // plasma's and a nail's are hits too
  if (fx.effects.size() == 3) {
    CHECK(fx.effects[0].kind == cl::EffectKind::impact && fx.effects[0].round == "round.bullet");
    CHECK(fx.effects[1].kind == cl::EffectKind::impact && fx.effects[1].round == "round.plasma");
    CHECK(fx.effects[2].kind == cl::EffectKind::impact && fx.effects[2].at.x == 1995.0f);
    CHECK(fx.effects[2].round == "round.spike");
  }
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 3);
}

TEST(the_shared_beam_burns_the_lightning_guns_mark_only_with_r_decals) {
  ge::classic::look::Picture p;
  CHECK(cl::q3_shared_fx(&p, false).beams && cl::q3_shared_fx(&p, false).burns);
  p.ce.decals = false;
  CHECK(cl::q3_shared_fx(&p, false).beams && !cl::q3_shared_fx(&p, false).burns);
  CHECK(!cl::q3_shared_fx(&p, true).beams);  // a world read for the classic look: its own
}

TEST(a_body_struck_is_blood_for_the_shared_effects_once) {
  cl::Q3Scene scene;
  scene.time_ms = 2000;
  cl::Q3SceneEffect blood;
  blood.kind = cl::Q3EffectKind::blood;
  blood.born_ms = 1995;
  blood.at = {7, 8, 9};
  scene.effects = {blood};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 1 && fx.effects[0].kind == cl::EffectKind::blood);
  CHECK(fx.effects[0].at.y == 8.0f);
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 1);
}

TEST(a_machine_guns_shot_throws_the_shared_cases_once_however_many_scenes_show_it) {
  cl::Q3Scene scene;
  scene.time_ms = 2000;
  cl::Q3SceneFigure fig;
  fig.entity = 3;
  fig.weapon = gc::kQ3Machinegun;
  fig.fired_ms = 0;
  fig.shot_stamp = 1990;
  cl::Q3SceneFigure rail = fig;
  rail.entity = 4;
  rail.weapon = gc::kQ3Railgun;
  scene.figures = {fig, rail};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 1 && fx.effects[0].flash == gc::kQ3Machinegun);
  CHECK(cl::q3_flash_case(gc::kQ3Machinegun, false) != nullptr);
  CHECK(cl::q3_flash_case(gc::kQ3Railgun, false) == nullptr);
  scene.time_ms = 2010;  // the next scene glided between the same snapshots
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 1);
  scene.figures[0].shot_stamp = 2090;  // the next shot
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 2);
}

TEST(a_players_teleport_flash_is_a_warp_for_the_shared_effects_once) {
  cl::Q3Scene scene;
  scene.time_ms = 3000;
  cl::Q3SceneEffect in;
  in.kind = cl::Q3EffectKind::flash;
  in.owner = 2;
  in.number = 1;
  in.born_ms = 2990;
  in.at = {10, 20, 30};
  cl::Q3SceneEffect out = in;
  out.owner = 5;
  out.number = 0;
  scene.effects = {in, out};
  cl::Q3SceneFigure own;
  own.entity = 2;
  own.own = true;
  cl::Q3SceneFigure corpse;
  corpse.entity = 70;  // a body of its own, past the clients
  scene.figures = {own, corpse};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.game_figures_on && fx.game_own == 3 && fx.game_figures.size() == 1);
  CHECK(fx.game_warps.size() == 2);
  if (fx.game_warps.size() != 2) return;
  CHECK(fx.game_warps[0].entity == 3 && fx.game_warps[0].arriving);
  CHECK(fx.game_warps[1].entity == 6 && !fx.game_warps[1].arriving);
  scene.time_ms = 3010;  // the same flashes in the next scene: taken already
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.game_warps.empty());
}

TEST(a_rails_hit_is_a_slugs_strike_and_a_bfgs_ball_burns_the_wall_once) {
  cl::Q3Scene scene;
  scene.time_ms = 2000;
  cl::Q3SceneEffect rail = blast_of(gc::kQ3Railgun, 1990, false);
  rail.mark = cl::Q3Mark::energy;
  rail.facing = {0, 0, 1};
  cl::Q3SceneEffect bfg = blast_of(gc::kQ3Bfg, 1991);
  bfg.mark = cl::Q3Mark::burn;
  cl::Q3SceneEffect lightning = blast_of(gc::kQ3LightningGun, 1992, false);
  lightning.mark = cl::Q3Mark::hole;  // its own mark stays
  scene.effects = {rail, bfg, lightning};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == 2);
  // Its burst is the shared blast too, of plasma.
  CHECK(fx.explosions.size() == 1 && fx.explosion_codes.size() == 1);
  CHECK(fx.explosion_codes[0] == cl::kQ3PlasmaBlast);
  CHECK(fx.effects[0].kind == cl::EffectKind::impact && fx.effects[0].round == "round.slug");
  CHECK(fx.effects[0].at.x == 1990.0f && fx.effects[0].way.z == 1.0f);
  CHECK(fx.effects[1].kind == cl::EffectKind::impact && fx.effects[1].round == "round.great");
  CHECK(cl::q3_round_name(gc::kQ3PlasmaGun) == "round.plasma");
  CHECK(cl::q3_round_name(gc::kQ3LightningGun).empty());
  cl::q3_scene_fx(scene, fx);  // the same scene again
  CHECK(fx.effects.size() == 2);
}

TEST(a_shotguns_pellets_go_to_the_shared_effects_as_their_lines_once) {
  cl::Q3Scene scene;
  scene.time_ms = 3000;
  cl::Q3SceneEffect shot;
  shot.kind = cl::Q3EffectKind::spread;
  shot.owner = 1;
  shot.number = 7;
  shot.born_ms = 2990;
  shot.at = {0, 0, 0};
  shot.to = {1000, 0, 0};
  scene.effects = {shot};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(but_bubbles(fx).size() == size_t(gc::kQ3PelletCount));
  for (const cl::Effect& e : but_bubbles(fx)) {
    CHECK(e.line && e.kind == cl::EffectKind::impact && e.end.x == 0.0f);
    CHECK(e.at.x > 1000.0f);  // out in the open: the walls are the shared effects' to find
  }
  cl::q3_scene_fx(scene, fx);  // the same scene again
  CHECK(but_bubbles(fx).size() == size_t(gc::kQ3PelletCount));
  // A body standing in the way bleeds where the pellets meet it; the shooter's own does not.
  cl::Q3SceneFigure body;
  body.client = 2;
  body.origin = {200, 0, 0};
  cl::Q3SceneFigure own;
  own.client = 1;
  scene.figures = {body, own};
  scene.effects[0].born_ms = 2995;
  cl::q3_scene_fx(scene, fx);
  const std::vector<cl::Effect> rounds = but_bubbles(fx);
  int blood = 0;
  for (size_t i = gc::kQ3PelletCount; i < rounds.size(); ++i)
    if (rounds[i].kind == cl::EffectKind::blood) {
      ++blood;
      CHECK(rounds[i].at.x >= 184.0f && rounds[i].at.x <= 216.0f);  // in its box
    }
  CHECK(blood > 0);
}

TEST(a_lightning_guns_bolt_is_the_shared_beam_as_its_line_stopped_at_a_body) {
  cl::Q3Scene scene;
  scene.time_ms = 4000;
  scene.lines.push_back(
      {.weapon = gc::kQ3LightningGun, .owner = 1, .from = {0, 0, 0}, .to = {768, 0, 0}});
  scene.lines.push_back({.weapon = gc::kQ3Shotgun, .owner = 2, .from = {0, 0, 0}, .to = {9, 0, 0}});
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == size_t{1});
  const cl::Effect& beam = fx.effects[0];
  CHECK(beam.kind == cl::EffectKind::beam && beam.line && beam.entity == 2);
  CHECK(beam.at.x == 0.0f && beam.end.x == 768.0f);  // the walls are the shared effects' to find
  cl::q3_scene_fx(scene, fx);                        // the same moment again: not sent twice
  CHECK(fx.effects.size() == size_t{1});
  // Held a moment later, it is sent anew, stopped at the body in its way but not its shooter's.
  cl::Q3SceneFigure body;
  body.client = 3;
  body.origin = {300, 0, 0};
  cl::Q3SceneFigure own;
  own.client = 1;
  scene.figures = {body, own};
  scene.time_ms = 4050;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == size_t{2});
  CHECK(fx.effects[1].end.x >= 284.0f && fx.effects[1].end.x <= 316.0f);
}

TEST(shots_and_missiles_send_their_bubbles_as_lines_which_r_bubbles_keeps_as_the_engines) {
  cl::Q3Scene scene;
  scene.time_ms = 5000;
  cl::Q3SceneEffect rail = blast_of(gc::kQ3Railgun, 4990, false);
  rail.from_muzzle = true;
  rail.to = {0, 0, 0};  // its muzzle
  rail.at = {320, 0, 0};
  scene.effects = {rail};
  cl::Q3SceneShot rocket = shot_of(80, gc::kQ3RocketLauncher);
  rocket.velocity = {900, 0, 0};
  scene.shots = {rocket};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);             // the rocket new to the frame: no stretch flown yet
  CHECK(fx.effects.size() == size_t{2});  // its bubbles, and its slug in the wall
  const cl::Effect shot = fx.effects[0];
  CHECK(fx.effects[1].kind == cl::EffectKind::impact && fx.effects[1].round == "round.slug");
  CHECK(shot.kind == cl::EffectKind::named_trail && shot.name == cl::kQ3BubblesTrail);
  CHECK(shot.line && shot.end.x == 0.0f && shot.at.x == 320.0f);
  CHECK(shot.count == cl::kQ3ShotBubbleSpace);
  scene.time_ms = 5100;  // a tenth of a second on: the rail's taken, the rocket flew 90 units
  scene.shots[0].origin.x += 90;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.effects.size() == size_t{3});
  CHECK(fx.effects[2].count == cl::kQ3MissileBubbleSpace);
  CHECK(fx.effects[2].end.x > 79.0f && fx.effects[2].end.x < 81.0f);  // from where it was
  CHECK(fx.effects[2].at.x > 169.0f && fx.effects[2].at.x < 171.0f);
  // The shared loop's row: the engine's rising bubbles under r_bubbles, one every 32 units of the
  // stretch it kept, else none of its own (the drawer's bubbles stand).
  const cl::FxModule& q3 = cl::fx_of("q3");
  cl::FxState s;
  cl::Effect wet = shot;
  wet.line = false;
  const double p[3] = {0, 0, 0};
  cl::FxFrame out;
  CHECK(q3.named_trail(cl::FxScene{}, s, wet, p, p, 1.0, out) && s.own_bubbles.empty());
  s.on.bubbles = true;
  CHECK(q3.named_trail(cl::FxScene{}, s, wet, p, p, 1.0, out));
  CHECK(s.own_bubbles.size() >= size_t{9} && s.own_bubbles.size() <= size_t{10});
  for (const cl::FxState::OwnBubble& b : s.own_bubbles) {
    CHECK(b.b.at[0] >= 0 && b.b.at[0] < 320 && b.b.vel[2] > 0 && b.born == 1.0);
    CHECK(b.b.life >= 1.0 && b.b.life <= 1.25);
  }
  q3.place_bubbles(s, 100, 1.5, out);
  CHECK(out.models.size() == s.own_bubbles.size());
  q3.place_bubbles(s, 100, 3.0, out);  // all risen and gone
  CHECK(s.own_bubbles.empty());
  cl::Effect other = wet;
  other.name = "q3_other";
  CHECK(!q3.named_trail(cl::FxScene{}, s, other, p, p, 1.0, out));
}

TEST(the_games_own_figures_stand_in_the_shared_scene_for_what_burns_them) {
  // Quake III's players are its own figures, no models of ours: the shared loop is told where
  // each stands (r_burning burns them in lava and fumes them in slime as it does a model).
  cl::Q3Scene scene;
  cl::Q3SceneFigure fig;
  fig.entity = 4;
  fig.origin = {100, 200, 300};
  fig.pose.view[1] = 90;
  scene.figures = {fig};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  const cl::DemoState state;
  cl::FxScene shared;
  cl::demo_fx_scene(state, fx, nullptr, ge::render::FrameView{}, shared);
  CHECK(shared.game_bodies.size() == size_t{1});
  if (shared.game_bodies.empty()) return;
  CHECK(shared.game_bodies[0].entity == 5 && shared.game_bodies[0].modelindex == 0);
  CHECK(shared.game_bodies[0].origin.z == 300.0f && shared.game_bodies[0].angles.y == 90.0f);
  fx.game_figures_on = false;  // a game whose figures are models of ours: none of its own
  cl::demo_fx_scene(state, fx, nullptr, ge::render::FrameView{}, shared);
  CHECK(shared.game_bodies.empty());
}

TEST(a_clip_from_the_middle_of_a_match_opens_with_nothing_arriving) {
  cl::FxScene scene;
  const std::vector<cl::Body> bodies = {{1, {100, 0, 0}, true}, {2, {0, 100, 0}, true}};
  scene.bodies = bodies;
  scene.own = 1;
  scene.bonuses = 5;  // taken before the clip
  const auto first = [&](bool within) {
    cl::FxState s;
    s.palette.assign(768, 128);
    s.on.warps = true;
    if (within) cl::fx_begin_within(scene, s);
    cl::FxFrame out;
    cl::step_fx(scene, s, 5.0, 0.01, out);
    return std::pair{out.arrival_s, s.bonus};
  };
  const auto [came, gold] = first(false);
  CHECK(came >= 0 && gold > 0);  // without it: his arrival's flash and the pickup's
  const auto [stays, none] = first(true);
  CHECK(stays < 0 && none == 0);
}

TEST(a_shotgun_blast_leaves_one_hole_a_pellet) {
  // One shot from the hall's middle down at its floor, in the open air: the bubbles its lines would
  // leave under water are no rounds, and mark nothing.
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v46, &bytes, &error),
            error);
  const std::unique_ptr<cl::LoadedMap> map = cl::map_from_bytes(bytes, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (map == nullptr) return;
  // The fixture draws its floor but has no brushes: one under the hall (its top at 0), in every
  // leaf.
  ge::bsp::Map& m = map->bsp.map;
  m.brushes = {{uint32_t(m.brush_sides.size()), 6, 1}};
  const float slab_lo[3] = {0, 0, -16}, slab_hi[3] = {512, 384, 0};
  for (int axis = 0; axis < 3; ++axis)
    for (const float out_way : {-1.0f, 1.0f}) {
      ge::bsp::Plane plane{};
      plane.n[axis] = out_way;
      plane.d = out_way > 0 ? slab_hi[axis] : -slab_lo[axis];
      m.brush_sides.push_back({uint32_t(m.planes.size())});
      m.planes.push_back(plane);
    }
  m.leaf_brushes = {0};
  for (ge::bsp::Leaf& leaf : m.leaves) leaf.first_brush = 0, leaf.brushes = 1;
  cl::Q3SceneEffect spread;
  spread.kind = cl::Q3EffectKind::spread;
  spread.weapon = gc::kQ3Shotgun;
  spread.at = {256, 192, 128};
  spread.to = gc::q3_shot_event_aim({0.1f, 0, -0.995f});
  spread.number = 77;
  spread.owner = 0;
  cl::DemoFx fx;
  cl::q3_pellet_rounds(cl::Q3Scene{}, spread, fx);
  const cl::DemoState state;
  cl::FxScene shared;
  cl::demo_fx_scene(state, fx, map.get(), ge::render::FrameView{}, shared);
  cl::FxState s;
  s.palette.assign(768, 128);
  s.on.hits = s.on.decals = true;
  cl::FxFrame out;
  cl::step_fx(shared, s, 1.0, 0.01, out);
  const auto holes = std::ranges::count_if(
      out.strikes, [](const cl::RoundHit& h) { return h.round.crater_m > 0; });
  CHECK_MSG(holes == gc::kQ3PelletCount, std::to_string(holes));
}

// Quake's weapons worn are told as Quake tells them: no ball of plasma, no rail, no slug.
TEST(quakes_worn_weapons_strike_as_quakes) {
  const shooters_edge::server::Q3Wear* wear = shooters_edge::server::q3_wear("q1");
  if (wear == nullptr) return;  // a build without Quake
  cl::Q3Scene scene;
  scene.time_ms = 2000;
  scene.wear = wear;
  scene.shots = {shot_of(70, gc::kQ3PlasmaGun), shot_of(71, gc::kQ3RocketLauncher)};
  cl::Q3SceneEffect blood = blast_of(gc::kQ3Machinegun, 1993, false);
  blood.kind = cl::Q3EffectKind::blood;
  scene.effects = {blast_of(gc::kQ3PlasmaGun, 1990, false), blast_of(gc::kQ3RocketLauncher, 1991),
                   blast_of(gc::kQ3Machinegun, 1992, false), blood, blast_of(gc::kQ3Bfg, 1994)};
  scene.lines = {{.weapon = gc::kQ3LightningGun, .owner = 0, .from = {}, .to = {100, 0, 0}}};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.game_wear == "q1");
  CHECK(fx.missiles.size() == 2 && fx.missiles[0].worn && !fx.missiles[0].bolt);
  CHECK(!fx.missiles[0].rocket && fx.missiles[1].rocket && fx.missiles[1].worn);
  // The rocket's blast is Quake's; the BFG, which Quake has no weapon for, stays the game's own.
  CHECK(fx.explosion_codes.size() == 2 && fx.explosion_codes[0] == cl::kWornBlast);
  CHECK(fx.explosion_codes[1] == cl::kQ3PlasmaBlast);
  const std::vector<cl::Effect> told = but_bubbles(fx);
  CHECK(told.size() == 4);
  CHECK(told[0].kind == cl::EffectKind::spike && told[0].worn && told[0].round.empty());
  CHECK(told[1].kind == cl::EffectKind::impact && told[1].worn);
  CHECK(told[2].kind == cl::EffectKind::blood && told[2].worn && told[2].q2_specks == 0);
  CHECK(told[3].kind == cl::EffectKind::beam && told[3].worn && told[3].code == 6);
  scene.wear = nullptr;
  cl::DemoFx own;
  cl::q3_scene_fx(scene, own);
  CHECK(own.game_wear.empty() && own.explosion_codes[0] == 0 && !own.missiles[0].worn);
}

// Quake II's by its own: a bolt's flare, a puff of its specks, its rail's coil; and the blaster's
// bolt alone streaks, by the gun held where it was first seen.
TEST(quake_twos_worn_weapons_strike_as_quake_twos) {
  const shooters_edge::server::Q3Wear* wear = shooters_edge::server::q3_wear("q2");
  if (wear == nullptr) return;  // a build without Quake II
  cl::Q3Scene scene;
  scene.time_ms = 2000;
  scene.wear = wear;
  scene.figures.resize(1);
  scene.figures[0].weapon = gc::kQ3Gauntlet;
  scene.figures[0].origin = {70, 2, 3};
  scene.shots = {shot_of(70, gc::kQ3PlasmaGun)};
  cl::Q3SceneEffect rail = blast_of(gc::kQ3Railgun, 1992, false);
  rail.kind = cl::Q3EffectKind::rail;
  scene.effects = {blast_of(gc::kQ3PlasmaGun, 1990, false), blast_of(gc::kQ3GrenadeLauncher, 1991),
                   rail, blast_of(gc::kQ3Railgun, 1993, false),
                   blast_of(gc::kQ3Machinegun, 1994, false)};
  cl::DemoFx fx;
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.missiles.size() == 1 && fx.missiles[0].bolt && fx.missiles[0].streak);
  CHECK(fx.explosion_codes.size() == 1 && fx.explosion_codes[0] == (cl::kWornBlast | 8));
  const std::vector<cl::Effect> told = but_bubbles(fx);
  CHECK(told.size() == 3);  // the rail's own end leaves nothing
  CHECK(told[0].name == "te_blaster" && told[1].name == "te_railtrail");
  CHECK(told[2].kind == cl::EffectKind::impact && told[2].q2_specks == 40);
  // The gun changed while the bolt flies: it streaks still. A bolt of the hyperblaster's does not.
  scene.time_ms = 2050;
  scene.figures[0].weapon = gc::kQ3PlasmaGun;
  scene.shots.push_back(shot_of(72, gc::kQ3PlasmaGun));
  fx.missiles.clear();
  cl::q3_scene_fx(scene, fx);
  CHECK(fx.missiles.size() == 2 && fx.missiles[0].streak && !fx.missiles[1].streak);
}

// The chaingun in the lightning gun's slot throws no bolt.
TEST(a_worn_chaingun_draws_no_bolt) {
  cl::Q3Scene scene;
  scene.figures.resize(1);
  scene.figures[0].weapon = gc::kQ3LightningGun;
  scene.figures[0].firing = true;
  cl::q3_scene_lines(scene);
  CHECK(scene.lines.size() == 1);
  scene.lines.clear();
  scene.wear = shooters_edge::server::q3_wear("q2");
  cl::q3_scene_lines(scene);
  CHECK(scene.lines.size() == (scene.wear == nullptr ? size_t(1) : size_t(0)));
}

// At quality 0 the shared loop draws a worn weapon's shots and leaves the game's own to its drawer.
TEST(the_classic_look_draws_the_worn_weapons_effects_alone) {
  cl::DemoFx fx;
  fx.game_wear = "q1";
  fx.explosions = {{0, 0, 0}, {64, 0, 0}};
  fx.explosion_codes = {0, cl::kWornBlast};
  cl::Effect own, worn;
  own.kind = worn.kind = cl::EffectKind::impact;
  worn.worn = true;
  cl::DemoState s;
  s.module = cl::client_module("q3");
  ge::render::FrameView view{};
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame out;
  cl::demo_fx_scene(s, fx, nullptr, view, scene);
  cl::step_fx(scene, state, 1, 0.01, out);
  CHECK(state.lit.size() == 1 && state.lit[0].map_at.x == 64.0f);
  const size_t blast = out.births.size();
  CHECK(blast > 0);
  fx.effects = {own};
  cl::demo_fx_scene(s, fx, nullptr, view, scene);
  cl::step_fx(scene, state, 1.01, 0.01, out);
  CHECK(out.births.empty());
  fx.effects.push_back(worn);
  cl::demo_fx_scene(s, fx, nullptr, view, scene);
  cl::step_fx(scene, state, 1.02, 0.01, out);
  CHECK(out.births.size() == 20);  // Quake's: twenty specks a pellet
}
