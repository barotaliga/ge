// THE FLAMETHROWER'S FIRE AS IT FLIES in Return to Castle Wolfenstein: a stream of licks of flame
// that leave a nozzle, slow down, swell and slide along what they meet. The client draws it
// (client/rtcw_flames.hpp); in single player the server flies the same fire to find whom it burns
// (server/rtcw_game_fires.hpp).
//
//   RtcwFire fire{.laws = rtcw_fire_laws(release)};
//   rtcw_fire_step(fire, nozzles, now_ms, dice, sweep);
//   for (const RtcwFireStream& s : fire.streams) ... s.licks, the oldest first
//
// - **A nozzle** is told every frame it burns or has its pilot flame, with the way it points. The
//   licks between two frames leave along the way it turned, so a sweep of the gun is one curve at
//   any frame rate.
// - **Single player's** licks leave at 950 units a second and lose that over a second, but while
//   the holder looks the same way the fire behind pushes them on. On a wall one turns along it and
//   all but stops. **A match's** leave at 1200, lose it in half a second, bounce, and go out with
//   all that left before them where they are caught inside something.
// - One swells from 1 unit to 140 and lives for its range; the young are the jet.
//
// ge:summary Flamethrower fire in flight by release: licks fed, slowed, pushed, swelled, turned
// ge:keywords rtcw rtcw_fire flamethrower fire stream jet lick pilot-flame nozzle flame-trap laws
// ge:skill shooter render
// ge:test tests/rtcw_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

struct RtcwFireLaws {
  bool single = true;      // the holder's steady aim pushes it on, and a pilot flame rises
  float range = 1250;      // units a gun's fire is meant to reach
  float leaves = 950;      // units a second
  float slows = 950;       // of that, each second
  float jet = 230;         // units it is part of the jet for, at the first speed
  float pilot_jet = 0.5f;  // of that, a pilot flame's
  float swells_in = 0.6f;  // of its life
  float wall_turn = 1.3f;  // 1 slides along a wall, 2 bounces off
  float wall_most = 20;    // units a second it keeps on one
  float pace_least = 0.3f, size_least = 0.3f;  // of a weak nozzle's
  float pilot_pace = 1;
  int32_t most_at_once = 30;  // licks a nozzle sends off in one step
  int32_t moves_ms = 20;      // it is moved once this has passed
  float passes = 0.4f;        // of its life: until then it goes through what it began in
  bool meets_water = false;
};
RtcwFireLaws rtcw_fire_laws(RtcwRelease release);

struct RtcwNozzle {
  int32_t entity = 0;
  bool burns = false;  // the trigger is held; else its pilot flame
  std::array<float, 3> at{};
  std::array<float, 3> way{};     // where it points, one long
  std::array<float, 3> facing{};  // where its holder looks, one long
  float force = 1;                // of a gun's own
};

struct RtcwFlameMet {
  float part = 1;  // of the way; 1: nothing is met
  std::array<float, 3> normal{};
  bool stuck = false;  // it began inside something
  bool sky = false;    // what flies into it leaves no trace
};
// A box of `kRtcwLickHalf` each way from one place to another; `entity` is the nozzle's.
using RtcwFlameSweep = std::function<RtcwFlameMet(const std::array<float, 3>& from,
                                                  const std::array<float, 3>& to, int32_t entity)>;
inline constexpr float kRtcwLickHalf = 4;

struct RtcwLick {
  int32_t born_ms = 0, gone_ms = 0;
  std::array<float, 3> from{}, way{};  // where it was at `moved_ms`, and its way since
  int32_t moved_ms = 0;
  float speed = 0;
  int32_t slowed_ms = 0, pushed_ms = 0;
  float size = 1, most = 140;
  int32_t swelled_ms = 0;
  int32_t young_ms = 0;  // how long it is part of the jet
  float roll = 0;
  std::array<float, 3> facing{};
  std::array<float, 3> at{};  // now
  float age = 0;              // 0 .. 1 of its life, as far as it has moved
};

struct RtcwFireStream {
  int32_t entity = 0;
  bool pilot = false, fed = false;  // `fed`: its nozzle still adds to it
  bool held = false;                // and burns in this frame
  RtcwNozzle last;
  std::vector<RtcwLick> licks;  // the oldest first
};

struct RtcwFire {
  RtcwFireLaws laws;
  int32_t now_ms = -1;
  std::vector<RtcwFireStream> streams;
};

// How long a gun's lick lives, ms.
float rtcw_lick_life(const RtcwFireLaws& laws);
void rtcw_fire_step(RtcwFire& fire, std::span<const RtcwNozzle> nozzles, int32_t now_ms,
                    ge::core::Rng& dice, const RtcwFlameSweep& sweep);

// The dead that burn (zombies) breathe fire in short bursts, or for as long as they are told to;
// between bursts a pilot flame stays. A force of 0: none.
struct RtcwBreath {
  bool burns = false;
  float force = 0;
};
RtcwBreath rtcw_zombie_breath(const RtcwEntityState& zombie, int32_t now_ms);

// What burns of itself in a level: a fire trap while it is lit, and an emitter hung on something,
// `angles` its own now. False: it is out.
bool rtcw_level_fire(const RtcwEntityState& told, const std::array<float, 3>& angles,
                     RtcwNozzle& out);
inline constexpr int32_t kRtcwTypeFireEmitter = 15, kRtcwTypeFireTrap = 39;
inline constexpr int32_t kRtcwFlagBurns = 0x100;  // a trap lit, a body firing

}  // namespace ge::classic
