// QUAKE III'S SHOTS AND BLASTS FOR THE SHARED EFFECTS: its frame comes sorted in its own scene
// (q3_scene.hpp), not in the shared entities and temporary entities, so the enhanced trails and
// explosions (r_trails, r_explosions) would never see a rocket of its. This adds them to a
// demo's effects (client/demos/demo_fx.hpp) every frame:
//
// - THE SHOTS IN FLIGHT: a rocket flies as a rocket, a grenade (a proximity mine too) as a grenade;
//   the other shots keep the game's own looks.
// - THE BLASTS AND HITS: a rocket's or a grenade's ball of fire, and a bullet's hit on a wall,
//   once each, by when it began on the scene's clock (`DemoFx::game_taken_ms`); a clock run back
//   takes them again from there.
//
// The shared effects take them only while their switch is on (world_fx.hpp's
// FxModule::shots_enhanced_only); then the game's drawer leaves out its own of the same
// (q3_shared_fx): one trail, one ball, one light.
//
// ge:summary Quake III's rockets, grenades and their blasts fed to the shared enhanced effects
// ge:keywords q3 effects_frame q3_scene_fx shared-effects enhanced-trails enhanced-explosions
// ge:keywords rocket grenade blast r_trails r_explosions q3_shared_fx
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_demo_fx_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/effects/shells.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"

namespace ge::classic::look {
struct Picture;
}

namespace shooters_edge::client {

// `scene`'s rockets and grenades in flight put in `fx.missiles` (after what is there), and its
// blasts begun since `fx.game_taken_ms` appended to `fx.explosions`.
void q3_scene_fx(const Q3Scene& scene, DemoFx& fx);
// The client module's `effects_frame`: `s`'s scene when the frame is Quake III's.
void q3_effects_frame(const DemoState& s, DemoFx& fx);
// The client module's `missiles_at`: the shots of `drawn`'s scene by their entities.
void q3_missiles_at(const DemoState& drawn, std::span<Missile> missiles);

// Whether `weapon` is one of Quake's or Quake II's worn in its slot (the server's `sv_wear`): its
// shots, hits, blasts and lights are the shared effects' in every look, told as that game tells
// them and drawn as its own, and the game's drawer leaves out its own of them all.
bool q3_worn_fx(const server::Q3Wear* wear, int32_t weapon);
// Whether any is: the blood such a match draws is that game's.
bool q3_worn_fx(const server::Q3Wear* wear);

// The shot and blast whose look the shared effects draw in place of the game's own under
// `picture` (its enhanced switches in the modern look); all false in the classic look, and for a
// world read for the classic look (`classic`) whatever look `picture` names now.
struct Q3SharedFx {
  bool trails = false;      // rockets' and grenades' smoke and a rocket's light
  bool explosions = false;  // their balls of fire, films and lights
  bool scorches = false;    // and the marks those leave (r_explosions with r_decals)
  bool hits = false;        // bullets' hits on walls (r_hits)
  bool holes = false;       // and the holes and burns they leave (r_hits with r_decals)
  bool blood = false;       // blood where a body is struck (r_blood)
  bool shells = false;      // the spent cases a shot throws (r_shells)
  bool muzzles = false;     // the fire on the viewer's own gun's muzzle (r_muzzleflash_smoke)
  bool warps = false;       // a player's arrival and departure (r_warps)
  bool beams = false;       // the lightning gun's bolt as the shared live beam (r_beams)
  bool burns = false;       // and the line it burns where it lands (r_beams with r_decals)
  bool bubbles = false;     // the bubbles shots and missiles leave under water (r_bubbles)
};
Q3SharedFx q3_shared_fx(const ge::classic::look::Picture* picture, bool classic);
// The name of the bubbles a shot or a missile leaves under water, a named trail sent as its line
// (Effect::line: `end` where it left, `at` as far as it went; `count` units between bubbles).
inline constexpr std::string_view kQ3BubblesTrail = "q3_bubbles";
// The name of a rail's line, a named trail from the muzzle (`at`) to where it ended (`end`),
// `colour` its shooter's (0xRRGGBB): the shared strand under r_beams.
inline constexpr std::string_view kQ3RailStrand = "q3_rail";
// A shot's bubbles one every this many units under water, a missile's one every this many.
inline constexpr int32_t kQ3ShotBubbleSpace = 32, kQ3MissileBubbleSpace = 8;
// A missile whose own drawer draws it but whose trail is the shared strand under r_trails (the
// nails'), or that is a ball of light of ours from end to end then (the plasma's, the BFG's).
bool q3_shared_trail(int32_t weapon);
// The round `weapon` strikes a wall with, as the engine's strikes name it (render/strike.hpp), in
// place of its own hit and mark there; "" for a weapon that fires none.
std::string_view q3_round_name(int32_t weapon);
// A shotgun's `spread` (its shot's event: muzzle, aim, seed) as its pellets' rounds for the shared
// effects, each sent as its line (Effect::line): blood on the first living body it meets but its
// shooter's, else a hit where the walls stop it.
void q3_pellet_rounds(const Q3Scene& scene, const Q3SceneEffect& spread, DemoFx& fx);
// A shot of `weapon` the shared effects fly (a rocket, a grenade, a proximity mine).
bool q3_shared_shot(int32_t weapon);
// A weapon whose blast is the shared effects': those shots', and the BFG's burst of plasma, which
// goes out with the kind `kQ3PlasmaBlast` (DemoFx::explosion_codes; the others' is 0).
bool q3_shared_blast(int32_t weapon);
inline constexpr uint8_t kQ3PlasmaBlast = 1;
// A weapon whose bullets' hits the shared effects draw (the machine gun, the shotgun, the chain
// gun, and the nail gun's nails).
bool q3_shared_hit(int32_t weapon);
// Each gun's muzzle fire by its weapon number as the classic table names it (FxModule::
// own_hand_fires; "": none, its own flash stays): the guns that burn powder, the energy weapons'
// light their own.
std::span<const std::string_view> q3_hand_fires();
// Whether the shared muzzle fire burns on `weapon`'s muzzle in place of its own flash.
bool q3_shared_muzzle(int32_t weapon);
// The cases a shot of `weapon` throws in the shared effects (FxModule::flash_case): the machine
// gun's brass, the shotgun's two hulls; null for the rest.
const Ejection* q3_flash_case(int weapon, bool monster);

}  // namespace shooters_edge::client
