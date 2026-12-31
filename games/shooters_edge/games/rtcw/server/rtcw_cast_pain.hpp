// WHEN A SINGLE PLAYER CHARACTER SHOWS PAIN. Not every hit does: hits add up, and what they add up
// to drains away again, so a character under steady fire flinches now and then and one hit after a
// quiet while flinches at once. Pure: the campaign's side is rtcw_campaign_anims.hpp.
//
// - **A hit's weight** starts as the health it took. The tesla's counts double, and past any
//   threshold on a character no tougher than ordinary (pain threshold scale 1 or less). Once a
//   second has passed since it could last show pain, the weight grows with each second more, up to
//   four of them: by the whole weight a second on the easiest skill, half of it on the hardest.
//   Then a near attacker's counts for less (never the tesla's): within 384 units, by up to half on
//   the easiest skill and all of it on the hardest.
// - **Near** is measured as the game measures it: from the character to the attacker's angles read
//   as a place, not to where the attacker stands. So it holds near the middle of the map alone.
// - **The sum** drains by 7.5 a second plus 10 times the character's attack skill, twice that on
//   the hardest skill. Past the threshold (25 times its pain threshold scale) it shows pain, and
//   the sum starts from nothing.
// - **Stunned**: a hit over 30 times the scale stuns, one time in two.
// - **A flamethrower's** fire shows from the first point and never stuns, unless the character is
//   proof against it. **A falling statue** always shows and always stuns.
//
// ge:summary When Return to Castle Wolfenstein's characters show pain: hits summed and drained
// ge:keywords rtcw cast pain pain-threshold damage-quota stunned flinch flamethrower tesla
// ge:skill shooter
// ge:test tests/rtcw_cast_pain_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::server {

struct RtcwPain {
  int32_t free_at = 0;  // ms: it shows no pain before
  int32_t sum = 0;      // what the hits add up to
  int32_t sum_at = 0;   // when it was last added to (0: never)
};

struct RtcwPainHit {
  int32_t now = 0;
  int32_t take = 0;                       // the health it took
  float skill = 0;                        // the game's, 0 to 1
  float threshold_scale = 1;              // the character's
  float attack_skill = 0;                 // the character's
  ge::shooter::Vec3f at, attacker_turns;  // where the character is; the attacker's angles
  bool flame = false;                     // a flamethrower's, on a character it can burn
  bool tesla = false;
  bool statue = false;  // a statue fell on it
};

struct RtcwPainShown {
  bool shows = false;
  bool stunned = false;
};

// The hit felt by a character free to show it (`now` at or past `free_at`).
RtcwPainShown rtcw_cast_feels(RtcwPain& pain, const RtcwPainHit& hit, ge::core::Rng& rng);

}  // namespace shooters_edge::server
