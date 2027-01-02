// Return to Castle Wolfenstein's fights fed to the shared effects: a hit is taken once however long
// its entity is told, a shot once by its owner's events, missiles fly for the frame they are in,
// and what the shared effects draw the game leaves out in the modern look alone.
//
// ge:summary Tests: this game's blasts, rounds, blood, cases and trails for the shared effects
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shared_fx rtcw_scene_fx shared-effects
// ge:keywords explosion blood shells trails muzzle-flash test
// ge:skill shooter render testing

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#endif

namespace shooters_edge::client {
extern const ClientModule rtcw_client_module;  // rtcw_module.cpp
}

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

cl::RtcwSceneHit hit_of(cl::RtcwHitKind kind, int32_t entity, float x) {
  cl::RtcwSceneHit h;
  h.kind = kind;
  h.entity = entity;
  h.at[0] = x;
  h.way[2] = 1;
  return h;
}

cl::RtcwSceneFigure body_of(int32_t entity, int32_t weapon = gc::kRtcwWeaponMp40) {
  cl::RtcwSceneFigure f;
  f.entity = entity;
  f.weapon = weapon;
  return f;
}

// One frame of `scene` as the campaign tells it.
void told(const cl::RtcwScene& scene, cl::DemoFx& fx) {
  static const std::vector<cl::RtcwSceneHeld> guns = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  cl::rtcw_scene_fx(scene, {.release = gc::RtcwRelease::kSingle, .held = guns}, fx);
}

int64_t cases_in(const cl::DemoFx& fx) {
  return std::ranges::count_if(fx.effects, [](const cl::Effect& e) { return e.flash >= 0; });
}

int64_t blood_in(const cl::DemoFx& fx) {
  return std::ranges::count(fx.effects, cl::EffectKind::blood, &cl::Effect::kind);
}

}  // namespace

TEST(a_blast_is_taken_once_while_it_is_told_and_again_when_its_entity_tells_another) {
  cl::RtcwScene scene;
  scene.time_ms = 1000;
  scene.hits = {hit_of(cl::RtcwHitKind::kGrenade, 70, 10)};
  cl::DemoFx fx;
  told(scene, fx);
  scene.time_ms = 1050;
  told(scene, fx);
  CHECK(fx.explosions.size() == 1 && fx.explosion_codes.size() == 1);
  scene.hits[0].turn = 1;
  told(scene, fx);
  CHECK(fx.explosions.size() == 2);
  scene.time_ms = -5000;  // a recording taken far back
  told(scene, fx);
  CHECK(fx.explosions.size() == 3);
}

TEST(only_what_burns_or_goes_off_of_a_maps_effects_is_a_blast) {
  constexpr int32_t kFire = 1, kSmoke = 4, kRubble = 8;
  cl::RtcwScene scene;
  scene.hits = {hit_of(cl::RtcwHitKind::kEffect, 70, 0), hit_of(cl::RtcwHitKind::kEffect, 71, 0)};
  scene.hits[0].shows = kSmoke | kRubble;
  scene.hits[1].shows = kFire;
  cl::DemoFx fx;
  told(scene, fx);
  CHECK(fx.explosions.size() == 1 && fx.effects.empty());
}

TEST(a_round_strikes_a_wall_from_its_shooters_side_and_a_body_bleeds_along_the_blow) {
  cl::RtcwScene scene;
  scene.figures = {body_of(1), body_of(2)};
  scene.figures[1].origin[0] = 200;
  cl::RtcwSceneHit wall = hit_of(cl::RtcwHitKind::kRound, 70, 300);
  wall.shooter = 1;
  cl::RtcwSceneHit flesh = hit_of(cl::RtcwHitKind::kInBody, 71, 200);
  flesh.shooter = 1, flesh.body = 2;
  scene.hits = {wall, flesh};
  cl::DemoFx fx;
  told(scene, fx);
  CHECK(fx.effects.size() == 2);
  if (fx.effects.size() != 2) return;
  CHECK(fx.effects[0].kind == cl::EffectKind::impact && fx.effects[0].round == "round.bullet");
  CHECK(fx.effects[0].end.x > 0 && fx.effects[0].end.z > 30);  // his gun, not his feet
  CHECK(fx.effects[1].kind == cl::EffectKind::blood && fx.effects[1].way.x > 0.9f);
}

