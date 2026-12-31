// WHAT A GUEST MONSTER DOES, BY ITS OWN GAME'S CODE: Quake's attacks are Quake's own steps
// (games/q1/defs/q1_monster_attacks.hpp) and Quake II's its own
// (games/q2/defs/q2_monster_attacks.hpp), the same code those games run them by at home; here is
// this game's world under them.
//
//   RtcwGuestActor who{game, c, slot, &enemy};    // the enemy null: it has none
//   if (rtcw_quake_guest_begins(who, attack)) ... // the first step is played at once
//   if (!rtcw_quake_guest_steps(who)) ...         // each tenth of a second after; false: over
//   if (rtcw_quake2_guest_chooses(who)) ...       // the test and the start are one there
//
// - **Its place** is its own game's: the origin its model and its gun are measured from, which
//   stands where the character's box has its feet.
// - **A blow** becomes a strike, a push part of it. Lines and missiles are left in `guest_shots`
//   for rtcw_guest_shots.hpp. A leap sets the body's speed; who runs the body says when it lands.
// - **Its aim** turns the character's view: at once where its game turns it at once.
//
// ge:summary Quake's and Quake II's shared monster attack code over this campaign's world
// ge:keywords rtcw classic-remix sv_monsters guest q1_acts q2_acts host one-path monster-attack
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

struct RtcwGuestActor {
  RtcwGame& game;
  RtcwCampaign& c;
  int32_t slot = 0;
  const RtcwWatchBody* enemy = nullptr;

  size_t at() const { return static_cast<size_t>(slot); }
  RtcwGuestNow& mine() const { return c.guests[at()]; }
  const gc::RtcwGuest& row() const { return gc::rtcw_guest(mine().guest); }
  const gc::RtcwGuestAttack& attack() const;
  gc::RtcwPlayerState& ps() const { return game.clients[at()]; }
  double seconds() const { return game.level_time * 0.001; }

  ge::shooter::Vec3f origin() const;  // its own game's
  ge::shooter::Vec3f eye() const;
  float facing() const;  // its yaw
  // Its view turned to `yaw`: as fast as it turns, or `at_once`.
  void turn(float yaw, bool at_once) const;
  void turn_to_enemy() const;
  // Nothing a shot stops on between its eye and the enemy's.
  bool clear() const;
  float to_enemy() const;  // from place to place, as its own game counts it
  // The place `ahead`, `right` and `up` of its origin, but never past a wall it stands against.
  ge::shooter::Vec3f gun(float ahead, float right, float up) const;

  void heard(std::string_view name) const;
  void hurts(int32_t points, ge::shooter::Vec3f way) const;
  // Off the ground at him.
  void jumps(ge::shooter::Vec3f speed) const;
  void throws_off(ge::shooter::Vec3f speed) const;
  void lets_go(RtcwGuestShot shot) const;
};

// It in the air at him.
struct RtcwGuestLeap {
  int32_t hurts = 0;  // on the one it runs into now; 0: it is too slow
  std::string_view strikes, lands;
  double rests = 0;  // s, down again, until it is over
};
RtcwGuestLeap rtcw_quake_guest_leap(const RtcwGuestActor& who);
RtcwGuestLeap rtcw_quake2_guest_leap(const RtcwGuestActor& who);

void rtcw_quake_guest_begins(const RtcwGuestActor& who, int32_t attack);
bool rtcw_quake_guest_steps(const RtcwGuestActor& who);

// Whether it began one.
bool rtcw_quake2_guest_chooses(const RtcwGuestActor& who);
bool rtcw_quake2_guest_steps(const RtcwGuestActor& who);
// A shot of an enemy's reaches it from `dist` off at `speed`: whether it ducks from it now. What it
// was doing is cut short.
bool rtcw_quake2_guest_dodges(const RtcwGuestActor& who, ge::shooter::Vec3f shooter, float dist,
                              float speed);
// One tenth of its duck: the frame of its model it shows, and whether the duck goes on.
struct RtcwGuestDucks {
  int32_t frame = 0;
  bool lasts = false;
};
RtcwGuestDucks rtcw_quake2_guest_ducks(const RtcwGuestActor& who);
// What it fires as it falls, at the frame it shows.
void rtcw_quake2_guest_dies(const RtcwGuestActor& who);
// The death a blow of `damage` gives one of Quake II's with `ways` of them.
struct RtcwGuestDeath {
  int32_t way = 0;
  std::string_view cry;
};
RtcwGuestDeath rtcw_quake2_guest_death(std::string_view name, int32_t damage, int32_t ways,
                                       ge::core::Rng& dice);

}  // namespace shooters_edge::server
