// The player's own shots drawn from the moved held weapon's muzzle (own_shots.hpp).
//
// ge:summary own_shots: whose missile, its share of the gun's shift, lines' kept shift
// ge:keywords own-shots own_shot_at own_line_shift muzzle-follow r_viewmodel_x
// ge:skill render shooter
// ge:test tests/shooters_edge_own_shots_test.cpp
#include "shooters_edge/client/own_shots.hpp"

#include <algorithm>

namespace shooters_edge::client {

using ge::shooter::Vec3f;

namespace {

OwnShots::Shot* find(std::vector<OwnShots::Shot>& list, int32_t key) {
  for (OwnShots::Shot& s : list)
    if (s.key == key) return &s;
  return nullptr;
}

}  // namespace

void own_shots_begin(OwnShots& o, const Vec3f& shift, const Vec3f& eye, const Vec3f& forward) {
  o.on = !(shift == Vec3f{0, 0, 0});
  o.shift = shift;
  o.eye = eye;
  o.forward = forward;
  if (!o.on) {
    o.shots.clear();
    o.lines.clear();
  }
}

float own_shot_share(float d) {
  if (!(d > 0)) return 1.0f;
  if (d >= kOwnShotFadeU) return 0.0f;
  const float x = d / kOwnShotFadeU;
  return 1.0f - x * x * (3.0f - 2.0f * x);
}

Vec3f own_shot_at(OwnShots& o, int32_t key, const Vec3f& at) {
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
    fresh.own = d <= kOwnShotNearU && ge::shooter::dot(from_eye, o.forward) >= -kOwnShotBehindU;
    fresh.first = at;
    fresh.start = d;
    fresh.shift = o.shift;
    o.shots.push_back(fresh);
    s = &o.shots.back();
  }
  s->seen = true;
  s->last = at;
  if (!s->own) return at;
  const float share = own_shot_share(s->start + ge::shooter::length(at - s->first));
  return ge::shooter::mad(at, share, s->shift);
}

Vec3f own_line_shift(OwnShots& o, int32_t key) {
  if (!o.on) return {0, 0, 0};
  OwnShots::Shot* s = find(o.lines, key);
  if (s == nullptr) {
    OwnShots::Shot fresh;
    fresh.key = key;
    fresh.own = true;
    fresh.shift = o.shift;
    o.lines.push_back(fresh);
    s = &o.lines.back();
  }
  s->seen = true;
  return s->shift;
}

void own_shots_end(OwnShots& o) {
  for (std::vector<OwnShots::Shot>* list : {&o.shots, &o.lines}) {
    std::erase_if(*list, [](const OwnShots::Shot& s) { return !s.seen; });
    for (OwnShots::Shot& s : *list) s.seen = false;
  }
}

}  // namespace shooters_edge::client
