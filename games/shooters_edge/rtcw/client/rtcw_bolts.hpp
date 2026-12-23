// LIGHTNING: the bolts a tesla gun, a loper and a coil in a map throw, as ribbons
// (rtcw_trails.hpp). No GPU: gpu_rtcw_air.cpp draws them.
//
//   step_rtcw_bolts(bolts, sources, targets, eye, now_ms, dice, sweep);   // once a frame
//   bolts.ribbons, bolts.lights, bolts.heard                              // the frame's
//   rtcw_shocked(bolts, entity, now_ms)      // 1 as it is struck .. 0 after 400 ms: it shines
//
//  - A gun's four bolts look for foes in front of it five times a second, the nearest first, a bolt
//    each. A bolt with none finds a wall inside the view and stays on it for 1.5 to 3 seconds.
//  - A loper's three find walls near it; charged it throws nine, further. While it strikes they all
//    go to the viewer. Where a bolt finds a new end it snaps, now and then.
//  - A loper that is charged lights the ground far about it and crackles all round, and for a
//  moment
//    after.
//  - A coil's reach any way round a spot, stay a while and creep along what they end on.
//
// A bolt is a jagged line, straighter as it nears its end, dimmer and narrower as it goes unless it
// has struck somebody. It is drawn wider far from the eye, so that it can still be seen.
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
#include "shooters_edge/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/rtcw/client/rtcw_trails.hpp"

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
  struct End {
    std::array<float, 3> at{}, creeps{};  // units, units a millisecond
    int32_t since_ms = 0, until_ms = 0;
    int32_t foe = -1;  // the entity it strikes
  };
  struct Held {
    std::vector<End> ends;
    int32_t looked_ms = 0, seen_ms = 0;
    bool looked = false;
    // A loper's: when it last was charged, crackled and snapped.
    std::optional<int32_t> charged_ms, crackled_ms, snapped_ms;
  };
  std::unordered_map<int32_t, Held> held;        // by entity
  std::unordered_map<int32_t, int32_t> shocked;  // when last, by entity
  std::vector<RtcwRibbon> ribbons;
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
                     int32_t now_ms, ge::core::Rng& dice, const RtcwBoltSweep& sweep);

float rtcw_shocked(const RtcwBolts& bolts, int32_t entity, int32_t now_ms);

}  // namespace shooters_edge::client
