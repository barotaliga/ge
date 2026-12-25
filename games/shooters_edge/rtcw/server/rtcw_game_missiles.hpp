// The charges in the air in Return to Castle Wolfenstein's single player: grenades and dynamite
// thrown, rockets launched, their flight, bounce and rest, and the blast (rtcw_charges.hpp has the
// numbers). Each is an entity of its own, sent wherever it is.
//
// A FRAME of one: the characters near where it will burst are warned, it goes on along its path,
// and what it meets it bounces off (a thrown one: walls and bodies alike) or bursts on (a rocket:
// the one it strikes takes the strike and not the blast). Meeting the sky it is gone. Its fuse is
// asked last. Burst, it stays a second as the entity that tells of it.
//
// DYNAMITE at rest can be shot, or set off by another blast.
//
// The venom soldiers' gas has no cloud here: no campaign level gives one of them a gas grenade
// (each gets a venom gun or a flamethrower alone), so one thrown lands and goes out.
//
// Not yet: the flame over a burst.
//
// The path itself, its bounces and the throw are rtcw_missile_path.hpp's, the same the characters
// judge a throw by; one a character kicks back has a new path and owner in its entity, and goes on
// from there.
//
// ge:summary Return to Castle Wolfenstein's missiles in single player: throw, launch, bounce,
// ge:summary fuse, burst, the blast's damage
// ge:keywords rtcw missile grenade dynamite rocket panzerfaust launch bounce fuse explode
// ge:keywords radius-damage splash blast
// ge:skill shooter
// ge:test tests/rtcw_missiles_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwFlight;
struct RtcwGameRules;

inline constexpr int32_t kRtcwTypeMissile = 3;
// Multiplayer: added to the side's own number in dynamite's `team` until it is armed.
inline constexpr int32_t kRtcwUnarmedTeam = 4;
// Single player's events of a missile, on its own entity.
inline constexpr int32_t kRtcwSpEventBounce = 67, kRtcwSpEventMissileHit = 72,
                         kRtcwSpEventMissileMiss = 73;

struct RtcwMissileInAir {
  int32_t entity = 0;
  const gc::RtcwCharge* charge = nullptr;
  gc::RtcwLoad load;
  int32_t shooter = 0;    // who the blast is by, whoever owns it now
  int32_t bursts_ms = 0;  // level time
  int32_t health = 0;     // dynamite at rest: what shooting it off takes (0: cannot be)
  bool lid = false;       // it bounces off all it cannot hurt, and just goes when its time is up
  bool unarmed = false;   // multiplayer's dynamite until it is armed: it sinks away unburst
  // Multiplayer's dynamite: the work put into arming or defusing it, and when it may be defused.
  int32_t work = 5, left_alone_until = 0;
  bool calls = false;     // the marker smoke, until it has called its aeroplane
  bool trail = false;     // a streak of smoke: it bounces unheard, and goes when its time is up
  int32_t burst_at = -1;  // level time it burst: it tells of it for a second (-1: not yet)
};

// The client in `slot` throws or launches `charge` where it looks: a lit one burns on with what is
// left on the fuse in its hand.
void rtcw_launch(RtcwGameRules& r, int32_t slot, const gc::RtcwCharge& charge);
// The thing `entity` sends `charge` from `at` along `way` (length 1), as strong as the player's.
void rtcw_launch_from(RtcwGameRules& r, int32_t entity, sh::Vec3f at, sh::Vec3f way,
                      const gc::RtcwCharge& charge);
// The thing `entity` lobs `charge` from `at` with `speed`, units a second.
void rtcw_lob_from(RtcwGameRules& r, int32_t entity, sh::Vec3f at, sh::Vec3f speed,
                   const gc::RtcwCharge& charge);
// `m` in the world on its way `go`: its entity.
RtcwEnt& rtcw_missile_send(RtcwGameRules& r, RtcwMissileInAir& m, const RtcwFlight& go);
// One frame of every missile.
void rtcw_missiles_frame(RtcwGameRules& r);
// Entity `entity`, a missile in a mover's way, is gone without a burst.
void rtcw_missile_crushed(RtcwGameRules& r, int32_t entity);
// The missile that is entity `entity` and has not burst, or null.
RtcwMissileInAir* rtcw_missile_at(RtcwGameRules& r, int32_t entity);
// A round of `damage` met entity `entity`: whether that was a charge it could set off.
bool rtcw_missile_shot(RtcwGameRules& r, int32_t entity, int32_t damage);

struct RtcwBlast {
  sh::Vec3f at;
  int32_t shooter = gc::kRtcwEntityWorld;
  int32_t damage = 0;
  float reach = 0;
  float fades = 0;                       // as a charge's
  int32_t cause = 0;                     // `RtcwDeath`
  int32_t missile = -1;                  // what burst, -1 when no missile did
  int32_t spared = gc::kRtcwEntityNone;  // the entity it does nothing to
};
// Whether `from` sees the box of `entity`: its middle, or a little to a side of it.
bool rtcw_open_between(const RtcwGameRules& r, sh::Vec3f from, int32_t entity);
// Everyone a blast can see within its reach hurt, less the further away, and charges at rest set
// off.
void rtcw_blast(RtcwGameRules& r, const RtcwBlast& blast);

}  // namespace shooters_edge::server
