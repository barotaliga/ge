// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each blast's and round's pieces, speeds and sizes: numbers the game's look fixes)
//
// What a hit leaves (rtcw_hits.hpp).
//
// ge:summary The blasts' table; rounds by surface; chips and sparks stepped; streaks' corners
// ge:keywords rtcw rtcw_hits step_rtcw_hits rtcw_streak_corners blast-table chips sparks splash
// ge:skill render
// ge:test tests/rtcw_hits_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hit_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surfaces.hpp"

namespace shooters_edge::client {

namespace {

namespace core = ge::core;
namespace gc = ge::classic;
namespace g3 = ge::gen3;
using Puff = RtcwPuffKind;
using namespace hit_scene;  // NOLINT(google-build-using-namespace): its own other half

// Pictures of fire or smoke about a blast. A number with a second is that much at least and up to
// the second more, by chance.
struct Plume {
  Puff picture = Puff::kFire;
  int32_t count = 0;
  float out = 0;      // it starts this far off the wall
  float scatter = 0;  // and up to this far aside
  float speed = 0, speed_more = 0;
  float stray = 0;  // of its speed, aside; one that strays leaves by the ground's own facing
  float rise = 0;   // each up to this much faster upward than the one before
  int32_t for_ms = 1000, for_more = 0;
  float size = 10, grown = 100, grown_more = 0;
};
struct Chips {
  int32_t count = 0, more = 0;
  float speed = 0, speed_more = 0;
  int32_t for_ms = 1400, for_more = 0;
};
struct Splash {
  int32_t count = 0;  // aside the one in its middle
  float speed = 0, speed_more = 0;
  float stray = 0.5f;
  int32_t for_ms = 900;
  float high = 0, wide = 0, strength = 0.125f;
};
struct Blast {
  std::array<Plume, 2> plumes{};
  Chips chips{};
  // Multiplayer's: loose earth under it, and what shows instead of all this one under water.
  Splash earth{};
  std::array<Splash, 2> spray{};
  float ring = 0;
  int32_t ring_ms = 1000;
};

constexpr size_t kBlasts = 6;
constexpr Chips kFewChips{.count = 7, .more = 1, .speed = 280};
constexpr Chips kSlowChips{.count = 7, .more = 1, .speed = 120, .for_ms = 2000};
constexpr Plume kCampaignSmoke{.picture = Puff::kDim,
                               .count = 5,
                               .out = 64,
                               .scatter = 24,
                               .rise = 49,
                               .for_ms = 3500,
                               .for_more = 249,
                               .size = 10,
                               .grown = 250,
                               .grown_more = 59};

// By RtcwHitKind, the campaign's.
constexpr std::array<Blast, kBlasts> kCampaign = {{
    {.plumes = {{{.picture = Puff::kBlue,
                  .count = 1,
                  .out = 16,
                  .speed = 100,
                  .for_ms = 700,
                  .size = 20,
                  .grown = 160}}},
     .chips = kFewChips},
    {.plumes = {{{.count = 1, .out = 24, .speed = 64, .for_ms = 1400, .size = 40, .grown = 70},
                 {.count = 2,
                  .out = 24,
                  .scatter = 16,
                  .speed = 64,
                  .for_ms = 1400,
                  .size = 15,
                  .grown = 40,
                  .grown_more = 29}}},
     .chips = kSlowChips},
    {.plumes = {{kCampaignSmoke,
                 {.count = 1, .out = 16, .speed = 100, .for_ms = 1200, .size = 9, .grown = 300}}},
     .chips = kFewChips},
    {.plumes = {{kCampaignSmoke,
                 {.picture = Puff::kBlue,
                  .count = 1,
                  .out = 24,
                  .speed = 64,
                  .size = 20,
                  .grown = 300}}}},
    {.plumes = {{{.count = 1, .out = 24, .speed = 64, .for_ms = 1200, .size = 20, .grown = 300},
                 {.count = 4,
                  .out = 32,
                  .scatter = 32,
                  .speed = 64,
                  .for_ms = 1200,
                  .size = 40,
                  .grown = 160,
                  .grown_more = 119}}},
     .chips = kSlowChips},
    {.plumes = {{{.count = 1, .out = 16, .speed = 64, .for_ms = 600, .size = 6, .grown = 50}}},
     .chips = kFewChips},
}};

constexpr Splash kHighSpray{
    .count = 15, .speed = 400, .speed_more = 200, .for_ms = 900, .high = 512, .wide = 128};
constexpr Splash kFlatSpray{
    .count = 15, .speed = 400, .speed_more = 600, .for_ms = 1400, .high = 128, .wide = 512};
constexpr Splash kMuchEarth{.count = 10,
                            .speed = 400,
                            .speed_more = 200,
                            .for_ms = 3000,
                            .high = 400,
                            .wide = 256,
                            .strength = 0.25f};
constexpr Blast kMatchRocket{
    .plumes = {{{.count = 1,
                 .out = 24,
                 .speed = 64,
                 .for_ms = 1600,
                 .size = 20,
                 .grown = 200,
                 .grown_more = 400},
                {.count = 4,
                 .scatter = 50,
                 .speed = 300,
                 .stray = 0.35f,
                 .for_ms = 1600,
                 .size = 40,
                 .grown = 260,
                 .grown_more = 119}}},
    .chips =
        {.count = 5, .more = 4, .speed = 400, .speed_more = 200, .for_ms = 1000, .for_more = 1999},
    .earth = kMuchEarth,
    .spray = {{kHighSpray, kFlatSpray}},
    .ring = 300,
    .ring_ms = 2000};

// And multiplayer's.
constexpr std::array<Blast, kBlasts> kMatch = {{
    {.plumes = {{{.count = 1, .out = 16, .speed = 100, .for_ms = 700, .size = 60, .grown = 240}}},
     .chips = kFewChips,
     .earth =
         {.count = 10, .speed = 400, .for_ms = 2000, .high = 200, .wide = 75, .strength = 0.25f},
     .spray = {{{.count = 15, .speed = 400, .for_ms = 900, .high = 256, .wide = 128}}},
     .ring = 150},
    kMatchRocket,
    {.plumes = {{{.picture = Puff::kBlack,
                  .count = 3,
                  .scatter = 150,
                  .speed = 130,
                  .stray = 0.35f,
                  .for_ms = 6000,
                  .for_more = 2000,
                  .size = 40,
                  .grown = 400,
                  .grown_more = 200},
                 {.count = 4,
                  .scatter = 100,
                  .speed = 300,
                  .speed_more = 100,
                  .stray = 0.65f,
                  .for_ms = 1000,
                  .for_more = 1449,
                  .size = 40,
                  .grown = 400,
                  .grown_more = 200}}},
     .chips = {.count = 12,
               .more = 11,
               .speed = 400,
               .speed_more = 200,
               .for_ms = 1400,
               .for_more = 1999},
     .earth = kMuchEarth,
     .spray = {{kHighSpray, kFlatSpray}},
     .ring = 300,
     .ring_ms = 2000},
    {.plumes = {{{.picture = Puff::kBlack,
                  .count = 5,
                  .out = 64,
                  .scatter = 24,
                  .rise = 49,
                  .for_ms = 3500,
                  .for_more = 249,
                  .size = 10,
                  .grown = 250,
                  .grown_more = 59},
                 {.count = 1, .out = 24, .speed = 64, .size = 20, .grown = 300}}},
     .earth =
         {.count = 10, .speed = 600, .for_ms = 2000, .high = 275, .wide = 125, .strength = 0.25f},
     .spray = {{{.count = 15, .speed = 900, .for_ms = 1800, .high = 350, .wide = 128}}},
     .ring = 150},
    kMatchRocket,
    kCampaign[static_cast<size_t>(RtcwHitKind::kSmall)],
}};

constexpr float kFireWide = 1.405f;  // the fire's pictures end this much wider than high
constexpr float kBurn = 64;
constexpr float kHolesSeen = 384;
constexpr int32_t kChipStep = 50, kSparkStep = 16;
constexpr size_t kMostThrown = 128;
constexpr int32_t kLoose = gc::kRtcwSurfGrass | gc::kRtcwSurfGravel;

void splash(Scene& s, Puff kind, const Splash& look, const V3& at, const V3& way) {
  if (look.high <= 0) return;
  const float speed = look.speed + s.up_to(look.speed_more);
  for (int32_t n = 0; n <= look.count; ++n) {
    V3 drift{0, 0, speed};
    if (n > 0)
      drift = {way[0] * s.aside(speed * look.stray), way[1] * s.aside(speed * look.stray),
               way[2] * s.up_to(speed)};
    RtcwPuff& p = s.puff(kind, at, drift, look.for_ms + (n > 0 ? s.whole(look.for_ms / 2) : 0));
    p.size = p.grown = look.high;
    p.across = p.spread = look.wide;
    p.pull = 330;
    p.colour[3] = static_cast<uint8_t>(look.strength * 255);
  }
}

void plume(Scene& s, const Plume& look, const V3& at, const V3& way, const V3& ground) {
  const float speed = look.speed;
  V3 drift{way[0] * speed, way[1] * speed, way[2] * speed};
  for (int32_t n = 0; n < look.count; ++n) {
    if (look.stray > 0) {
      const V3 off = s.strayed(ground, look.stray);
      drift = along({}, off, speed + s.up_to(look.speed_more));
    }
    drift[2] += s.up_to(look.rise);
    RtcwPuff& p = s.puff(look.picture, s.strayed(along(at, way, look.out), look.scatter), drift,
                         look.for_ms + s.whole(look.for_more));
    p.size = look.size;
    p.grown = look.grown + s.up_to(look.grown_more);
    p.turn = s.aside(179);
    if (look.picture != Puff::kFire) continue;
    // Its first size is its width, its last its height.
    p.across = p.size * kFireWide, p.spread = p.grown;
    p.grown *= kFireWide;
  }
}

// The way one chip flies off a face: up or down with a floor or a ceiling, up a little off a wall.
V3 chip_way(Scene& s, const V3& off) {
  V3 way = s.strayed(off, 0.9f);
  const bool level = std::abs(off[2]) > 0.5f;
  way[2] = level ? off[2] * (1 - s.up_to(0.8f)) : s.up_to(0.6f);
  return way;
}

void chips(Scene& s, const Chips& look, const V3& at, const V3& off) {
  const int32_t thrown = look.count == 0 ? 0 : look.count + s.whole(look.more);
  const float fast = look.speed + s.up_to(look.speed_more);
  const auto lasts = static_cast<float>(look.for_ms + s.whole(look.for_more));
  for (int32_t n = 0; n < thrown; ++n) {
    const V3 rate = along({}, chip_way(s, off), fast * (1 + s.aside(0.5f)));
    throw_one(s, at, rate, static_cast<int32_t>(lasts * (1 + s.aside(0.8f))));
  }
}

void burst(Scene& s, const RtcwSceneHit& hit) {
  const bool single = s.hits.release == gc::RtcwRelease::kSingle;
  const Blast& look = (single ? kCampaign : kMatch)[static_cast<size_t>(hit.kind)];
  const V3 at = of(hit.at), way = of(hit.way);
  const RtcwShared& shared = s.hits.effects.shared;
  if (!shared.scorches) s.mark(RtcwMarkKind::kBurn, at, way, kBurn);
  if (shared.explosions) return;
  if (!single && look.ring > 0 && s.wet(at)) {
    constexpr float kSky = 10000;
    const RtcwHitTrace top = s.trace(along(at, {0, 0, 1}, kSky), at, true);
    RtcwRing& ring = s.hits.rings.emplace_back();
    std::copy_n(top.end, 3, ring.at);
    ring.half = look.ring;
    ring.since_ms = s.now;
    ring.for_ms = look.ring_ms;
    for (const Splash& spray : look.spray) splash(s, Puff::kSpray, spray, of(top.end), way);
    // Its chips fly under water all the same, but for a grenade's.
    if (hit.kind != RtcwHitKind::kGrenade) chips(s, look.chips, at, way);
    return;
  }
  V3 ground{};
  if (!single) {
    constexpr float kUnder = 20;
    const RtcwHitTrace floor = s.trace(along(at, {0, 0, 1}, kUnder), along(at, {0, 0, -1}, kUnder));
    if (floor.fraction < 1) ground = of(floor.normal);
    if (floor.fraction < 1 && (floor.surface & kLoose) != 0)
      splash(s, Puff::kEarth, look.earth, at, way);
  }
  for (const Plume& p : look.plumes) plume(s, p, at, way, ground);
  chips(s, look.chips, at, way);
}

// Chips too small to be more than a speck, `count` of them.
void specks(Scene& s, const V3& at, const V3& way, int32_t count, float speed, float stray) {
  for (int32_t n = count; n > 0; --n) {
    V3 drift = along({}, s.strayed(way, stray), speed);
    drift[2] -= 20;
    RtcwPuff& p = s.puff(Puff::kChip, along(at, way, 2 + s.up_to(4)), drift, 300 + s.whole(299));
    p.size = p.grown = 0.5f;
    p.pull = 60;
  }
}

// What a round knocks off a wall.
void grit(Scene& s, const V3& at, const V3& way) { specks(s, at, way, 3 + s.whole(5), 20, 1); }

// Black smoke and a few chips off the wall it hung on.
void alarm_gone(Scene& s, const RtcwSceneHit& hit) {
  constexpr Plume kSmoke{.picture = Puff::kDim,
                         .count = 5,
                         .out = 2,
                         .scatter = 4,
                         .speed = 6,
                         .rise = 9,
                         .for_ms = 3500,
                         .for_more = 249,
                         .size = 4,
                         .grown = 50,
                         .grown_more = 19};
  constexpr Chips kPieces{.count = 3, .more = 1, .speed = 80, .for_ms = 1000};
  plume(s, kSmoke, of(hit.at), of(hit.way), {});
  chips(s, kPieces, of(hit.at), of(hit.way));
}

void sparks(Scene& s, const V3& at, const V3& way) {
  constexpr float kSpeed = 450;
  constexpr int32_t kLast = 300;
  for (int32_t n = 3 + s.whole(2); n > 0; --n)
    throw_one(s, along(at, way, 2 + s.up_to(4)), along({}, s.strayed(way, 0.5f), kSpeed),
              kLast - s.whole(kLast / 2))
        .look = RtcwRibbonLook::kSpark;
}

RtcwMarkKind hole_in(int32_t surface, float* half) {
  if ((surface & gc::kRtcwSurfMetal) != 0) return RtcwMarkKind::kMetal;
  if ((surface & gc::kRtcwSurfWood) != 0) return *half += 1, RtcwMarkKind::kWood;
  if ((surface & gc::kRtcwSurfCeramic) != 0) return *half += 2, RtcwMarkKind::kCeramic;
  if ((surface & gc::kRtcwSurfGlass) != 0) return RtcwMarkKind::kGlass;
  return RtcwMarkKind::kRound;
}

// What a round throws up: count, speed and what is added to it, stray, how long, how high and wide,
// how strong.
struct Ground {
  Splash snow, earth;
};
constexpr std::array<Ground, 2> kGrounds = {{
    {{3, 120, 0, 0.6f, 900, 20, 4, 0.3f}, {3, 190, 0, 0.1f, 800, 60, 10, 0.5f}},  // the campaign's
    {{5, 190, 0, 0.25f, 900, 80, 32, 0.5f}, {5, 190, 0, 0.5f, 900, 80, 16, 0.5f}},  // a match's
}};

// What flies off a wall where a round struck it.
void strike(Scene& s, const RtcwSceneHit& hit, int32_t surface) {
  if ((surface & gc::kRtcwSurfSky) != 0) return;
  const bool single = s.hits.release == gc::RtcwRelease::kSingle;
  const V3 at = of(hit.at), way = of(hit.way);
  const Ground& ground = kGrounds[single ? 0 : 1];
  const bool snow = (surface & gc::kRtcwSurfSnow) != 0, loose = (surface & kLoose) != 0;
  const RtcwShared& shared = s.hits.effects.shared;
  if (snow && !shared.hits) splash(s, Puff::kSpray, ground.snow, at, way);
  if (loose && (single || !snow) && !shared.hits) splash(s, Puff::kEarth, ground.earth, at, way);
  if (!loose && (single || !snow) && !shared.hits) {
    haze(s, along(at, way, 12), 20, 500, 255);
    grit(s, at, way);
    // Few of the campaign's rounds may spark, three in four of a match's.
    const bool may = single ? s.whole(31) >= 29 : s.whole(3) != 0;
    if (may && s.whole(2) == 0) sparks(s, at, way);
  }
  const V3 off{at[0] - s.world.eye[0], at[1] - s.world.eye[1], at[2] - s.world.eye[2]};
  if (shared.holes || (!hit.scoped && dot(off, off) >= kHolesSeen * kHolesSeen)) return;
  float half = 1.5f + static_cast<float>(s.whole(1));
  const RtcwMarkKind kind = hole_in(surface, &half);
  s.mark(kind, at, way, half);
}

// A match's round leaves bubbles along what it went of water.
void bubble(Scene& s, const V3& from, const V3& at) {
  constexpr float kHalf = 0.5f, kSeen = 1024;
  // The shared trails boil where they go through water.
  if (s.hits.release == gc::RtcwRelease::kSingle || s.hits.effects.shared.trails) return;
  const bool leaves = s.wet(from), enters = s.wet(at);
  if (!leaves && !enters) return;
  const V3 off{at[0] - s.world.eye[0], at[1] - s.world.eye[1], at[2] - s.world.eye[2]};
  if (!leaves && dot(off, off) >= kSeen * kSeen) return;
  float a[3], b[3];
  put(leaves ? from : at, a), put(leaves ? at : from, b);
  // Down to the water from the dry end.
  if (leaves != enters) std::copy_n(s.trace(of(b), of(a), true).end, 3, b);
  add_rtcw_bubbles(s.trails, a, b, kHalf, s.dice);
}

void round(Scene& s, const RtcwSceneHit& hit) {
  const RtcwEffects& on = s.hits.effects;
  float barrel[3];
  if (!s.world.muzzle(hit.off >= 0 ? hit.off : hit.shooter, &barrel)) return;
  const V3 from = of(barrel), at = of(hit.at);
  V3 way{at[0] - from[0], at[1] - from[1], at[2] - from[2]};
  const float far = unit(way);
  bubble(s, from, at);
  RtcwStreak streak;
  put(from, streak.from), put(way, streak.way);
  streak.since_ms = s.now;
  streak.length = on.streak_long, streak.half_wide = on.streak_half_wide;
  if (hit.kind == RtcwHitKind::kInBody) {
    bleed(s, hit);
    constexpr float kLeast = 100;
    if (far < kLeast || s.up_to(1) >= on.streak_chance) return;
    const float begins = 50 + s.up_to(far - 60);
    put(along(from, way, begins), streak.from);
    streak.length = std::min(on.streak_long, far - begins);
    s.hits.streaks.push_back(streak);
    return;
  }
  if (on.streak_chance > 0 && on.streak_speed > 0 && far >= 2 * on.streak_long) {
    streak.speed = on.streak_speed;
    streak.for_ms = static_cast<int32_t>(1000 * (far - on.streak_long) / on.streak_speed);
    s.hits.streaks.push_back(streak);
  }
  if (!s.wet(from) && s.wet(at)) {
    constexpr Splash kSmall{.count = 5, .speed = 190, .for_ms = 900, .high = 50, .wide = 12};
    constexpr Splash kMatchSmall{.count = 5, .speed = 190, .for_ms = 900, .high = 80, .wide = 16};
    const RtcwHitTrace top = s.trace(from, at, true);
    RtcwRing& ring = s.hits.rings.emplace_back();
    std::copy_n(top.end, 3, ring.at);
    ring.half = 32;
    ring.since_ms = s.now;
    ring.for_ms = 1000;
    splash(s, Puff::kSpray, s.hits.release == gc::RtcwRelease::kSingle ? kSmall : kMatchSmall,
           of(top.end), of(top.normal));
    return;
  }
  // What it struck is asked for again: the hit tells only where.
  constexpr float kBack = 4, kOn = 64;
  strike(s, hit, s.trace(along(at, way, -kBack), along(at, way, kOn)).surface);
}

// What a map asks for at a spot.
void effect(Scene& s, const RtcwSceneHit& hit) {
  constexpr int32_t kFire = 1, kBlast = 2, kSmoke = 4, kRubble = 8, kChips = 64;
  constexpr V3 kUp{0, 0, 1};
  constexpr Plume kFlare{
      .count = 1, .out = 16, .speed = 100, .for_ms = 1200, .size = 9, .grown = 300};
  constexpr Plume kFlash{.picture = Puff::kBlue,
                         .count = 1,
                         .out = 16,
                         .speed = 100,
                         .for_ms = 500,
                         .size = 20,
                         .grown = 160};
  const V3 at = of(hit.at);
  const auto asked = [&hit](int32_t word) { return (hit.shows & word) != 0; };
  const RtcwShared& shared = s.hits.effects.shared;
  if (asked(kFire) && !shared.explosions) {
    plume(s, kCampaignSmoke, at, kUp, {});
    plume(s, kFlare, at, kUp, {});
    chips(s, kFewChips, at, kUp);
  }
  if (asked(kSmoke) || (asked(kBlast) && !shared.explosions)) plume(s, kCampaignSmoke, at, kUp, {});
  if (asked(kBlast) && !shared.explosions) plume(s, kFlash, at, kUp, {});
  if (asked(kFire | kBlast) && !shared.scorches) s.mark(RtcwMarkKind::kBurn, at, kUp, kBurn);
  if (asked(kRubble)) fall_apart(s, hit);
  if (asked(kChips)) chips(s, kFewChips, at, kUp);
}

// The mouth of a level's mortar as it goes off. Its flash looks away from the eye.
void lobbed(Scene& s, const RtcwSceneHit& hit) {
  constexpr int32_t kSmoke = 1, kFlash = 2;
  constexpr float kReach = 200, kFlickers = 31;
  const V3 at = of(hit.at);
  if ((hit.shows & kSmoke) != 0) haze(s, at, 20, 500, 30);
  if ((hit.shows & kFlash) == 0) return;
  s.trails.lights.push_back(
      {.at = {at[0], at[1], at[2]}, .colour = {1, 1, 1}, .reach = kReach + s.up_to(kFlickers)});
  const V3 off{at[0] - s.world.eye[0], at[1] - s.world.eye[1], at[2] - s.world.eye[2]};
  constexpr float kDegrees = 180 / std::numbers::pi_v<float>;
  RtcwHits::Piece& flash = s.hits.pieces.emplace_back();
  flash.model = static_cast<int32_t>(kRtcwMortarFlash);
  flash.from_ms = flash.until_ms = s.now;
  flash.thins.over_s = 0;
  std::copy_n(hit.at, 3, flash.at);
  flash.turned[0] = -std::atan2(off[2], std::hypot(off[0], off[1])) * kDegrees;
  flash.turned[1] = std::atan2(off[1], off[0]) * kDegrees;
}

void take(Scene& s, const RtcwSceneHit& hit) {
  if (hit.kind == RtcwHitKind::kHatOff) return lose_hat(s, hit);
  if (hit.kind != RtcwHitKind::kInBody && hit.body >= 0) bleed(s, hit);
  switch (hit.kind) {
    case RtcwHitKind::kRound:
    case RtcwHitKind::kInBody:
      return round(s, hit);
    case RtcwHitKind::kInPieces:
      return blow_apart(s, hit);
    case RtcwHitKind::kAlarmGone:
      return alarm_gone(s, hit);
    case RtcwHitKind::kLampGone:
      // It bursts for as long as six frames.
      for (int32_t n = 0; n < 6; ++n) fall_apart(s, hit);
      return;
    case RtcwHitKind::kApart:
      return fall_apart(s, hit);
    case RtcwHitKind::kShards:
      return fly_to_shards(s, hit);
    case RtcwHitKind::kEffect:
      return effect(s, hit);
    case RtcwHitKind::kLobbed:
      return lobbed(s, hit);
    case RtcwHitKind::kSmoke:
      return smoke(s, hit);
    case RtcwHitKind::kDust:
      return dust(s, hit);
    case RtcwHitKind::kLeak:
      return leak(s, hit);
    case RtcwHitKind::kSlick:
      return slick(s, hit);
    case RtcwHitKind::kSlickGone:
      std::erase_if(s.hits.slicks, [&hit](const RtcwSlick& k) { return k.of == hit.mass; });
      return;
    case RtcwHitKind::kBlade:
      if (hit.body >= 0) return;
      grit(s, of(hit.at), of(hit.way));
      return s.mark(RtcwMarkKind::kRound, of(hit.at), of(hit.way),
                    1 + static_cast<float>(s.whole(1)));
    default:
      return burst(s, hit);
  }
}

// A piece turned back by what it struck, slower; slow on a floor, it comes to rest.
void bounce(RtcwHits::Thrown& t, const RtcwHitTrace& met, int32_t before, int32_t at_ms) {
  const auto step = static_cast<float>(at_ms - before);
  const int32_t when = before + static_cast<int32_t>(step * met.fraction);
  const ge::shooter::Vec3f rate = g3::path_rate_at(t.path, when);
  const V3 was{rate.x, rate.y, rate.z}, off = of(met.normal);
  V3 now = along(was, off, -2 * dot(was, off));
  for (float& c : now) c *= t.look == RtcwRibbonLook::kBlood ? 0.9f : 0.5f;
  constexpr float kSettles = 40;
  t.path.base = {met.end[0], met.end[1], met.end[2]};
  t.path.time = at_ms;
  t.path.delta = {now[0], now[1], now[2]};
  if (off[2] > 0 && now[2] < kSettles) t.path.kind = g3::PathKind::still;
}

// False: it is over.
bool step_thrown(Scene& s, RtcwHits::Thrown& t) {
  const bool spark = t.look == RtcwRibbonLook::kSpark, blood = t.look == RtcwRibbonLook::kBlood;
  const int32_t step = t.look == RtcwRibbonLook::kSmoke ? kChipStep : kSparkStep;
  while (t.laid_ms + step <= s.now) {
    const int32_t before = t.laid_ms, at_ms = before + step;
    if (at_ms > t.until_ms) return false;
    const ge::shooter::Vec3f to = g3::path_at(t.path, at_ms);
    RtcwHitTrace met = s.trace(of(t.at), {to.x, to.y, to.z});
    if (met.inside) met = {.fraction = 1, .end = {to.x, to.y, to.z}};
    std::copy_n(met.end, 3, t.at);
    const float part =
        static_cast<float>(at_ms - t.from_ms) / static_cast<float>(t.until_ms - t.from_ms);
    RtcwRibbon::Joint joint;
    if (blood) {
      joint.for_ms = 200;
      joint.wide = 3, joint.widened = 5;
      joint.strength = joint.faded = 1 - part;
    } else if (spark) {
      joint.for_ms = 200;
      joint.wide = joint.widened = 3 * part;
      joint.strength = std::min(1.0f, 2 * (1 - part));
    } else {
      const float left = 1 - 0.5f * part;
      joint.for_ms = static_cast<int32_t>(2000 * left);
      joint.wide = 1;
      joint.widened = 60 * left;
      joint.strength = met.fraction < 1 ? 0 : left;
    }
    add_rtcw_joint(s.trails, &t.ribbon, t.at, joint, t.look);
    t.laid_ms = at_ms;
    if (met.fraction >= 1) continue;
    if (spark) return false;
    bounce(t, met, before, at_ms);
    if (t.path.delta.x * t.path.delta.x + t.path.delta.y * t.path.delta.y +
            t.path.delta.z * t.path.delta.z <
        1)
      return false;
  }
  return true;
}

}  // namespace

RtcwHits::Thrown& hit_scene::throw_one(Scene& s, const V3& at, const V3& rate, int32_t for_ms) {
  if (s.hits.thrown.size() >= kMostThrown) s.hits.thrown.erase(s.hits.thrown.begin());
  RtcwHits::Thrown& t = s.hits.thrown.emplace_back();
  t.path = {.kind = g3::PathKind::low_gravity,
            .time = s.now,
            .base = {at[0], at[1], at[2]},
            .delta = {rate[0], rate[1], rate[2]}};
  put(at, t.at);
  t.from_ms = t.laid_ms = s.now;
  t.until_ms = s.now + for_ms;
  return t;
}

// A puff that rises, turns and grows to twice its size.
void hit_scene::haze(Scene& s, const V3& at, float rise, int32_t for_ms, float spin,
                     uint8_t strength) {
  RtcwPuff& p = s.puff(Puff::kHaze, at, {0, 0, rise}, for_ms);
  p.size = 8 + static_cast<float>(s.whole(3)), p.across = 8 + static_cast<float>(s.whole(3));
  p.grown = 2 * p.size, p.spread = 2 * p.across;
  p.spin = s.aside(spin);
  p.pull = -20;
  p.colour[3] = strength;
}

float rtcw_piece_fire(const RtcwHits::Piece& piece, int32_t now_ms) {
  if (now_ms <= piece.fire_from_ms || now_ms >= piece.fire_until_ms) return 0;
  return static_cast<float>(piece.fire_until_ms - now_ms) /
         static_cast<float>(piece.fire_until_ms - piece.fire_from_ms);
}

double rtcw_piece_left(const RtcwHits::Piece& piece, int32_t now_ms) {
  // One that does not thin is whole in its last frame too: a flash has no other.
  if (piece.thins.over_s <= 0) return 1;
  return ge::detail::thin_left(piece.thins, static_cast<double>(piece.until_ms - now_ms) / 1000, 0);
}

void forget_rtcw_hits(RtcwHits& hits) {
  RtcwHits none;
  none.release = hits.release, none.effects = hits.effects;
  none.now_ms = hits.now_ms;  // the marks on the walls are told a clock running back by it
  hits = std::move(none);
}

void step_rtcw_hits(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwSceneHit> told,
                    const RtcwHitWorld& world, int32_t now_ms, core::Rng& dice) {
  if (now_ms < hits.now_ms) forget_rtcw_hits(hits);
  hits.now_ms = now_ms;
  hits.marks.clear();
  hits.sounds.clear();
  hits.struck = 0;
  const auto over = [now_ms](const auto& it) { return now_ms > it.since_ms + it.for_ms; };
  std::erase_if(hits.streaks, over);
  std::erase_if(hits.rings, over);
  Scene s{.hits = hits, .trails = trails, .world = world, .dice = dice, .now = now_ms};
  std::unordered_map<int32_t, int32_t> heard;
  for (const RtcwSceneHit& hit : told) {
    const auto was = hits.heard.find(hit.entity);
    if (was == hits.heard.end() || was->second != hit.turn) take(s, hit);
    heard[hit.entity] = hit.turn;
  }
  hits.heard = std::move(heard);
  step_leaks(s);
  step_pieces(s);
  std::erase_if(hits.thrown, [&s](RtcwHits::Thrown& t) { return !step_thrown(s, t); });
}

void step_rtcw_wrecks(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwSceneWreck> wrecks,
                      int32_t now_ms, core::Rng& dice) {
  // How long passes between two of each, as a rule.
  constexpr float kSputterMs = 600, kSmokeMs = 36;
  const RtcwHitWorld nowhere;
  Scene s{.hits = hits, .trails = trails, .world = nowhere, .dice = dice, .now = now_ms};
  const auto passed = static_cast<float>(hits.wrecks_ms < 0 ? 0 : now_ms - hits.wrecks_ms);
  hits.wrecks_ms = now_ms;
  for (const RtcwSceneWreck& w : wrecks) {
    if (s.up_to(kSputterMs) < passed) specks(s, of(w.at), of(w.way), 4, 2, 16);
    if (w.smokes && s.up_to(kSmokeMs) < passed) haze(s, of(w.at), 8, 1000, 20);
  }
}

void rtcw_streak_corners(const RtcwStreak& streak, const RtcwGlowEye& eye, int32_t now_ms,
                         float (&out)[4][3]) {
  const float flown = streak.speed * static_cast<float>(now_ms - streak.since_ms) * 0.001f;
  const V3 way = of(streak.way);
  const V3 near = along(of(streak.from), way, flown), far = along(near, way, streak.length);
  // Across the streak as it lies on the screen.
  const float left = dot(way, eye.axes[1]), up = dot(way, eye.axes[2]);
  V3 side{};
  for (size_t i = 0; i < 3; ++i) side[i] = eye.axes[1][i] * up - eye.axes[2][i] * left;
  unit(side);
  put(along(far, side, streak.half_wide), out[0]);
  put(along(far, side, -streak.half_wide), out[1]);
  put(along(near, side, -streak.half_wide), out[2]);
  put(along(near, side, streak.half_wide), out[3]);
}

}  // namespace shooters_edge::client
