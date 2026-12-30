// The player's own shots drawn from the held weapon's muzzle (own_shots.hpp).
//
// ge:summary own_shots: whose missile, its share of the gun's shift, lines' kept shift
// ge:keywords own-shots own_shot_at own_line_shift muzzle-follow r_viewmodel_x
// ge:skill render shooter
// ge:test tests/shooters_edge_own_shots_test.cpp
#include "shooters_edge/client/own_shots.hpp"

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"

namespace shooters_edge::client {

using ge::shooter::Vec3f;

namespace {

OwnShots::Shot* find(std::vector<OwnShots::Shot>& list, int32_t key) {
  for (OwnShots::Shot& s : list)
    if (s.key == key) return &s;
  return nullptr;
}

// The shift that takes a shot first seen at `at` to the muzzle `from`: square to the view, none when the
// muzzle is farther than kOwnShotMuzzleU off its way (not his, or not from that gun).
bool to_muzzle(const OwnShots& o, const Vec3f& from, const Vec3f& at, Vec3f& shift) {
  if (!o.to_muzzle) {
    shift = o.shift;
    return true;
  }
  const Vec3f d = from - at;
  shift = ge::shooter::mad(d, -ge::shooter::dot(d, o.forward), o.forward);
  return ge::shooter::length(shift) <= kOwnShotMuzzleU;
}

// The tip a new shot at `at`, flying along `yaw`, leaves: of two barrels the one on its side.
Vec3f tip_of(OwnShots& o, const Vec3f& at, const float* yaw) {
  if (!o.pair) return o.muzzle;
  const Vec3f right = yaw != nullptr
                          ? ge::shooter::angle_vectors({0, *yaw, 0}).right
                          : ge::shooter::cross(o.forward, Vec3f{0, 0, 1});
  const float across = ge::shooter::dot(at - o.eye, right);
  const float turned = across - o.across;
  const bool compared = o.since < kOwnShotTurnFrames && std::fabs(turned) > kOwnShotTurnU;
  const float side = compared ? turned : across;
  o.across = across;
  o.since = 0;
  if (!compared && std::fabs(across) < kOwnShotSideU) return o.muzzle;
  const bool first_right =
      ge::shooter::dot(o.tips[0], right) > ge::shooter::dot(o.tips[1], right);
  return o.tips[(side > 0) == first_right ? 0 : 1];
}

}  // namespace

void own_shots_begin(OwnShots& o, const Vec3f& shift, const Vec3f& eye, const Vec3f& forward) {
  if (o.to_muzzle) {  // the look changed: begun again
    o.shots.clear();
    o.lines.clear();
  }
  o.to_muzzle = false;
  o.on = !(shift == Vec3f{0, 0, 0});
  o.shift = shift;
  o.eye = eye;
  o.forward = forward;
  if (!o.on) {
    o.shots.clear();
    o.lines.clear();
  }
}

void own_shots_toward(OwnShots& o, const Vec3f& eye, const Vec3f& forward) {
  if (!o.to_muzzle) {  // the look changed: begun again
    o.shots.clear();
    o.lines.clear();
  }
  o.to_muzzle = true;
  o.on = o.has_muzzle;
  o.shift = {0, 0, 0};
  o.eye = eye;
  o.forward = forward;
  if (!o.on) {
    o.shots.clear();
    o.lines.clear();
  }
}

void own_shots_muzzle(OwnShots& o, bool drawn, const double at_m[3]) {
  const double u = 1 / ge::brush::kUnitM;
  own_shots_muzzle(o, drawn, {float(at_m[0] * u), float(at_m[2] * u), float(at_m[1] * u)});
}

void own_shots_barrels(OwnShots& o, const double (*tips_m)[3]) {
  o.pair = tips_m != nullptr && o.has_muzzle;
  if (!o.pair) return;
  const double u = 1 / ge::brush::kUnitM;
  for (int b = 0; b < 2; ++b)
    o.tips[b] = {float(tips_m[b][0] * u), float(tips_m[b][2] * u), float(tips_m[b][1] * u)};
}

void own_shots_muzzle(OwnShots& o, bool drawn, const Vec3f& muzzle) {
  o.has_muzzle = drawn;
  o.muzzle = muzzle;
  o.pair = false;
}

float own_shot_share(float d) {
  if (!(d > 0)) return 1.0f;
  if (d >= kOwnShotFadeU) return 0.0f;
  const float x = d / kOwnShotFadeU;
  return 1.0f - x * x * (3.0f - 2.0f * x);
}

Vec3f own_shot_at(OwnShots& o, int32_t key, const Vec3f& at, const float* yaw) {
  if (!o.on) return at;
  OwnShots::Shot* s = find(o.shots, key);
  if (s != nullptr && !s->seen && ge::shooter::length(at - s->last) > kOwnShotJumpU) {
    // The number taken by another missile: that one is new.
    std::erase_if(o.shots, [key](const OwnShots::Shot& x) { return x.key == key; });
    s = nullptr;
  }
  if (s == nullptr) {
    OwnShots::Shot fresh;
    fresh.key = key;
    const Vec3f from_eye = at - o.eye;
    const float d = ge::shooter::length(from_eye);
    fresh.own = d <= kOwnShotNearU && ge::shooter::dot(from_eye, o.forward) >= -kOwnShotBehindU &&
                to_muzzle(o, tip_of(o, at, yaw), at, fresh.shift);
    fresh.first = at;
    fresh.start = d;
    o.shots.push_back(fresh);
    s = &o.shots.back();
  }
  s->seen = true;
  s->last = at;
  if (!s->own) return at;
  const float share = own_shot_share(s->start + ge::shooter::length(at - s->first));
  return ge::shooter::mad(at, share, s->shift);
}

Vec3f own_line_shift(OwnShots& o, int32_t key, const Vec3f& from) {
  if (!o.on) return {0, 0, 0};
  OwnShots::Shot* s = find(o.lines, key);
  if (s == nullptr) {
    OwnShots::Shot fresh;
    fresh.key = key;
    fresh.own = to_muzzle(o, o.muzzle, from, fresh.shift);
    if (!fresh.own) fresh.shift = {0, 0, 0};
    o.lines.push_back(fresh);
    s = &o.lines.back();
  }
  s->seen = true;
  return s->shift;
}

Vec3f own_held_root(const OwnShots& o, const Vec3f& root) {
  if (!o.on) return root;
  Vec3f shift;
  if (!to_muzzle(o, o.muzzle, root, shift)) return root;
  return o.to_muzzle ? o.muzzle : root + shift;
}

void own_shots_end(OwnShots& o) {
  o.since = std::min(o.since + 1, kOwnShotTurnFrames);
  for (std::vector<OwnShots::Shot>* list : {&o.shots, &o.lines}) {
    std::erase_if(*list, [](const OwnShots::Shot& s) { return !s.seen; });
    for (OwnShots::Shot& s : *list) s.seen = false;
  }
}

}  // namespace shooters_edge::client