TEST(neither_the_viewer_nor_the_walking_dead_bleed_and_no_one_does_with_the_blood_off) {
  cl::RtcwScene scene;
  scene.figures = {body_of(1), body_of(2), body_of(3)};
  scene.figures[0].own = true;
  scene.figures[1].character = static_cast<int32_t>(gc::RtcwCastCharacter::kZombie);
  for (int32_t n = 0; n < 3; ++n) {
    scene.hits.push_back(hit_of(cl::RtcwHitKind::kInBody, 70 + n, 0));
    scene.hits.back().body = n + 1;
  }
  cl::DemoFx fx;
  told(scene, fx);
  CHECK(blood_in(fx) == 1);
  cl::RtcwEffects off;
  off.blood = false;
  cl::DemoFx dry;
  cl::rtcw_scene_fx(scene, {.release = gc::RtcwRelease::kSingle, .held = {}, .on = off}, dry);
  CHECK(blood_in(dry) == 0);
}

TEST(each_shot_throws_its_case_once_and_none_of_those_fired_before_it_was_seen) {
  cl::RtcwScene scene;
  scene.time_ms = 1000;
  scene.figures = {body_of(5), body_of(6, gc::kRtcwWeaponPanzerfaust)};
  for (cl::RtcwSceneFigure& f : scene.figures) f.events = 2, f.shots = 0b1111;
  cl::DemoFx fx;
  told(scene, fx);
  CHECK(cases_in(fx) == 0);
  for (cl::RtcwSceneFigure& f : scene.figures) f.events = 4;
  told(scene, fx);
  told(scene, fx);
  CHECK(cases_in(fx) == 2);  // the gun's; the tube throws none
}

TEST(missiles_that_smoke_or_glow_fly_for_the_shared_trails_and_the_game_keeps_the_others) {
  cl::RtcwScene scene;
  scene.flights.resize(3);
  scene.flights[0].entity = 70, scene.flights[0].trail = cl::RtcwTrailKind::kSmoke;
  scene.flights[1].entity = 71, scene.flights[1].trail = cl::RtcwTrailKind::kRibbon;
  scene.flights[2].entity = 72, scene.flights[2].trail = cl::RtcwTrailKind::kNone;
  cl::DemoFx fx;
  told(scene, fx);
  CHECK(fx.missiles.size() == 2);
  if (fx.missiles.size() == 2) CHECK(!fx.missiles[0].grenade && fx.missiles[1].grenade);
  std::vector<cl::RtcwSceneFlight> own;
  cl::rtcw_own_flights(scene.flights, nullptr, {}, &own);
  CHECK(own.size() == 3);
  cl::rtcw_own_flights(scene.flights, nullptr, {.trails = true}, &own);
  CHECK(own.size() == 1 && own[0].entity == 72);
}

TEST(a_recordings_missiles_are_put_where_the_picture_between_two_frames_has_them) {
  auto view = std::make_shared<cl::RtcwDemoView>();
  view->scene.flights.resize(2);
  view->scene.flights[1].entity = 70, view->scene.flights[1].origin[0] = 125;
  cl::DemoState drawn;
  drawn.module = &cl::rtcw_client_module, drawn.module_view = view;
  std::vector<cl::Missile> missiles(2);
  missiles[0].entity = 70, missiles[0].origin = {100, 0, 0};
  missiles[1].entity = 71, missiles[1].origin = {7, 0, 0};
  cl::rtcw_missiles_at(drawn, missiles);
  CHECK(missiles[0].origin.x == 125 && missiles[1].origin.x == 7);
}

