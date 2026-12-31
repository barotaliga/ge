// HOW A SINGLE PLAYER CHARACTER FIGHTS, as pure answers over its body, its attributes and its
// enemy: how bold it feels, whether it chases, hides, gives way or stands to shoot, where it aims,
// whether its weapon can hit, when it lets the trigger go and how its spray sways.
//
// - **Boldness** (`rtcw_cast_boldness`, 0 and up): from 1, less for low health and for a hurt or a
//   roll of the last seconds (all of it less for an aggressive character), more with distance,
//   less while its weapon is busy; times its aggression, with a wave every few seconds by its
//   side. A character out of rounds, unless a monster, has none.
// - **What it wants**: to chase over 0.6, or always when wholly aggressive; to hide when its
//   boldness (a fifth more while it attacks, a fifth less otherwise, less again when a character
//   that rolls stands in an enemy's aim) is under 0.4; to give way (`rtcw_cast_retreats`) when it
//   wants to hide or its weapon is busy, by its tactics; never one of the large box's.
// - **Standing** (`rtcw_cast_stands`): a character with a short weapon goes on after its enemy
//   when that is far off, or has not been hurt for 3 s.
// - **Accuracy**: its attribute, better the longer its enemy stays in view, worse the longer it
//   does not.
// - **Aim** (`rtcw_cast_aim`): at the enemy's eyes, where it is or was last seen; a rocket leads
//   it, and goes low at a near one; a moving enemy past 256 units is led too far and too little
//   in a slow wave, wider the worse the accuracy; a skilled hand leads its own turning.
// - **Hitting** (`rtcw_cast_can_hit`): from the muzzle, a box swept to seven points of the
//   enemy's box; one that ends free, on the enemy or on a live prop will do. Not from the air
//   (but a flyer), and only at an enemy in its sight at the last look. A mounted gun shoots a
//   line from ahead of and above its middle, 8192 far.
//
// ge:summary Return to Castle Wolfenstein's character fight: boldness, aim, reach, trigger and sway
// ge:keywords rtcw cast fight aggression chase cover retreat accuracy aim lead can-hit trigger
// ge:keywords weapon-sway muzzle
// ge:skill shooter
// ge:test tests/rtcw_cast_fight_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_watch.hpp"

namespace shooters_edge::server {

// What a slot keeps of its fight between frames (times are ms of level time).
struct RtcwFight {
  int32_t cover_at = 0;      // it does not think of cover before
  int32_t crouch_until = 0;  // it fights crouched through
  int32_t chase_began = 0;
  int32_t pain_at = 0;          // it was last hurt
  int32_t rolled_at = 0;        // its last roll ends then
  int32_t released_until = 0;   // its trigger is let go until
  int32_t no_reload_until = 0;  // it does not fill its weapon idly through
  int32_t health_last = 0;
  // Whether its weapon could hit its enemy, asked once a frame.
  int32_t hit_at = -1, hit_enemy = -1, hit_weapon = 0;
  bool hit = false;
  bool crouches = false;  // this attack is fought crouched
  // This frame's: its trigger, its reload and its crouch.
  bool attacks = false, reloads = false, crouched = false;
};

// A character and its enemy, as the questions below read them.
struct RtcwFighter {
  const ge::classic::RtcwPlayerState* ps = nullptr;
  const ge::classic::RtcwCastAttributes* attributes = nullptr;
  const RtcwFight* fight = nullptr;
  const RtcwSeen* seen = nullptr;        // what it knows of its enemy
  const RtcwWatchBody* enemy = nullptr;  // null: none
  int32_t weapon = 0;                    // the one it chose
  int32_t slot = 0, now = 0;
  int32_t own_seen_at = 0;    // when its own record was last marked seen
  int32_t enemy_pain_at = 0;  // when its enemy was last hurt
  uint32_t flags = 0;         // its marks (RtcwCastRow::flags)
  float skill = 0;            // the game's, 0 to 1
  ge::classic::RtcwCastCharacter character = ge::classic::RtcwCastCharacter::kNone;
  bool large = false;        // moves over the large box's bot map
  bool enemy_armed = false;  // its enemy holds a weapon
  bool in_water = false;
  bool led = false;  // it follows a leader
};

// Whether it has a shot's rounds, or is a monster (which never lacks them).
bool rtcw_cast_has_rounds(const RtcwFighter& f);
float rtcw_cast_boldness(const RtcwFighter& f);
bool rtcw_cast_chases(const RtcwFighter& f);
bool rtcw_cast_hides(const RtcwFighter& f, bool attacking);
bool rtcw_cast_retreats(const RtcwFighter& f, ge::core::Rng& rng);
bool rtcw_cast_stands(const RtcwFighter& f);

float rtcw_cast_accuracy(const RtcwFighter& f);
// The angles it wants to look along to hit its enemy (`f.enemy` set).
ge::shooter::Vec3f rtcw_cast_aim(const RtcwFighter& f);

// What a hit is tried in.
struct RtcwHitWorld {
  const void* ctx = nullptr;
  RtcwTrace (*box)(const void* ctx, ge::shooter::Vec3f a, ge::shooter::Vec3f mins,
                   ge::shooter::Vec3f maxs, ge::shooter::Vec3f b, int32_t pass,
                   int32_t mask) = nullptr;
  bool (*joined)(const void* ctx, ge::shooter::Vec3f a, ge::shooter::Vec3f b) = nullptr;
  bool (*live_prop)(const void* ctx, int32_t entity) = nullptr;
  // Whether `entity` is a body on the character's side; asked of a mounted gun alone.
  bool (*own_side)(const void* ctx, int32_t entity) = nullptr;
};
// Where it would shoot from.
struct RtcwHitFrom {
  ge::shooter::Vec3f origin;
  float view_height = 0;
  float range = 0;  // its weapon's (rtcw_cast_arms_range)
  // Of a mounted gun: what its rounds pass, the base under it or its user (-1: its own weapon);
  // and whether what stands between will do, but one of its own side.
  int32_t stands_on = -1;
  bool through = false;
};
bool rtcw_cast_can_hit(const RtcwFighter& f, const RtcwHitFrom& from, const RtcwHitWorld& world);

// Whether `weapon` is only fired standing still.
bool rtcw_cast_fired_still(int32_t weapon);
// Whether its finger is on the trigger now (an automatic weapon's is let go now and then).
bool rtcw_cast_trigger(RtcwFight& fight, const RtcwFighter& f, ge::core::Rng& rng);
// How far its view sways as it sprays (degrees).
ge::shooter::Vec3f rtcw_cast_sway(ge::classic::RtcwCastCharacter character, int32_t weapon,
                                  int32_t now);
// How far off a shot of `weapon` is heard (0: not at all).
float rtcw_cast_shot_noise(int32_t weapon);

// Whether it is one that can roll, standing still in its armed enemy's aim.
bool rtcw_cast_in_aim(const RtcwFighter& f);

}  // namespace shooters_edge::server
