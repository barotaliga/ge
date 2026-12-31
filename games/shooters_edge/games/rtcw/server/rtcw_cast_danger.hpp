// WHAT A SINGLE PLAYER CHARACTER RUNS FROM: the danger a weapon in someone's hands or a missile on
// its way is, and who fears it. Pure functions; rtcw_campaign_danger.hpp asks them each frame.
//
// - **A weapon carried** (`rtcw_cast_carried`): the flamethrower as far as its flames reach, the
//   tesla gun, the venom gun and the rocket launcher are feared along the way they are aimed, by
//   the carrier's own side only while the trigger is held; a grenade held with its fuse running,
//   and a zombie's flames, by everyone in front; a zombie's second attack while its effect shows
//   and a loper's third, all round and by everyone.
// - **Who fears it** (`rtcw_cast_fears`): a character tactical enough, unless it is fighting too
//   boldly to care, is flame-proof against flames, or trusts a friend not to hurt it; below alert
//   it must be looking the danger's way, and a client it must have seen in the last 3 seconds. It
//   fears nothing new while an earlier danger lasts. It must be in range of where the danger will
//   be, and of an aimed one near its line: within about 18 degrees, wider close by.
// - **How long, how far** (`rtcw_cast_danger_of`): a weapon frightens for a second at a time, a
//   missile until it bursts; it gets half as far again from it as the danger reaches.
//
// ge:summary Return to Castle Wolfenstein's dangers: weapons, missiles and who fears them
// ge:keywords rtcw cast avoiddanger danger fear flamethrower panzerfaust grenade missile on-fire
// ge:skill shooter
// ge:test tests/rtcw_cast_danger_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_move.hpp"

namespace shooters_edge::server {

// What a slot keeps of the danger it runs from (times are ms of level time).
struct RtcwDanger {
  ge::shooter::Vec3f at;             // where it is, or will burst
  float keep_away = 0;               // it gets this far from it
  int32_t entity = -1;               // -1: nothing frightened it yet
  int32_t until = kRtcwNever;        // it lasts through
  int32_t sidestep_at = kRtcwNever;  // with nowhere to hide, it last looked for a way off

  bool on(int32_t now) const { return entity >= 0 && until >= now; }
};

// Something to fear.
struct RtcwThreat {
  ge::shooter::Vec3f place;  // where it is now
  ge::shooter::Vec3f at;     // where it will do its harm
  ge::shooter::Vec3f aim;    // of length 1: the way it points, when `aimed`
  float range = 0;
  float tactical = 0;  // it takes this much to see the danger
  float boldness = 0;  // a fighter bolder than this does not care
  int32_t entity = 0;
  int32_t until = 0;
  bool aimed = false;
  bool flames = false;
  bool hurts_friends = false;
};

// What a client holds.
struct RtcwCarried {
  int32_t weapon = 0;
  int32_t fuse_ms = 0;   // of a grenade in its hand
  bool trigger = false;  // held
  bool effect = false;   // a monster's attack shows
  ge::classic::RtcwCastCharacter character = ge::classic::RtcwCastCharacter::kNone;
};
// Fills in what makes `held` a danger (its place, aim and time apart): false when it is none.
bool rtcw_cast_carried(const RtcwCarried& held, RtcwThreat& threat);

// One who may fear it.
struct RtcwWary {
  ge::shooter::Vec3f origin, view;
  float fov = 0, tactical = 0, aggression = 0;
  ge::classic::RtcwCastState state = ge::classic::RtcwCastState::kRelaxed;
  int32_t seen_at = 0;  // when it last saw the client that carries it (0: never)
  bool of_client = false;
  bool friends = false;  // the client is of its side
  bool flame_proof = false;
};
bool rtcw_cast_fears(const RtcwThreat& threat, const RtcwWary& who, const RtcwDanger& has,
                     int32_t now);

// The danger as it is kept.
void rtcw_cast_danger_of(const RtcwThreat& threat, RtcwDanger& danger);

// On fire, it runs from the client in `slot` at `at`, whom it sees at `now`: false when it already
// runs from another that lasts.
bool rtcw_cast_burning(RtcwDanger& danger, int32_t slot, ge::shooter::Vec3f at, int32_t now);

}  // namespace shooters_edge::server