TEST(the_game_leaves_out_what_is_shared_in_the_modern_look_alone) {
  gc::look::Picture picture;
  picture.classic = false;
  const cl::FxSwitches on = cl::fx_switches(picture);
  const cl::RtcwShared modern = cl::rtcw_shared_fx(&picture, false, false);
  CHECK(modern.explosions == on.explosions && modern.trails == on.trails);
  CHECK(modern.muzzles == on.muzzles && modern.shells == on.shells);
  const cl::RtcwShared lent = cl::rtcw_shared_fx(&picture, false, true);
  // A borrowed weapon's own fire and cases are the shared ones of its game.
  CHECK(!lent.muzzles && lent.lent_fires == on.muzzles && lent.shells == on.shells);
  CHECK(lent.arcs == modern.arcs && lent.explosions == on.explosions);
  for (const cl::RtcwShared& none :
       {cl::rtcw_shared_fx(&picture, true, false), cl::rtcw_shared_fx(nullptr, false, false)})
    CHECK(!none.trails && !none.explosions && !none.hits && !none.blood && !none.shells &&
          !none.muzzles && !none.holes && !none.scorches);
}

TEST(every_gun_with_a_flash_has_its_fire_and_the_silenced_and_the_blades_have_none) {
  CHECK(cl::rtcw_shared_muzzle(gc::kRtcwWeaponMp40));
  CHECK(cl::rtcw_shared_muzzle(gc::kRtcwWeaponPanzerfaust));
  for (const int32_t quiet : {gc::kRtcwWeaponNone, gc::kRtcwWeaponKnife, gc::kRtcwWeaponSten,
                              gc::kRtcwWeaponSilencer, gc::kRtcwWeaponTesla})
    CHECK(!cl::rtcw_shared_muzzle(quiet));
  CHECK(!cl::rtcw_shared_muzzle(-1) && !cl::rtcw_shared_muzzle(1000));
  CHECK(cl::rtcw_flash_case(0, false) != nullptr && cl::rtcw_flash_case(99, false) == nullptr);
}

TEST(every_borrowed_weapon_has_a_number_of_its_own_and_a_gun_its_games_fire) {
  int32_t next = 0;
  for (const std::string_view id : cl::rtcw_worn_games())
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id)) {
      CHECK(cl::rtcw_worn_number(look) == next++);
      const int32_t fire = cl::rtcw_worn_fire(look);
      CHECK(fire == -1 || static_cast<size_t>(fire) < cl::rtcw_hand_fires().size());
    }
  CHECK(cl::rtcw_worn_number({}) == -1 && cl::rtcw_worn_fire({}) == -1);
  for (const std::string_view id : {"q1", "q2"})
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id))
      if (look.arm == "super shotgun") CHECK_MSG(cl::rtcw_worn_fire(look) >= 0, std::string(id));
}

#if SE_BUILT_Q2
TEST(a_hook_out_is_told_each_frame_with_its_owner_and_its_cable_only_from_a_little_way_off) {
  cl::RtcwScene scene;
  scene.time_ms = 1000;
  scene.figures = {body_of(4)};
  cl::RtcwSceneHook hook;
  hook.owner = 4;
  hook.at[0] = 300;
  scene.hooks = {hook};
  cl::DemoFx fx;
  told(scene, fx);
  CHECK(fx.hooks.size() == 1 && fx.hooks[0].owner == 5 && fx.hooks[0].at.x == 300);
  CHECK(fx.effects.size() == 1 && fx.effects[0].entity == 5 && fx.effects[0].end.x == 300);
  // At his hand there is no room for a cable, and the hand still has to know that it is out.
  scene.hooks[0].at[0] = 10;
  scene.hooks[0].at[2] = 40;
  told(scene, fx);
  CHECK(fx.hooks.size() == 1 && fx.effects.size() == 1);
  scene.hooks.clear();
  told(scene, fx);
  CHECK(fx.hooks.empty());
}

TEST(the_lent_hook_flies_as_ours_and_is_no_gun_on_the_ground) {
  const cl::RtcwOwnThing* row = cl::rtcw_own_thing(gc::kQ2HookFiles.hook);
  CHECK(row != nullptr && row->flies == "shot_hook" && row->lies.empty() && !row->gun);
}
#endif
