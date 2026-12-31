// WHAT THE HITS AND THE BLOOD OF A FRAME SHARE: small vectors, the dice, and where a puff, a mark
// or a thrown piece is kept. For rtcw_hits.cpp and rtcw_blood.cpp alone.
//
// ge:summary The frame of hits rtcw_hits.cpp and rtcw_blood.cpp both write to, and its dice
// ge:keywords rtcw rtcw_hits rtcw_blood hit-scene internal client
// ge:skill render
// ge:test tests/rtcw_blood_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"

namespace shooters_edge::client::hit_scene {

using V3 = std::array<float, 3>;

inline float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}
// Its length, `v` left a unit long.
inline float unit(V3& v) {
  const auto far = static_cast<float>(std::sqrt(static_cast<double>(dot(v, v))));
  if (far > 0)
    for (float& c : v) c /= far;
  return far;
}
inline V3 of(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
inline void put(const V3& v, float (&to)[3]) { std::copy_n(v.begin(), 3, to); }

// A frame of hits being shown: where all of it goes, and its dice.
struct Scene {
  RtcwHits& hits;
  RtcwTrails& trails;
  const RtcwHitWorld& world;
  ge::core::Rng& dice;
  int32_t now = 0;

  float up_to(float most) { return static_cast<float>(ge::core::range(dice, 0, 1)) * most; }
  float aside(float most) { return static_cast<float>(ge::core::range(dice, -1, 1)) * most; }
  int32_t whole(int32_t most) { return ge::core::int_in(dice, 0, most); }
  V3 strayed(const V3& v, float most) {
    return {v[0] + aside(most), v[1] + aside(most), v[2] + aside(most)};
  }
  RtcwHitTrace trace(const V3& from, const V3& to, bool water = false) const {
    float a[3], b[3];
    put(from, a), put(to, b);
    return world.trace(a, b, water);
  }
  bool wet(const V3& at) const {
    float p[3];
    put(at, p);
    return world.wet(p);
  }
  RtcwPuff& puff(RtcwPuffKind kind, const V3& at, const V3& drift, int32_t for_ms) {
    RtcwPuff& p = trails.puffs.emplace_back();
    p.kind = kind;
    put(at, p.at), put(drift, p.drift);
    p.from_ms = now;
    p.for_ms = std::max(1, for_ms);
    return p;
  }
  void mark(RtcwMarkKind kind, const V3& at, const V3& way, float half) {
    RtcwMarkAsked& m = hits.marks.emplace_back();
    m.kind = kind;
    put(at, m.at), put(way, m.way);
    m.half = half;
    m.turn = up_to(360);
  }
};

// A piece in flight by its path; the oldest goes when there are too many.
RtcwHits::Thrown& throw_one(Scene& s, const V3& at, const V3& rate, int32_t for_ms);

// Rounds, kicks and missiles that met a body: spurts out of it, a stain on what is behind it.
void bleed(Scene& s, const RtcwSceneHit& hit);
// A body blown to its pieces.
void blow_apart(Scene& s, const RtcwSceneHit& hit);
void lose_hat(Scene& s, const RtcwSceneHit& hit);
// A thing of the map broken to bits of what it was made of, or furniture to shards
// (rtcw_debris.cpp).
void fall_apart(Scene& s, const RtcwSceneHit& hit);
void fly_to_shards(Scene& s, const RtcwSceneHit& hit);
// What a level blows out (rtcw_blown.cpp).
void smoke(Scene& s, const RtcwSceneHit& hit);
void dust(Scene& s, const RtcwSceneHit& hit);
void leak(Scene& s, const RtcwSceneHit& hit);
void slick(Scene& s, const RtcwSceneHit& hit);
void step_leaks(Scene& s);
// A puff that rises, turns and grows to twice its size (rtcw_hits.cpp).
void haze(Scene& s, const V3& at, float rise, int32_t for_ms, float spin, uint8_t strength = 63);
// The pieces moved on to now.
void step_pieces(Scene& s);

}  // namespace shooters_edge::client::hit_scene
