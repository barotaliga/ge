// LIGHTNING: the bolts a tesla gun, a loper and a coil in a map throw, as ribbons
// (rtcw_trails.hpp). No GPU: gpu_rtcw_air.cpp draws them.
//
//   step_rtcw_bolts(bolts, sources, targets, eye, now_ms, classic, dice, sweep);  // once a frame
//   bolts.ribbons, bolts.lights, bolts.heard                              // the frame's
//   rtcw_shocked(bolts, entity, now_ms)      // 1 as it is struck .. 0 after 400 ms: it shines
//
// Where a bolt ends and the crooked line it takes there are the engine's seeking bolts
// (particles/seeking_bolt.hpp, bolt_line.hpp) with this game's numbers. What is here is the rest:
//
//  - Who throws them: a gun's four look for foes ahead five times a second; a loper's three find
//    the ground near it, and charged it throws nine, further; while it strikes they all go to the
//    viewer, each let fly anew every 50 ms. A coil's reach any way round a spot and creep.
//  - How they are drawn: ribbons with the running picture, so wide by their row.
//  - What they light, whom they leave shining, what they leave on a wall, how they sound. A loper
//    that is charged lights the ground far about it and crackles, and for a moment after.
//  - In the classic picture a bolt stands as it was thrown while it stays; else it writhes.
//
// ge:summary Lightning bolts of tesla guns, lopers and coils: where they end and how they run
// ge:keywords rtcw rtcw_bolts step_rtcw_bolts rtcw_shocked lightning tesla loper coil jagged ribbon
// ge:keywords ground-charge crackle zap
// ge:skill render
// ge:test tests/rtcw_bolts_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "core/prng.hpp"
#include "particles/seeking_bolt.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"

namespace shooters_edge::client {

enum class RtcwBoltKind : uint8_t { kGun, kLoper, kCoil };

inline constexpr float kRtcwBoltReach = 800, kRtcwGiantsBoltReach = 2000;

// What throws bolts on this frame.
struct RtcwBoltSource {
  using V3 = std::array<float, 3>;
  RtcwBoltKind kind = RtcwBoltKind::kGun;
  int32_t entity = 0;
  V3 at{}, body{};  // where the bolts leave it, and its own place
  V3 angles{};      // a gun's
  int32_t team = 0;
  float reach = kRtcwBoltReach;           // a gun's
  bool charged = false, strikes = false;  // a loper's
  bool stands = true;
  // A coil's: the spot, how far round it, how long a bolt stays, how many at once, how wide.
  V3 toward{};
  float round = 0, wide = 20;
  int32_t stays_ms = 500, count = 1;
  // Its light, at times: one frame in so many, about.
  V3 colour{};
  float shines = 0;
  int32_t wavers = 4;
};

// Somebody who may be struck.
struct RtcwBoltTarget {
  int32_t entity = 0, team = 0;
  std::array<float, 3> at{};
  bool viewer = false;
  bool dead = false;  // nothing strikes it, but it is lit for as long as it shines
};

struct RtcwBoltMet {
  float part = 1;  // how far it got, 1: all the way
  std::array<float, 3> normal{};
  bool sky = false;
};
using RtcwBoltSweep =
    std::function<RtcwBoltMet(const std::array<float, 3>&, const std::array<float, 3>&)>;

struct RtcwBolts {
  struct Held {
    ge::particles::Seeker seeker;  // its marks are turned to the engine's axes, in units
    int32_t seen_ms = 0;
    int32_t struck_ms = 0;  // a loper's bolts let fly at the viewer
    // A loper's: when it last was charged, crackled and snapped.
    std::optional<int32_t> charged_ms, crackled_ms, snapped_ms;
  };
  std::unordered_map<int32_t, Held> held;        // by entity
  std::unordered_map<int32_t, int32_t> shocked;  // when last, by entity
  std::vector<RtcwRibbon> ribbons;
  ge::particles::BoltDrawn drawn;  // one bolt's
  std::vector<RtcwTrailLight> lights;
  // Where a gun's bolts found a wall this frame, and the way back to the gun.
  struct Scorch {
    std::array<float, 3> at{}, way{};
  };
  std::vector<Scorch> scorches;
  std::vector<RtcwEffectSound> heard;  // the frame's
};

void step_rtcw_bolts(RtcwBolts& bolts, std::span<const RtcwBoltSource> sources,
                     std::span<const RtcwBoltTarget> targets, const RtcwGlowEye& eye,
                     int32_t now_ms, bool classic, ge::core::Rng& dice, const RtcwBoltSweep& sweep);

float rtcw_shocked(const RtcwBolts& bolts, int32_t entity, int32_t now_ms);

}  // namespace shooters_edge::client
