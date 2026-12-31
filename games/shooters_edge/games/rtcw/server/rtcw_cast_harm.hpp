// A SINGLE PLAYER CHARACTER HURT AND DYING: what becomes of a body that took too much, a zombie's
// second life, and what a dead hand lets go of. Pure: the campaign step
// (rtcw_campaign_harm.hpp) reads and writes the game's state around it.
//
// - **The fall** (`rtcw_cast_falls`): most characters lie where they fell, or burst when their
//   health ends at -40 or under. The four largest never burst from the hit that kills them (their
//   health ends at -1).
// - **A zombie** falls and rises again 5 to 7 seconds later, once. It bursts, for good, when a
//   blast takes more than 20 from it, when its health ends at -40 or under, when it is hit while it
//   lies waiting, when it has risen before, and at once when its level says it never rises.
// - **Rising** (`rtcw_cast_risen_health`): with its first health less 50, but 30 at the least. It
//   takes 3.3 seconds to get up, when it can be hurt and does nothing.
// - **The dropped weapon** (`rtcw_cast_dropped`): the one in its hands or on its way there, when
//   it holds it and has rounds in reserve for it; a scoped rifle is dropped as its rifle and a
//   pair of pistols as one. Zombies, warrior zombies and lopers drop nothing.
//
// ge:summary Return to Castle Wolfenstein's characters dying: the fall, a zombie's second life,
// ge:summary the dropped weapon
// ge:keywords rtcw cast death fakedeath second-life rebirth revive gib zombie dropped-weapon
// ge:skill shooter
// ge:test tests/rtcw_cast_harm_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

// At this health or under a body bursts.
inline constexpr int32_t kRtcwBurstHealth = -40;
// How long a zombie takes to get up: its `revive` animation, 50 frames at 15 a second.
inline constexpr int32_t kRtcwRiseMs = 3333;

// A body that sinks away starts so long after its death, and is gone so long after that.
inline constexpr int32_t kRtcwSinksAfterMs = 4000, kRtcwSinksMs = 12000;

// Where a character stands between its lives.
struct RtcwLife {
  int32_t died_at = 0;      // ms: when it last fell (0: up)
  int32_t rises_at = 0;     // ms: lying, it gets up at this time (0: it will not)
  int32_t rising_till = 0;  // ms: it is getting up through this time (0: it is not)
  int32_t sinks_at = 0;     // ms: dead, it starts to sink into the floor (0: it stays)
  bool last = false;        // the next death is its last
  bool over = false;        // it burst: nothing more happens to it
  bool rests = false;       // dead, no slippery floor moves it any more

  // Down or getting up: it neither thinks nor acts.
  bool down() const { return died_at != 0 || rises_at != 0 || rising_till != 0; }
};

// A hit that left a character no health.
struct RtcwFatal {
  gc::RtcwCastCharacter character = gc::RtcwCastCharacter::kNone;
  int32_t now = 0;
  int32_t health = 0;                    // what it was left with
  int32_t take = 0;                      // what the hit took
  int32_t bursts_at = kRtcwBurstHealth;  // at this health or under it comes apart
  bool guest = false;  // an older game's monster stands in its place: none is too large to burst
  bool stays_down = false;  // and one that falls once, though he stands for a zombie
  bool blast = false;  // something thrown or fired did it, not the attacker's own hand or bullet
  bool lying = false;  // it had fallen already
};

enum class RtcwFall : uint8_t {
  kNothing,  // nothing new: a body was hit
  kLies,     // it is dead and lies there
  kWaits,    // it seems dead, and will get up
  kBursts,   // it is dead and in pieces
};
struct RtcwFell {
  RtcwFall fall = RtcwFall::kNothing;
  int32_t health = 0;  // what its health is now
};
RtcwFell rtcw_cast_falls(RtcwLife& life, const RtcwFatal& hit, ge::core::Rng& rng);

// The health a zombie that started with `first` rises with.
int32_t rtcw_cast_risen_health(float first);

// The weapon `character` drops as it dies with `weapon` in its hands, 0 for none.
int32_t rtcw_cast_dropped(gc::RtcwCastCharacter character, const gc::RtcwPlayerState& ps,
                          int32_t weapon);

}  // namespace shooters_edge::server
