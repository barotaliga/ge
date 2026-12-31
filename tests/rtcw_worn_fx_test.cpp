// Quake's and Quake II's weapons in this game leave their own games' marks: every weapon's end is
// known, a hit is told as that game's, and nothing of it is left to this game's own drawing.
//
// ge:summary Tests: worn weapons' ends, their hits, trails and rails as their own effects
// ge:keywords rtcw classic-remix rtcw_worn_fx worn-hits rail trail test
// ge:skill render classic testing

#include <algorithm>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_fx.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using Left = cl::RtcwWornLeft;

constexpr int32_t kShooter = 1;

int32_t weapon_of(const gc::RtcwWorn* worn, std::string_view arm) {
  for (int32_t w = 1; w < gc::kRtcwWeaponCount; ++w)
    if (const cl::RtcwWornLook* look = cl::rtcw_worn_look(worn, w);
        look != nullptr && look->arm == arm)
      return w;
  return 0;
}

int64_t told(const cl::DemoFx& fx, Left what) {
  return std::ranges::count_if(fx.effects, [what](const cl::Effect& e) {
    return e.name == cl::kRtcwWornFx && e.code == static_cast<int>(what);
  });
}

cl::RtcwScene scene_of(std::string_view id, std::string_view arm) {
  cl::RtcwScene scene;
  scene.time_ms = 1000;
  scene.worn = gc::rtcw_worn(id, gc::RtcwRelease::kSingle);
  cl::RtcwSceneFigure who;
  who.entity = kShooter;
  who.weapon = weapon_of(scene.worn, arm);
  scene.figures = {who};
  return scene;
}

cl::RtcwSceneHit hit_of(const cl::RtcwScene& scene, cl::RtcwHitKind kind, bool sent) {
  cl::RtcwSceneHit h;
  h.kind = kind;
  h.entity = 70;
  h.shooter = kShooter;
  h.way[2] = 1;
  if (sent) h.worn = scene.figures[0].weapon;
  return h;
}

void tell(const cl::RtcwScene& scene, cl::DemoFx& fx) {
  static const auto guns = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  cl::rtcw_scene_fx(scene, {.release = gc::RtcwRelease::kSingle, .held = guns}, fx);
}

}  // namespace

TEST(every_weapon_of_the_two_older_games_has_its_own_end_and_the_third_games_none) {
  for (const std::string_view id : cl::rtcw_worn_games()) {
    const gc::RtcwWorn* worn = gc::rtcw_worn(id, gc::RtcwRelease::kSingle);
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id)) {
      const cl::RtcwWornEnd* end = cl::rtcw_worn_end(worn, look);
      const std::string at = std::string(id) + " " + std::string(look.arm);
      CHECK_MSG((end == nullptr) == (id == "q3"), at);
      if (end == nullptr) continue;
      CHECK_MSG(end->body != Left::kNone, at);
      CHECK_MSG((end->wall == Left::kNone) == (look.line != cl::RtcwWornLine::kNone), at);
      CHECK_MSG(!look.smokes || (end->bursts && end->trail != Left::kNone), at);
    }
  }
}

TEST(a_round_on_a_wall_is_its_own_games_puff_and_not_this_games_hole) {
  for (const auto& [id, arm, left] :
       {std::tuple{"q1", "shotgun", Left::kPellet}, std::tuple{"q2", "machinegun", Left::kBullet2},
        std::tuple{"q2", "super shotgun", Left::kPellet2}}) {
    cl::RtcwScene scene = scene_of(id, arm);
    if (scene.worn == nullptr) continue;
    scene.hits = {hit_of(scene, cl::RtcwHitKind::kRound, false)};
    cl::DemoFx fx;
    tell(scene, fx);
    tell(scene, fx);
    CHECK_MSG(told(fx, left) == 1, arm);  // once, however long it is told
    CHECK_MSG(cl::rtcw_left_by_guest(scene, scene.hits[0]), arm);
    scene.worn = nullptr;
    CHECK_MSG(!cl::rtcw_left_by_guest(scene, scene.hits[0]), arm);
  }
}

TEST(a_rocket_bursts_on_a_body_too_and_a_nail_only_draws_blood_there) {
  cl::RtcwScene scene = scene_of("q1", "rocket launcher");
  if (scene.worn == nullptr) return;
  scene.hits = {hit_of(scene, cl::RtcwHitKind::kRocket, true)};
  scene.hits[0].body = 9;
  cl::DemoFx fx;
  tell(scene, fx);
  CHECK(told(fx, Left::kBlast) == 1 && told(fx, Left::kBlood) == 1);
  scene = scene_of("q1", "nailgun");
  scene.hits = {hit_of(scene, cl::RtcwHitKind::kBlade, true)};
  scene.hits[0].body = 9;
  cl::DemoFx nails;
  tell(scene, nails);
  CHECK(told(nails, Left::kNail) == 0 && told(nails, Left::kBlood) == 1);
}

