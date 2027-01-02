// RETURN TO CASTLE WOLFENSTEIN'S FIGHTS IN THE WORLD'S SHARED EFFECTS (the modern look): its
// blasts, rounds, blood, missiles and spent cases handed on as every game's are, so they burn,
// strike, bleed, smoke and bounce as in the other games.
//
//   rtcw_scene_fx(scene, {.release = r, .held = guns}, fx);       // each frame, before step_fx
//   effects.shared = rtcw_shared_fx(picture, classic, worn);      // what the game itself leaves
//   out rtcw_own_flights(scene.flights, worn, effects.shared, &own);    // the trails it still lays
//
// - **Always told, seldom drawn.** What is told here is the same in either look; the shared effects
//   draw none of it in the classic one, where the game's own drawing leaves nothing out.
// - **Once each.** A hit is told by its entity for as long as that is sent, and a gun's shots by
//   the count of its owner's events: `DemoFx::game_flown` keeps the turn last taken of each entity,
//   `DemoFx::game_shots` each figure's count, both only of what the last frame held.
// - **Everyone standing is told** (`DemoFx::game_figures`), players and cast alike, so a blast
// bends
//   round them (`r_explosions_bend 2`); the map's doors are in the frame's models already.
// - **The game's own stay** where they are a part of the level: what a map throws (rubble, smoke
//   and dust it asks for), burning parts and columns, a marker's dye, tracers, the panzerfaust's
//   tube, the dust off the walking dead. A gun's own flash
//   stays too, with the shared smoke about it: the shared flame is dark against a map in daylight.
//
// ge:summary This game's blasts, rounds, blood, trails and spent cases as shared effects
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shared_fx rtcw_scene_fx rtcw_effects_frame
// ge:keywords effects_frame shared-effects explosion blood shells muzzle-flash trails modern-look
// ge:skill render shooter
// ge:test tests/rtcw_shared_fx_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/effects/shells.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::classic::look {
struct Picture;
}

namespace shooters_edge::client {

// The code of Quake II's largest gun's blast among this game's own (RtcwHitKind and one more).
inline constexpr int32_t kRtcwGreatPlasma = 100;

struct RtcwFxFrom {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  std::span<const RtcwSceneHeld> held;  // by the release's weapon numbers
  RtcwEffects on{};                     // the player's: no blood, no cases
};
void rtcw_scene_fx(const RtcwScene& scene, const RtcwFxFrom& from, DemoFx& fx);
// The client module's `effects_frame`.
void rtcw_effects_frame(const DemoState& s, DemoFx& fx);
// The client module's `missiles_at`: the shots of `drawn`'s scene by their entities.
void rtcw_missiles_at(const DemoState& drawn, std::span<Missile> missiles);

// `lent`: the players hold another game's weapons, which throw and flash as that game's do.
RtcwShared rtcw_shared_fx(const ge::classic::look::Picture* picture, bool classic, bool lent);
void rtcw_own_flights(std::span<const RtcwSceneFlight> all, const ge::classic::RtcwWorn* wears,
                      const RtcwShared& shared, std::vector<RtcwSceneFlight>* own);
// Whether the shared effects draw and light this weapon's missile, so the game draws neither.
bool rtcw_shared_ball(const RtcwWornLook& look, const RtcwShared& shared);

// The fire at the muzzle of each weapon by the campaign's number, by the name it has in the shared
// table (FxModule::own_hand_fires), burning about its own flash; "": none.
// After them, those of the older games' weapons (rtcw_worn_fire).
std::span<const std::string_view> rtcw_hand_fires();
// The place of a worn weapon's fire among them; -1: none.
// `lent`: the row its own game names, for a weapon the table does not know by its model.
int32_t rtcw_worn_fire(const RtcwWornLook& look, std::string_view lent = {});
// An older game's weapon among all that can be worn; `kRtcwWornCases` past it is what a shot of it
// says its cases are (Effect::flash).
inline constexpr int32_t kRtcwWornCases = 16;
int32_t rtcw_worn_number(const RtcwWornLook& look);
bool rtcw_shared_muzzle(int32_t weapon);
// The cases a shot of that weapon throws; null: none (a blade, a tube).
const Ejection* rtcw_hand_cases(int32_t weapon);
// The round it fires, as the engine's strikes name it (ClientModule::told_round); empty: none.
std::string_view rtcw_round_name(int32_t weapon);
// How the cases of an Effect::flash leave (FxModule::flash_case).
const Ejection* rtcw_flash_case(int flash, bool monster);

}  // namespace shooters_edge::client
