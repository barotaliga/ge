// WHAT A HIT LEAVES in a Return to Castle Wolfenstein level: a blast's fire, smoke and burn, a
// round's sparks, chips and hole, earth and water thrown up, and the streak of a round in flight.
//
//   rtcw_scene(book, in, &scene);                       // scene.hits: what the entities tell
//   step_rtcw_trails(trails, ...);
//   step_rtcw_hits(hits, trails, scene.hits, world, now_ms, dice);
//   ... hits.streaks (rtcw_streak_corners), hits.rings, hits.marks; the rest joins the trails
//
// - **Heard once.** An entity tells of a hit for as long as it is sent; `RtcwHits` remembers who
//   told what, so each is shown once.
// - **Blasts** are a table by what burst and by release: runs of fire and
//   smoke pictures thrown about it, chips that fly and bounce trailing smoke, and in multiplayer
//   earth where the ground is loose, or a ring and spray on the water over one that is under it.
// - **Rounds** throw a puff and chips off a wall and now and then sparks, seldom in the campaign;
//   loose earth splashes instead, and snow does both. Holes are marked only near the eye, unless a
//   scope made them.
// - **Streaks** fly from the shooter's muzzle to the wall at 4500 units a second; a round that
//   met a body shows one for an instant, four times in ten.
// - **Marks** are only asked for here (`marks`, this frame's): the drawer cuts them to the map.
//
// ge:summary Blasts, bullet hits, sparks, chips, splashes, tracers and the marks they ask for
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_hits explosion blast impact bullet-hole spark
// ge:keywords debris tracer splash ripple burn-mark smoke-puff client
// ge:skill render
// ge:test tests/rtcw_hits_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <unordered_map>
#include <vector>

#include "core/prng.hpp"
#include "gen3/path.hpp"
#include "shooters_edge/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

enum class RtcwHitKind : uint8_t {
  kGrenade,
  kRocket,
  kDynamite,
  kMortar,
  kGreat,  // a barrel or the like, larger than a rocket's
  kSmall,
  kRound,   // on a wall
  kInBody,  // a round, in a body
  kBlade,   // a blade on a wall
};

struct RtcwSceneHit {
  int32_t entity = 0, turn = 0;  // who tells it, and which of its tellings this is
  RtcwHitKind kind = RtcwHitKind::kRound;
  float at[3] = {}, way[3] = {};  // `way`: off what was hit
  int32_t shooter = -1;           // the entity whose muzzle the round left
  int32_t off = -1;               // the body whose shield threw it back
};

// The level as a hit asks of it, by the caller.
struct RtcwHitTrace {
  float fraction = 1, end[3] = {}, normal[3] = {};
  int32_t surface = 0;  // its flags (rtcw_surfaces.hpp)
  bool inside = false;  // it began in a solid
};
struct RtcwHitWorld {
  std::function<RtcwHitTrace(const float (&from)[3], const float (&to)[3], bool water)> trace;
  std::function<bool(const float (&at)[3])> wet;
  // Where `entity`'s gun ends; false: it is not seen.
  std::function<bool(int32_t entity, float (*at)[3])> muzzle;
  float eye[3] = {};
  int32_t scoped = -1;  // an entity who aims through a scope, its rounds' holes seen at any reach
};

enum class RtcwMarkKind : uint8_t { kRound, kMetal, kWood, kCeramic, kGlass, kBurn };
inline constexpr size_t kRtcwMarkKinds = 6;

struct RtcwMarkAsked {
  RtcwMarkKind kind = RtcwMarkKind::kRound;
  float at[3] = {}, way[3] = {};
  float half = 0, turn = 0;  // units, degrees
};

struct RtcwStreak {
  float from[3] = {}, way[3] = {};
  float speed = 0, length = 0;
  int32_t since_ms = 0, for_ms = 0;
};

// A ring on water, flat on it; its picture's clock starts with it.
struct RtcwRing {
  float at[3] = {};
  float half = 0;
  int32_t since_ms = 0, for_ms = 1;
};

struct RtcwHits {
  // A chip of a blast, trailing smoke, or a spark: only their ribbons are seen.
  struct Thrown {
    ge::gen3::Path path;
    float at[3] = {};
    int32_t from_ms = 0, until_ms = 0, laid_ms = 0;
    int32_t ribbon = -1;
    bool spark = false;
  };
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  std::unordered_map<int32_t, int32_t> heard;  // by entity: the turn last told
  std::vector<Thrown> thrown;
  std::vector<RtcwStreak> streaks;
  std::vector<RtcwRing> rings;
  std::vector<RtcwMarkAsked> marks;
  int32_t now_ms = -1;
};

// After the trails' own step: what is thrown this frame joins what they keep.
void step_rtcw_hits(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwSceneHit> told,
                    const RtcwHitWorld& world, int32_t now_ms, ge::core::Rng& dice);

// A streak as the eye sees it: its corners at the far end left and right, then the near end
// right and left.
void rtcw_streak_corners(const RtcwStreak& streak, const RtcwGlowEye& eye, int32_t now_ms,
                         float (&out)[4][3]);

}  // namespace shooters_edge::client
