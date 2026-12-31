// WHAT THE PLAYER OF RETURN TO CASTLE WOLFENSTEIN HAS SET OF ITS EFFECTS: how long spent cases,
// marks and stains last, whether blood, shadows, glows and particles are seen at all.
//
//   add_rtcw_effect_cvars(c.cvars(), rtcw_effects());   // while the game is loaded
//   RtcwEffects now = rtcw_effects();                   // the drawn level, once a frame
//   p.until_ms = s.now + rtcw_case_ms(now, release);
//
// Where the campaign and a match differ, a setting of -1 leaves each its own.
//
// ge:summary Return to Castle Wolfenstein's effect settings: cases, marks, stains, shadows, glows
// ge:keywords rtcw rtcw_effects add_rtcw_effect_cvars cg_brasstime cg_marktime cg_bloodtime
// ge:keywords cg_shadows cg_coronas cg_coronafardist cg_wolfparticles effect-switches
// ge:skill console render
// ge:test tests/rtcw_effects_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::console {
class Cvars;
}  // namespace ge::console

namespace shooters_edge::client {

// Which of them the world's shared effects show in this game's place (rtcw_shared_fx.hpp); its own
// drawing leaves those out. None in the classic look.
struct RtcwShared {
  bool trails = false;      // rockets' and grenades' smoke, and a rocket's light
  bool explosions = false;  // blasts' fire, smoke and chips
  bool scorches = false;    // and what they burn on the ground
  bool hits = false;        // what a round knocks off a wall
  bool holes = false;       // and the hole it leaves
  bool blood = false;       // what a struck body spurts, and its stains
  bool shells = false;      // spent cases
  bool muzzles = false;     // the fire at the viewer's own muzzle
  bool lent_fires = false;  // the same at the muzzle of an older game's weapon in his hands
  bool arcs = false;        // an older game's lightning
};

struct RtcwEffects {
  int32_t cases_ms = -1;   // cg_brassTime
  int32_t marks_ms = -1;   // cg_marktime
  int32_t stains_s = 120;  // cg_bloodTime
  int32_t shadows = 1;     // cg_shadows: 1 soft, unless the lights throw one; 2 cast; 0: no ripples
  int32_t glows = 1;       // cg_coronas: 2 from however far
  float glows_reach = 1536;      // cg_coronafardist
  bool particles = true;         // cg_wolfparticles
  float particles_reach = 1024;  // cg_particleDist
  int32_t particles_thin = 0;    // cg_particleLOD: one in so many is drawn; under 2: all
  int32_t blink_ms = 100;        // cg_blinktime
  bool scenery = true;           // cg_drawGamemodels
  float streak_chance = 0.4f;    // cg_tracerchance: of a round that met a body
  float streak_half_wide = 0.8f, streak_long = 160;  // cg_tracerwidth, cg_tracerlength
  float streak_speed = 4500;                         // cg_tracerSpeed
  float turn_rate = 0.1f;  // cg_swingSpeed: degrees a ms, for legs, torso and head
  bool blood = true;       // com_blood, off the picture's own switches
  RtcwShared shared{};     // off the picture too
};

// The one the settings write.
RtcwEffects& rtcw_effects();

// How long a case lies at least and a mark is seen, in milliseconds; 0: there is none.
int32_t rtcw_case_ms(const RtcwEffects& on, ge::classic::RtcwRelease release);
int32_t rtcw_mark_ms(const RtcwEffects& on, ge::classic::RtcwRelease release);

// Registers them on `v` in the layer now open, bound onto `on`, which starts at its defaults and
// must outlive them. `com_blood` is add_rtcw_blood_cvar's.
void add_rtcw_effect_cvars(ge::console::Cvars& v, RtcwEffects& on);

}  // namespace shooters_edge::client
