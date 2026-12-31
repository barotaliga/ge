// What a broken thing comes apart into (rtcw_debris.hpp).
//
// ge:summary Debris by what a thing was made of and its mass, shards, and a map's own effects
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_debris debris shard breakable func_explosive
// ge:keywords target_effect wood glass metal brick rock fabric client
// ge:skill render
// ge:test tests/rtcw_debris_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/client/rtcw_hit_scene.hpp"

namespace shooters_edge::client {

namespace {

using hit_scene::along;
using hit_scene::of;
using hit_scene::put;
using hit_scene::Scene;
using hit_scene::V3;
namespace g3 = ge::gen3;
using Piece = RtcwHits::Piece;

constexpr size_t kSizes = 6;
constexpr int32_t kNone = -1;

// Rows of kRtcwDebrisModels.
constexpr int32_t kWood = 0, kBrick = 6, kRubble = 12, kCloth = 15, kSplinter = 18;
constexpr int32_t kPane = kSplinter, kPlate = kSplinter + 4;

struct Bit {
  int32_t model = kNone;
  float size = 1;
};
// A stuff's bits, the smallest first.
struct Stuff {
  std::array<Bit, kSizes> bits{};
  int32_t small_goes_ms = 0;  // how much sooner the three smallest go
};
constexpr std::array<Stuff, 7> kStuffs = {{
    {.bits = {{{kWood, 0.5f},
               {kWood + 1, 0.6f},
               {kWood + 2, 0.7f},
               {kWood + 3, 0.5f},
               {kWood + 4},
               {kWood + 5}}},
     .small_goes_ms = 3000},
    {.bits = {{{}, {kPane + 1, 0.5f}, {kPane + 1}, {}, {kPane + 1}, {kPane}}}},
    {.bits = {{{}, {kPlate + 1, 0.5f}, {kPlate + 1}, {}, {kPlate + 1}, {kPlate}}}},
    {},  // flesh, which no pack has models of
    {.bits = {{{kBrick}, {kBrick + 1}, {kBrick + 2}, {kBrick + 3}, {kBrick + 4}, {kBrick + 5}}}},
    {.bits = {{{kBrick}, {kBrick + 1}, {kRubble}, {kRubble + 1}, {kRubble + 2}, {kRubble + 2}}},
     .small_goes_ms = 2000},
    {.bits = {{{}, {kCloth + 2, 0.5f}, {kCloth + 2}, {}, {kCloth + 1}, {kCloth}}}},
}};
constexpr int32_t kWooden = 0, kGlass = 1, kRocky = 5, kFabric = 6, kBricks = 4;

// How many of each size come out of a mass.
std::array<int32_t, kSizes> count_of(int32_t mass, int32_t stuff, bool crushes) {
  if (crushes && stuff == kRocky) return {5, 5, 4, 4, 4, mass / 250};
  std::array<int32_t, kSizes> n{mass / 5, mass / 10, mass / 15, mass / 37, mass / 76, mass / 250};
  n[0] = std::min(n[0], stuff == kWooden ? 10 : 20);
  n[1] = std::min(n[1], stuff == kWooden ? 10 : 15);
  n[2] = std::min(n[2], 10);
  return n;
}

Piece& launch(Scene& s, int32_t model, const V3& at, const V3& rate, g3::PathKind kind) {
  if (s.hits.pieces.size() >= RtcwHits::kMostPieces) s.hits.pieces.erase(s.hits.pieces.begin());
  Piece& p = s.hits.pieces.emplace_back();
  p.model = model;
  put(at, p.at);
  p.path = {.kind = kind,
            .time = s.now,
            .base = {at[0], at[1], at[2]},
            .delta = {rate[0], rate[1], rate[2]}};
  p.from_ms = p.laid_ms = s.now;
  p.until_ms = s.now + 5000 + s.whole(5000);
  constexpr float kTurns = 250;  // degrees a second, 50 more one way than the other
  for (size_t i = 0; i < 3; ++i) {
    p.turned[i] = s.up_to(31);
    p.turning[i] = s.aside(kTurns) + 50;
  }
  return p;
}

// One in eleven goes high; the rest fly the way of the blow, the faster the more there was.
V3 thrown(Scene& s, const RtcwSceneHit& hit, bool high) {
  V3 way = of(hit.way);
  hit_scene::unit(way);
  const float slow = hit.stuff == kFabric ? 0.3f : 1;
  V3 rate = along({}, way, high ? 80 : 200 + static_cast<float>(hit.mass));
  rate[0] += s.aside(50), rate[1] += s.aside(50);
  if (high)
    rate[2] = 200 + s.up_to(200);
  else
    rate[2] = way[2] != 0 ? s.up_to(200 * slow) : s.up_to(20);
  if (!high && hit.crushes && hit.stuff == kRocky) {
    constexpr float kFaster = 4, kFastest = 800;
    rate = along({}, rate, kFaster);
    while (hit_scene::dot(rate, rate) > kFastest * kFastest) rate = along({}, rate, 0.5f);
  }
  return rate;
}

}  // namespace

void hit_scene::fall_apart(Scene& s, const RtcwSceneHit& hit) {
  if (hit.stuff < 0 || static_cast<size_t>(hit.stuff) >= kStuffs.size()) return;
  const Stuff& stuff = kStuffs[static_cast<size_t>(hit.stuff)];
  RtcwSceneHit told = hit;
  if (hit.crushes && hit.stuff == kRocky) {
    // A whole ceiling comes down: only what falls near is thrown, the less the further off.
    constexpr float kNear = 800;
    const float x = hit.at[0] - s.world.eye[0], y = hit.at[1] - s.world.eye[1];
    const float far = std::sqrt(x * x + y * y);
    if (far > kNear) return;
    told.mass = static_cast<int32_t>(2 * static_cast<float>(hit.mass) * 0.4f * (1 - far / kNear));
  }
  const auto count = count_of(told.mass, told.stuff, told.crushes);
  for (size_t size = 0; size < kSizes; ++size) {
    const Bit& bit = stuff.bits[size];
    for (int32_t n = bit.model == kNone ? 0 : count[size]; n > 0; --n) {
      const bool high = told.stuff != kFabric && s.whole(10) == 0;
      const g3::PathKind kind = told.stuff == kFabric ? g3::PathKind::floating
                                : high || (!told.light && s.whole(1) == 0)
                                    ? g3::PathKind::gravity
                                    : g3::PathKind::low_gravity;
      Piece& p = launch(s, bit.model, of(told.at), thrown(s, told, high), kind);
      p.size = bit.size;
      p.wears = told.wears;
      if (!told.crushes && (told.stuff == kRocky || told.stuff == kBricks))
        p.lands = RtcwLanding::kRock;
      p.keeps = told.stuff == kFabric ? 0 : 0.2f;
      p.thins.over_s = told.stuff == kGlass ? 0 : 4;
      if (size < 3) p.until_ms -= stuff.small_goes_ms;
      if (told.crushes && (told.stuff == kRocky || told.stuff == kBricks)) {
        p.until_ms = s.now + 7000 + s.whole(5000);
        p.hurts = true;
      }
      if (told.stuff == kFabric)
        for (float& turning : p.turning) turning *= 0.3f;
    }
  }
}

void hit_scene::fly_to_shards(Scene& s, const RtcwSceneHit& hit) {
  constexpr int32_t kStuffsOfShards = 4;
  if (hit.stuff < 0 || hit.stuff >= kStuffsOfShards) return;
  const bool glass = hit.stuff == 0;
  for (int32_t n = 0; n < hit.count; ++n) {
    V3 way = of(hit.way);
    unit(way);
    V3 rate = along({}, way, 10 * static_cast<float>(hit.count));
    rate[0] += s.aside(50), rate[1] += s.aside(50);
    rate[2] = glass ? 50 + s.up_to(100) : 100 + s.up_to(200);
    launch(s, kSplinter + 2 * hit.stuff + s.whole(1), of(hit.at), rate, g3::PathKind::gravity)
        .keeps = 0.4f;
  }
}

}  // namespace shooters_edge::client
