// WHAT AN EVENT LEAVES TO BE SEEN in Quake III Arena, kept alive across frames and handed to the
// scene (q3_scene.hpp's `effects`) with its age, so a drawer keeps no clock for one.
//
// `q3_effects_start` reads one event and adds what it leaves to the live list:
//
//   a bullet on a wall        the machinegun's burst there, facing off the wall
//   a bullet in a body        blood, of the player struck
//   a missile on a wall       its weapon's burst (a grenade's, a rocket's and the BFG's with a
//                             ball of fire and a light; a rocket's lasts a second, the others
//                             six tenths)
//   a missile in a body       blood, and the burst too for a grenade or a rocket
//   a rail                    its line for four tenths of a second in the shooter's two colours,
//                             and the railgun's burst where it ended, in them too, unless the
//                             surface takes no mark (the direction byte 255)
//   a shotgun                 its spread, for a drawer to scatter by the seed
//   a jump pad's throw        a puff of smoke where it threw from
//   a bullet, by chance       a tracer: a streak of `tracer_length` somewhere along its way from
//                             the muzzle (50 units out at least; none from nearer than 100),
//                             one frame only
//   a player in or out        a flash for half a second
//   a body burst apart        its pieces for five seconds
//   a score                   the number rising for four seconds, for the one who scored only
//   a kamikaze (Team Arena)   its blast for three seconds (q3_kamikaze_look says what shows when)
//   an obelisk destroyed      a rocket's ball of fire 64 units over its foot, six tenths, no mark
//   a sphere struck           the hit's flare on the invulnerability sphere for a second
//   a sphere's holder juiced  the sphere swelling for five seconds, then the body's pieces
//
// `q3_effects_show` drops what has run out (and whatever was born after `now`, when the clock
// ran back) and lists the rest in the scene, a burst's light with it: whole for the first half
// of the burst's life, then falling to nothing (q3_effect_light_reach). The light names its
// effect, so a glide back in time and a drawer that plays the burst faster fade it with what
// is drawn.
//
// ge:summary Quake III Arena's events turned into effects with a life: bursts, marks, rails
// ge:keywords q3 effects q3_effects_start q3_effects_show burst mark rail-trail blood plum
// ge:keywords teleport-flash gibs shotgun-spread explosion-light tracer cg_tracerchance
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_effects_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"

namespace shooters_edge::client {

// One event as its entity carries it.
struct Q3EffectAsk {
  int32_t event = 0, parm = 0;
  int32_t weapon = 0;
  int32_t client = -1;  // the entity's player (a rail's shooter)
  int32_t other = -1;   // its other entity (a score's player)
  int32_t count = 0;    // its time field (a score's number)
  ge::shooter::Vec3f at{};
  ge::shooter::Vec3f far{};  // its second place (a rail's muzzle, a shotgun's aim)
  int32_t viewer = -1;       // whose eyes the frame is seen through
  // The colour numbers the entity's player chose (a rail's core and its ring): bit 0 red,
  // bit 1 green, bit 2 blue.
  int32_t colour = 7, colour2 = 7;
  int32_t rail_ms = 400;  // how long a rail's line stays (`cg_railTrailTime`)
  // A bullet's: where it left its shooter's weapon (`has_muzzle`), and the tracer's chance,
  // length and half width (`cg_tracerChance`, `cg_tracerLength`, `cg_tracerWidth`).
  ge::shooter::Vec3f angles{};  // the entity's angles (a sphere's hit is turned by them)
  bool has_muzzle = false;
  ge::shooter::Vec3f muzzle{};
  float tracer_chance = 0.4f, tracer_length = 100, tracer_width = 1;
};

// An effect while it lives.
struct Q3LiveEffect {
  Q3SceneEffect shown;
  int32_t born_ms = 0, life_ms = 0;
  float light_reach = 0;  // units at its brightest; 0 none
  std::array<float, 3> light_colour{};
  bool listed = false;  // shown in a frame already
  bool rung = false;    // a kamikaze's: its second sound (the fall back in) was heard
};

// A kamikaze's blast `ms` after it went off, as three parts that grow from its middle: the first
// wave of heat out to its widest at two seconds, fading over its last half second; the ball of
// fire swelling from a quarter second, falling back in from two seconds and gone at two and a
// quarter, with a light as wide as a thousand units at its full size, yellowing white to
// white as it shrinks; and a second, thinner wave (turned at random) from two seconds to three.
// A scale is how many times its model's own size it is drawn at (0: not drawn); a fade is its
// colour, 1 whole to 0 gone.
struct Q3KamikazeLook {
  float wave = 0, wave_fade = 0;
  float ball = 0, ball_fade = 0;
  float light = 0;  // units; its colour is (1, 1, `ball_share`)
  float ball_share = 0;
  float wave2 = 0, wave2_fade = 0;
};
inline constexpr int32_t kQ3KamikazeMs = 3000, kQ3KamikazeFallsBackMs = 2000;
Q3KamikazeLook q3_kamikaze_look(int32_t ms);

// A juiced sphere `ms` after its holder was struck: how wide (`wide`, across) and how tall it is
// drawn, 1 its own size. Whole for three seconds, then for two it swells sideways by three
// tenths and squats to seven tenths; at five its holder bursts.
struct Q3JuicedLook {
  float wide = 1, tall = 1;
};
inline constexpr int32_t kQ3JuicedMs = 5000;
Q3JuicedLook q3_juiced_look(int32_t ms);

void q3_effects_start(const Q3EffectAsk& ask, int32_t now_ms, std::vector<Q3LiveEffect>& live);
void q3_effects_show(std::vector<Q3LiveEffect>& live, int32_t now_ms, Q3Scene& scene);

}  // namespace shooters_edge::client
