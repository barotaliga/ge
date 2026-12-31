// WHAT QUAKE'S AND QUAKE II'S WEAPONS LEAVE WHEN THEY ARE FIRED HERE (`cr_items q1`, `q2`): those
// games' own specks, balls of fire, smoke, blood and rails, thrown by the effects the two games
// themselves use. (Quake III Arena's own drawer comes with its weapons: gpu_rtcw_lender.hpp.)
//
//   rtcw_tell_worn_hit(scene, hit, fx), rtcw_tell_worn_flights(scene, since, fx),
//   rtcw_tell_worn_rail(scene, who, fx)                 // the scene's half: each a named effect
//   rtcw_worn_effect(h, s, t, out)      // the effects' half (gpu_rtcw_worn_fx.hpp):
//   FxModule::effect
//
// - **One name, a number**: every one is `kRtcwWornFx`, its `code` a RtcwWornLeft.
// - **Each effect's own switch** decides between the two looks: with the modern one on (r_hits,
//   r_explosions, r_blood, r_trails) the shared effects are told of the same thing apart
//   (rtcw_shared_fx.hpp) and nothing is thrown here, but for a bolt's burn and the rail, which
//   Quake II's own effects draw in either look.
//
// ge:summary Quake's and Quake II's own puffs, blasts, blood, trails and rails for a remix here
// ge:keywords rtcw classic-remix cr_items worn-fx worn-hits rtcwwornleft gunshot-puff
// ge:keywords rocket-trail rail told-effects
// ge:skill render classic
// ge:test tests/rtcw_worn_fx_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"

namespace shooters_edge::client {

inline constexpr std::string_view kRtcwWornFx = "rtcw_worn";

enum class RtcwWornLeft : uint8_t {
  kNone,
  kPellet,  // Quake's: a round's end, or the axe's
  kNail,
  kGreatNail,
  kBlood,
  kBlast,
  kFireTrail,
  kSmokeTrail,
  kPellet2,  // Quake II's from here on
  kBullet2,
  kBolt2,
  kBlood2,
  kRocketBlast2,
  kGrenadeBlast2,
  kGreatBlast2,
  kRocketTrail2,
  kGrenadeTrail2,
  kBoltTrail2,
  kRail2,
  kArc,   // Quake's again: lightning, for as long as it is held
  kArc3,  // Quake III Arena's, whose own drawer shows everything else
  kRail3,
};

// What such a weapon leaves where it struck, in a body and on a wall alike; kNone: nothing.
struct RtcwWornEnd {
  RtcwWornLeft wall = RtcwWornLeft::kNone, body = RtcwWornLeft::kNone, trail = RtcwWornLeft::kNone;
  bool bursts = false;  // `wall` is left on a body as well
};
// null: a weapon of neither game.
const RtcwWornEnd* rtcw_worn_end(const ge::classic::RtcwWorn* worn, const RtcwWornLook& look);

// Whether the hit was one of those games' weapon's: this game's own marks are not for it.
bool rtcw_left_by_guest(const RtcwScene& scene, const RtcwSceneHit& hit);
void rtcw_tell_worn_hit(const RtcwScene& scene, const RtcwSceneHit& hit, bool bleeds, DemoFx& fx);
// The stretch each missile of theirs flew since `since_ms`.
void rtcw_tell_worn_flights(const RtcwScene& scene, int32_t since_ms, DemoFx& fx);
// A shot of `who` just now: a rail, if that is what they hold.
void rtcw_tell_worn_rail(const RtcwScene& scene, const RtcwSceneFigure& who, DemoFx& fx);
// The lightning of everyone who fires it, each frame: `end` the eye it is aimed from, `way` its aim
// as long as it reaches, up to the first body; `count` 0 the viewer's own.
void rtcw_tell_worn_arcs(const RtcwScene& scene, DemoFx& fx);
// The rail a guest monster fired, and its lightning for as long as it is told.
void rtcw_tell_guest_rail(const RtcwGuestLine& line, DemoFx& fx);
void rtcw_tell_guest_arcs(const RtcwScene& scene, DemoFx& fx);

}  // namespace shooters_edge::client
