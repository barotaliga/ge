// Quake III Arena's effects as the classic picture's meshes, the parts their files share
// (q3_effect_meshes.hpp): the effects' sizes, colours and timings, a trail's steps, and the small
// helpers. Not part of the public API.
//
// ge:summary Quake III's effects drawn: the sizes, timings and helpers q3_effect_meshes*.cpp share
// ge:keywords q3 effects effect-timings trail-steps
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#pragma once

#include "shooters_edge/games/q3/client/q3_effect_meshes.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

#include "bsp/material.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/games/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_things.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {
namespace detail::q3_effect_meshes {
namespace gc = ge::classic;
namespace ca = ge::classic::app;
namespace ba = ge::bsp::app;
using ge::shooter::Vec3f;

constexpr double kRadians = 3.14159265358979323846 / 180.0;

// How many of each a frame has room for; what does not fit is left out, the newest first.
constexpr uint32_t kEffectRoom = 48, kKeptRoom = 512, kLineRoom = 16;
constexpr uint32_t kGibRoom = 6 * kQ3GibPieces, kPlumRoom = 8;
constexpr uint32_t kShellRoom = 48;    // shells in flight or lying; the oldest make way
constexpr int32_t kToldStepMs = 16;    // a film's pieces are stepped so far at a time
constexpr int32_t kSplatLateMs = 250;  // and not heard of a strike longer ago than this
constexpr int32_t kBurstMs = 600, kHalfSecondMs = 500;
constexpr float kBallOff = 16;      // a ball of fire stands this far off its wall
constexpr float kBloodRadius = 24;  // blood's picture, half its side
constexpr float kBoltHalf =
    8;  // a strip's reach to each side of its line (a rail's: r_railCoreWidth)
constexpr float kRailDropNear = 12, kRailDropFar = 8;  // a rail lies lower than its shot went
constexpr float kFlashDrop = 24;     // the teleport's model under the place it marks
constexpr float kCrackleBack = 16;   // the crackle, short of what the bolt struck
constexpr int32_t kPuffStepMs = 50;  // a puff of smoke this often
// A bubble: half its side, how fast it drifts each way and rises, how long it lasts at least and
// how much longer at most; a shot's bubbles are this far apart, a missile's this near
// (q3_demo_fx.hpp's, the shared bubbles' too); the most one line throws.
constexpr float kBubbleRadius = 3, kBubbleDrift = 5, kBubbleRise = 6;
constexpr int32_t kBubbleMs = 1000, kBubbleMoreMs = 250;
constexpr float kShotBubbles = kQ3ShotBubbleSpace, kMissileBubbles = kQ3MissileBubbleSpace;
constexpr size_t kBubbleMost = 64;
// A rail's rings: how far below the shot its muzzle end lies, how far out the first is, the
// step along it (a ring every other step), their distance from the line and drift out from it,
// their size, the tenth of a turn each step winds on, how long the first lasts, and the most.
constexpr float kRingsDrop = 4, kRingsFrom = 20, kRingStep = 5, kRingOut = 4, kRingDrift = 6;
constexpr float kRingRadius = 1.1f, kRingTurn = 10;
constexpr int32_t kRingFirstTurn = 18, kRingTurns = 36, kRingMs = 600;
constexpr size_t kRingsMost = 256;
// A rocket's film: how far off the wall it starts and how fast it drifts from it, how long it
// plays, its half width and half height at the start and the end (the width grows by the
// frames' own shape, the height to the end's size).
constexpr float kFilmOff = 24, kFilmDrift = 64;
constexpr int32_t kFilmMs = 1400;
constexpr float kFilmWideFrom = 20, kFilmWideTo = 30 * 1.405f, kFilmTallFrom = 20 * 1.405f,
                kFilmTallTo = 30;
// A plasma ball's spark: how far off the ball along each of its axes it starts, its speed's
// middle and spread along them, its life, size and colour (the plasma's light at a quarter) and
// how solid it starts; how much slower in water; how fast things fall.
constexpr float kSparkOff = 2;
constexpr std::array<float, 3> kSparkSpeed{60, 40, 100}, kSparkSpread{120, 80, 200};
constexpr int32_t kSparkMs = 600;
constexpr float kSparkRadius = 0.25f, kSparkAlpha = 0.25f, kSparkWet = 0.1f, kGravity = 800;
constexpr std::array<uint8_t, 3> kSparkRgb{37, 37, 63};
constexpr float kSmokeSolid = 0.33f;  // smoke and fire at their most solid
constexpr float kPadPuff = 32;        // a jump pad's puff, units to each side
constexpr int32_t kPadPuffMs = 1000;  // and how long it takes to thin to nothing
// Haste's puffs: one this often, this far under the figure's place, its size at first (it
// doubles by its end) and its life.
constexpr int32_t kHasteStepMs = 100, kHastePuffMs = 500;
constexpr float kHasteDrop = 16, kHastePuff = 8;
// A shotgun's smoke: its size, how far ahead of the muzzle it starts, how fast it rises and
// how long it hangs.
constexpr float kMuzzleSmoke = 32, kMuzzleSmokeAhead = 32, kMuzzleSmokeRises = 8;
constexpr int32_t kMuzzleSmokeMs = 900;
// In the modern look, whose muzzle fire has smoke of its own: a breath of it, soon gone.
constexpr float kMuzzleBreath = 14;
constexpr float kMuzzleBreathSolid = 0.3f;  // of the classic puff's
constexpr int32_t kMuzzleBreathMs = 350;
// A muzzle no weapon's model has told of: this far ahead of the eye, the eye this high.
constexpr float kMuzzleAhead = 14, kEyeHigh = 26;
constexpr float kPelletDent = 4;   // the mark a pellet leaves, half its side
constexpr int32_t kDripMs = 2000;  // how long a drip of blood is seen
constexpr float kDripSinks = 40;   // and how far it sinks meanwhile
constexpr float kDripNear = 20;    // an eye this near does not see it
constexpr float kPlumApart = 20;   // two scores this near in height: the later starts lower
constexpr std::array<float, 3> kOwnColour{1, 1, 1};  // a pellet's dent: the wall's own shade

struct Trail {
  int32_t weapon;
  float full;         // a puff's size at its end, units
  int32_t life_ms;    // and how long it takes to get there
  bool nail = false;  // drawn as a nail's trail, not smoke
};
constexpr Trail kTrails[] = {
    {gc::kQ3RocketLauncher, 64, 2000},
    {gc::kQ3GrenadeLauncher, 32, 700},
    {gc::kQ3ProxLauncher, 32, 700},
    {gc::kQ3Nailgun, 16, 250, true},
};

// A launcher whose burst is the grenade's.
inline bool grenade_like(int32_t weapon) {
  return weapon == gc::kQ3GrenadeLauncher || weapon == gc::kQ3ProxLauncher;
}

// A number that is the same for the same place and salt, and unlike for any other.
inline uint32_t chance(const Vec3f& at, int32_t salt) {
  uint32_t h = uint32_t(salt) * 2654435761u + 0x9e3779b9u;
  for (const float v : {at.x, at.y, at.z}) {
    h ^= std::bit_cast<uint32_t>(v);
    h *= 16777619u;
    h ^= h >> 13;
  }
  return h;
}

inline uint8_t byte_of(float share) { return uint8_t(std::clamp(share, 0.0f, 1.0f) * 255.0f); }

}  // namespace detail::q3_effect_meshes

}  // namespace shooters_edge::client
