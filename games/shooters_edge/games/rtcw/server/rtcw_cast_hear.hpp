// WHAT A SINGLE PLAYER CHARACTER HEARS, AND HOW IT LOOKS INTO IT: a bullet striking or passing near
// it, a noise in its hearing, and the turn, the walk and the look round that follow.
//
// - **A bullet** (`rtcw_cast_hears_bullet`): a character hears one that strikes within its inner
//   detection radius in a place joined to it by sight, or one whose line (taken on past its end)
//   passes within half that radius ahead of where it was fired from. A character hearing it is
//   about to react a short while later (`rtcw_cast_hear_delay`: 100 to 299 ms) unless it already
//   fights, is asleep, blinded by its script, or looked into a bullet lately
//   (`impact_ignore_until`).
// - **A noise** (`rtcw_cast_hears_noise`): a noise of a range is heard within that range times the
//   character's hearing scale, times its out-of-sight scale as well when the noise's place is not
//   joined to it by sight. It reacts 200 to 499 ms later. A noise made by a client who is not
//   fighting is heard only by those who could turn hostile to it.
// - **Looking into a bullet** (`rtcw_cast_impact_start`, `rtcw_cast_impact_step`): it ignores other
//   bullets for 5 seconds, and for 0.8 seconds after every frame it goes on. It first turns to
//   where the bullet struck until it faces it within a degree, taken without going round the
//   circle (its wait renewed to a second each frame); then, once, it turns back to where the bullet
//   came from and goes alert; then it waits (3.5 seconds, or its legs' animation) and goes idle.
// - **Looking into a noise** (`rtcw_cast_noise_step`): it goes to the noise until within 64 on the
//   ground or in water; the first frame there its script hears `inspectsoundend`; then it looks
//   round (`rtcw_cast_hunt_look`: 45 to 90 degrees either way every 0.7 to 1.7 seconds) until its
//   wait is over. One that cannot get there only looks at the first point of the route it sees,
//   until its wait is over. Holding an enemy it turns to that.
//
// Dangers, doors, reloading and the animations played when the script has no event for them are the
// campaign's (rtcw_campaign_think.hpp). It goes to a noise by its bot map alone: the original's
// straight walk waits to touch a mark that no body can touch, so it is never taken. The original
// also keeps the listener in place of who made the noise, so nobody hides from a noise made in a
// fight or goes to see who fell making one, and the script hears its own character's name.
//
// The character's mood keeps when it is to react (rtcw_cast_mood.hpp); what it heard and how far
// its look got are kept per slot in `RtcwHearing`.
//
// ge:summary Return to Castle Wolfenstein's character hearing: bullets and noises, and looking into
// ge:summary them
// ge:keywords rtcw cast hearing bullet-impact audible-event noise hearing-scale inner-detection
// ge:keywords inspectsoundstart inspectsoundend bulletimpact bulletimpactsound hunt-look
// ge:skill shooter
// ge:test tests/rtcw_cast_hear_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::server {

// What a character keeps of what it heard and its look into it.
struct RtcwHearing {
  ge::shooter::Vec3f noise_at;                  // the noise to go to
  ge::shooter::Vec3f impact_start, impact_end;  // where the bullet came from and struck
  int32_t impact_from = -1;                     // who fired it
  int32_t impact_ignore_until = 0;              // ms
  int32_t wait_until = 0;                       // its look ends after this (ms)
  int32_t hunt_look_at = 0;                     // its next look round (ms)
  bool turning = false;                         // still turning to the strike
  bool look_back = false;                       // to turn back to the shot's start
  bool on_way = false;                          // it was going to the noise
  bool looking = false;                         // it cannot get to the noise and only looks
};

// What a character listens with: where it stands and its inner detection radius.
struct RtcwBulletEar {
  ge::shooter::Vec3f origin;
  float inner = 0;
};
// `joined`: where the bullet struck is joined to the character by sight.
bool rtcw_cast_hears_bullet(const RtcwBulletEar& ear, ge::shooter::Vec3f start,
                            ge::shooter::Vec3f end, bool joined);

struct RtcwNoiseEar {
  ge::shooter::Vec3f origin;
  float scale = 1;         // its hearing scale
  float unseen_scale = 1;  // its scale for a noise not joined to it by sight
};
bool rtcw_cast_hears_noise(const RtcwNoiseEar& ear, ge::shooter::Vec3f at, float range,
                           bool joined);

enum class RtcwHeard : uint8_t { kBullet, kNoise };
// How long after hearing it the character reacts (ms).
int32_t rtcw_cast_hear_delay(RtcwHeard what, ge::core::Rng& rng);

void rtcw_cast_impact_start(RtcwHearing& h, int32_t now);

// kTurn: it turns to the strike; kLookBack: it turns back to the shot's start and goes alert (then
// waits); kDone: it goes idle.
enum class RtcwImpactStep : uint8_t { kTurn, kLookBack, kWatch, kDone };
// `facing`: its view is within a degree of the strike.
RtcwImpactStep rtcw_cast_impact_step(RtcwHearing& h, bool facing, int32_t now);

struct RtcwNoiseNow {
  int32_t now = 0;
  float distance = 0;      // to the noise
  bool settled = false;    // on the ground or in water
  bool has_enemy = false;  // the character holds an enemy
};
// kFight: it turns to its enemy; kArrived: it just came to the noise; kLook: it looks round
// (`ideal_yaw` turned) or at the route for now; kDone: its wait is over.
enum class RtcwNoiseStep : uint8_t { kFight, kMove, kArrived, kLook, kDone };
RtcwNoiseStep rtcw_cast_noise_step(RtcwHearing& h, const RtcwNoiseNow& now, float& ideal_yaw,
                                   ge::core::Rng& rng);

// One frame of the look round at a noise over `ideal_yaw` (degrees).
void rtcw_cast_hunt_look(RtcwHearing& h, float& ideal_yaw, int32_t now, ge::core::Rng& rng);

}  // namespace shooters_edge::server
