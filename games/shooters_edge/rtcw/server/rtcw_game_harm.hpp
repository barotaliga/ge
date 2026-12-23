// What a blow does to a body in Return to Castle Wolfenstein's single player: the shove, what the
// armour keeps out, the head found, the health taken, and the death. Players and characters are
// harmed alike; what a hurt or dying character then does is the campaign's.
//
// THE HEAD is a box of 12 units about the eyes (a crouched body's a little above them), looked for
// from where the round met the body's own box. The original reads the head's place off the posed
// model; the eyes stand in for it here. So do fixed places on a standing body for its other parts,
// which only pick the clip a hurt character flinches with.
//
// A BODY that dies lies down (its box's top 8 below its origin), holds nothing and is a corpse to
// every trace; one blown apart is no longer there to be hit. Only the venom gun's rounds blow a
// body apart; the others leave it a point short of it.
//
// ge:summary Return to Castle Wolfenstein's harm in single player: knockback, armour, headshots,
// ge:summary health, death, the hurt told to the player
// ge:keywords rtcw harm damage knockback armor headshot death corpse gib obituary pain
// ge:keywords damage-feedback mission-failed
// ge:skill shooter
// ge:test tests/rtcw_game_harm_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// The kept values the harm writes: who last hurt the body, and how often it died.
inline constexpr int kRtcwKeptAttacker = 7, kRtcwKeptDeaths = 8;
// The body's hat or helmet is off (its first headshot took it).
inline constexpr int32_t kRtcwFlagHatOff = 0x8000;
// Single player's events on a body itself.
inline constexpr int32_t kRtcwSpEventHatOff = 78, kRtcwSpEventPain = 80, kRtcwSpEventDeath = 83,
                         kRtcwSpEventGib = 90;

struct RtcwBlow {
  int32_t target = 0;
  int32_t attacker = gc::kRtcwEntityWorld;
  sh::Vec3f way{};  // the way it drives the body (zero: it does not)
  sh::Vec3f at{};   // where it struck
  int32_t damage = 0;
  int32_t cause = 0;       // `RtcwDeath`
  int32_t inflictor = -1;  // the missile that struck or burst, -1 when the attacker did itself
  bool through = false;    // the round came through another body
  bool blast = false;      // an explosion's, or a rocket's own: it may blow the body apart
  bool staggers = false;   // multiplayer: it holds the body's step back without driving it
};

// What a client's body took this frame, for its screen to show.
struct RtcwWounds {
  int32_t taken = 0;
  sh::Vec3f way;
  bool all_round = false;   // it came from nowhere in particular
  int32_t quiet_until = 0;  // level ms: no other cry of pain before
};

// The entity in `slot` as a body: a client that is in, dead or alive, and not blown apart.
bool rtcw_is_body(const RtcwGameRules& r, int32_t entity);
// The blow struck: how much health it took.
int32_t rtcw_harm(RtcwGameRules& r, const RtcwBlow& blow);
// The part of an upright body nearest `at`, with the body at `origin` and facing `yaw` degrees: 1
// head, 2 chest, 3 gut, 4 groin, 5 and 6 the right and left shoulders, 7 and 8 the right and left
// knees.
int32_t rtcw_part_struck(sh::Vec3f origin, float yaw, sh::Vec3f at);
// The body dead at once, by its own hand.
void rtcw_kill(RtcwGameRules& r, int32_t slot, int32_t cause);
// The body in `slot` comes apart where it is.
void rtcw_burst(RtcwGameRules& r, int32_t slot);
// The end of the frame for the player in `slot`: what it was dealt written where its client reads
// it.
void rtcw_show_wounds(RtcwGameRules& r, int32_t slot);

}  // namespace shooters_edge::server