TEST(a_rocket_in_flight_trails_over_the_stretch_it_flew_and_leaves_none_of_this_games_smoke) {
  cl::RtcwScene scene = scene_of("q2", "rocket launcher");
  if (scene.worn == nullptr) return;
  cl::RtcwSceneFlight f;
  f.entity = 80;
  f.worn = scene.figures[0].weapon;
  f.trail = cl::RtcwTrailKind::kSmoke;
  f.path.kind = ge::gen3::PathKind::linear;
  f.path.time = 900;
  f.path.delta = {1000, 0, 0};
  f.origin[0] = 100;
  scene.flights = {f};
  cl::DemoFx fx;
  fx.game_taken_ms = 950;
  tell(scene, fx);
  CHECK(told(fx, Left::kRocketTrail2) == 1);
  CHECK(std::abs(fx.effects.at(0).end.x - 50) < 0.01f && fx.effects.at(0).at.x == 100);
  std::vector<cl::RtcwSceneFlight> own;
  cl::rtcw_own_flights(scene.flights, scene.worn, {}, &own);
  CHECK(own.size() == 1 && own.at(0).trail == cl::RtcwTrailKind::kNone);
}

TEST(a_bolt_is_a_ball_of_light_in_the_modern_look_and_its_own_picture_in_the_classic_one) {
  cl::RtcwScene scene = scene_of("q2", "blaster");
  if (scene.worn == nullptr) return;
  cl::RtcwSceneFlight f;
  f.entity = 80;
  f.worn = scene.figures[0].weapon;
  scene.flights = {f};
  cl::DemoFx fx;
  tell(scene, fx);
  CHECK(fx.missiles.size() == 1 && fx.missiles.at(0).bolt && !fx.missiles.at(0).trail_only);
  std::vector<cl::RtcwSceneFlight> own;
  cl::rtcw_own_flights(scene.flights, scene.worn, {}, &own);
  CHECK(own.size() == 1);
  cl::rtcw_own_flights(scene.flights, scene.worn, {.trails = true}, &own);
  CHECK(own.empty());  // nor its light: the shared ball brings one
}

TEST(a_plasma_ball_trails_with_the_shared_effects_and_keeps_its_own_games_light) {
  cl::RtcwScene scene = scene_of("q3", "plasma gun");
  if (scene.worn == nullptr) return;
  cl::RtcwSceneFlight f;
  f.worn = scene.figures[0].weapon;
  scene.flights = {f};
  cl::DemoFx fx;
  tell(scene, fx);
  CHECK(fx.missiles.size() == 1 && fx.missiles.at(0).plasma && fx.missiles.at(0).trail_only);
  std::vector<cl::RtcwSceneFlight> own;
  cl::rtcw_own_flights(scene.flights, scene.worn, {.trails = true}, &own);
  CHECK(own.size() == 1);
}

TEST(a_railgun_lays_one_rail_a_shot) {
  cl::RtcwScene scene = scene_of("q2", "railgun");
  if (scene.worn == nullptr) return;
  scene.figures[0].own = true;
  scene.hand.shot_at_ms = 100;
  cl::DemoFx fx;
  tell(scene, fx);
  scene.hand.shot_at_ms = 1000;
  tell(scene, fx);
  tell(scene, fx);
  CHECK(told(fx, Left::kRail2) == 1);
}

TEST(a_held_bolt_is_told_every_frame_it_burns_and_ends_at_its_reach) {
  for (const std::string_view id : cl::rtcw_worn_games()) {
    if (id == "q2") continue;  // it has none
    cl::RtcwScene scene = scene_of(id, "lightning gun");
    if (scene.worn == nullptr) continue;
    const Left what = id == "q1" ? Left::kArc : Left::kArc3;
    scene.figures[0].own = true;
    cl::DemoFx fx;
    tell(scene, fx);
    CHECK_MSG(told(fx, what) == 0, std::string(id));
    scene.hand.firing = true;
    tell(scene, fx);
    tell(scene, fx);
    CHECK_MSG(told(fx, what) == 2, std::string(id));
    const cl::Effect& arc = fx.effects.back();
    CHECK(std::abs(arc.way.x - gc::rtcw_worn_arm(scene.worn, scene.figures[0].weapon)->reach) < 1);
  }
}

TEST(the_third_games_rail_is_told_apart_from_the_seconds) {
  cl::RtcwScene scene = scene_of("q3", "railgun");
  if (scene.worn == nullptr) return;
  scene.figures[0].own = true;
  scene.hand.shot_at_ms = 100;
  cl::DemoFx fx;
  tell(scene, fx);
  scene.hand.shot_at_ms = 1000;
  tell(scene, fx);
  CHECK(told(fx, Left::kRail3) == 1 && told(fx, Left::kRail2) == 0);
}
