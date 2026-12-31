// THE FLAMETHROWER'S FIRE AS IT FLIES in Return to Castle Wolfenstein: every shooter's thrown fire
// (genres/shooter/flame_stream.hpp) with this game's numbers by release, its nozzles, and what
// burns of itself in a level. The client draws it (client/rtcw_flames.hpp); in single player the
// server flies the same fire to find whom it burns (server/rtcw_game_fires.hpp).
//
//   RtcwFire fire{.laws = rtcw_fire_laws(release)};
//   rtcw_fire_step(fire, nozzles, now_ms, sweep);
//   for (const ge::shooter::FlameJet& j : fire.jets) ... j.flames, the oldest first
//
// - **A nozzle** is told every frame it burns or has its pilot flame, with the way it points. A
//   pilot flame is a jet with a law of its own, and goes out as the fire starts.
// - **Single player's** fire leaves at 950 units a second and loses that over a second, but while
//   the holder looks the same way the fire behind pushes it on. On a wall it turns along it and
//   all but stops. It goes on through what it finds itself inside. **A match's** leaves at 1200,
//   loses it in half a second, bounces, and goes out inside something.
// - A flame swells from 1 unit to 140 and lives for its range; the young ones are the jet.
// - The sky stops nothing: fire flies on into it.
//
// ge:summary Flamethrower fire's numbers by release, its nozzles, zombies' breath and fire traps
// ge:keywords rtcw rtcw_fire flamethrower fire jet flame pilot-flame nozzle flame-trap flame-law
// ge:keywords rtcw_fire_laws rtcw_fire_look rtcw_fire_step rtcw_zombie_breath rtcw_level_fire
// ge:skill shooter render
// ge:test tests/rtcw_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>

#include "particles/fire_look.hpp"
#include "shooter/flame_stream.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

struct RtcwFireLaws {
  bool single = true;  // a campaign's: goes on through what it is inside, and hides less
  ge::shooter::FlameLaw gun;
  ge::shooter::FlameLaw pilot;  // lives no longer than it is narrow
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
// A box of `kRtcwFlameHalf` each way from one place to another; `entity` is the nozzle's.
using RtcwFlameSweep = std::function<RtcwFlameMet(const std::array<float, 3>& from,
                                                  const std::array<float, 3>& to, int32_t entity)>;
inline constexpr float kRtcwFlameHalf = 4;

struct RtcwFire : ge::shooter::FlameStream {
  RtcwFireLaws laws = rtcw_fire_laws(RtcwRelease::kSingle);
};

inline bool rtcw_is_pilot(const RtcwFire& fire, const ge::shooter::FlameJet& jet) {
  return jet.law.life < fire.laws.gun.life / 2;
}
// How long a full-force flame is part of the jet, s.
inline float rtcw_flame_young(const ge::shooter::FlameLaw& law) { return law.throat / law.launch; }

// How one jet of `fire` is drawn (particles/thrown_fire.hpp), in the map's units. `classic`: its
// jet goes out with the trigger.
ge::particles::FireLook rtcw_fire_look(const RtcwFire& fire, const ge::shooter::FlameJet& jet,
                                       bool classic);

void rtcw_fire_step(RtcwFire& fire, std::span<const RtcwNozzle> nozzles, int32_t now_ms,
                    const RtcwFlameSweep& sweep);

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
