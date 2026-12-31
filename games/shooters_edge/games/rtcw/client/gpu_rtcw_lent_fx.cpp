// The rules' word of a shot turned into this game's effects (gpu_rtcw_lent_fx.hpp).
//
// ge:summary Lent hits, flights and bolts sorted into this game's own hit, trail and bolt steps
// ge:keywords rtcw classic-remix lent-hit missile-model blast tesla muzzle
// ge:skill render classic
// ge:test tests/rtcw_tracer_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lent_fx.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>

#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_tracer.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;
using V3 = std::array<float, 3>;

// Numbers no entity of the rules has: who fires the viewer's gun, and the first of those whose
// guns are not known, one a hit, and of those a bolt struck.
constexpr int32_t kViewer = 1 << 20, kStrangers = kViewer + 1, kStruck = 1 << 21;
constexpr int32_t kTellers = 256;  // a hit's teller comes round again after so many

V3 of(const ge::shooter::Vec3f& v) { return {v.x, v.y, v.z}; }

RtcwTrailKind trail_of(std::string_view model) {
  if (model.find("ammo/rocket/") != std::string_view::npos) return RtcwTrailKind::kSmoke;
  if (model.find("ammo/grenade") != std::string_view::npos) return RtcwTrailKind::kRibbon;
  return RtcwTrailKind::kNone;
}

// The way from `from` to `to`, in degrees.
V3 turned_to(const V3& from, const V3& to) {
  constexpr float kDegrees = 180 / 3.14159265F;
  const float x = to[0] - from[0], y = to[1] - from[1], z = to[2] - from[2];
  return {-std::atan2(z, std::hypot(x, y)) * kDegrees, std::atan2(y, x) * kDegrees, 0};
}

}  // namespace

RtcwHitKind rtcw_lent_kind(const LentHit& hit, bool rocket_model, int32_t held) {
  const int32_t weapon = hit.weapon != 0 ? hit.weapon : hit.own ? held : 0;
  if (hit.kind == LentHit::Kind::blast) {
    const bool rocket = hit.weapon != 0 ? hit.weapon == gc::kRtcwWeaponPanzerfaust : rocket_model;
    return rocket ? RtcwHitKind::kRocket : RtcwHitKind::kGrenade;
  }
  if (hit.kind == LentHit::Kind::blood) return RtcwHitKind::kInBody;
  return weapon == gc::kRtcwWeaponKnife ? RtcwHitKind::kBlade : RtcwHitKind::kRound;
}

void RtcwLentFx::read(const ThingsRead& r) {
  trails_.clear();
  for (const std::string& name : r.models) trails_.push_back(trail_of(name));
  hits_.read(r);
  air_.read(r, gc::RtcwRelease::kSingle);
}

ba::MeshRoom RtcwLentFx::room() {
  const ba::MeshRoom hits = RtcwHitsDrawn::room(), air = RtcwAirDrawn::room();
  return {.meshes = hits.meshes + air.meshes,
          .vertices = hits.vertices + air.vertices,
          .indices = hits.indices + air.indices,
          .lights = ba::kMostMovingLights};
}

bool RtcwLentFx::flies(int modelindex) const {
  const auto n = static_cast<size_t>(modelindex);
  return modelindex > 0 && n < trails_.size() && trails_[n] != RtcwTrailKind::kNone;
}

void RtcwLentFx::add_light(const RtcwTrailLight& light) {
  if (lights_.size() >= ba::kMostMovingLights) return;
  ba::MovingLight& l = lights_.emplace_back();
  std::copy_n(light.at, 3, l.origin);
  std::copy_n(light.colour, 3, l.colour);
  l.radius = light.reach;
  l.times = light.times;
}

std::optional<RtcwSceneHit> RtcwLentFx::told_of(const LentHit& hit, const Hand& hand) {
  using Kind = LentHit::Kind;
  const V3 at = of(hit.at), way = of(hit.normal);
  const bool wall = way != V3{};
  RtcwSceneHit out;
  out.entity = turn_ % kTellers, out.turn = turn_;
  std::ranges::copy(at, std::begin(out.at));
  std::ranges::copy(way, std::begin(out.way));
  if (hit.kind == Kind::blast) {
    const bool rocket = static_cast<size_t>(hit.model) < trails_.size() &&
                        trails_[static_cast<size_t>(hit.model)] == RtcwTrailKind::kSmoke;
    out.kind = rtcw_lent_kind(hit, rocket, hand.weapon);
    if (!wall) out.way[2] = 1;
    return out;
  }
  const bool blood = hit.kind == Kind::blood;
  if (!blood && (!wall || hit.entity != 0)) return std::nullopt;
  out.kind = rtcw_lent_kind(hit, false, hand.weapon);
  if (blood) out.body = static_cast<int32_t>(told_.size());  // its own row there
  out.shooter = kViewer;
  if (hit.own) return out;
  constexpr float kOff = 64;
  RtcwMuzzle& from = muzzles_.emplace_back();
  from.entity = out.shooter = kStrangers + turn_ % kTellers;
  for (size_t i = 0; i < 3; ++i) from.at[i] = at[i] + way[i] * kOff;
  if (!wall) std::ranges::copy(hand.mouth, std::begin(from.at));  // it bleeds towards the viewer
  return out;
}

void RtcwLentFx::take_bolt(const LentHit& bolt, const Hand& hand) {
  const bool own = bolt.own;
  const V3 body = of(bolt.at), end = of(bolt.end);
  RtcwBoltSource& s = air_.sources.emplace_back(
      RtcwBoltSource{.entity = own ? kViewer : bolt.entity, .at = own ? hand.mouth : body});
  s.body = body;
  s.angles = turned_to(body, end);
  if (const auto on = on_bodies_.find(bolt.entity); on != on_bodies_.end() && on->second)
    struck_.push_back({.entity = kStruck + bolt.entity, .team = 1, .at = end});
}

void RtcwLentFx::take_hits(const FxFrame& fx, const Hand& hand) {
  const auto told_bolt = [&fx](int32_t holder) {
    return std::ranges::any_of(fx.lent_hits, [holder](const LentHit& h) {
      return h.kind == LentHit::Kind::bolt && h.entity == holder;
    });
  };
  // A bolt's beat on a wall comes before the bolt itself: whether there was a wall at its end.
  for (const LentHit& hit : fx.lent_hits)
    if (hit.kind == LentHit::Kind::wall && hit.entity != 0)
      on_bodies_[hit.entity] = of(hit.normal) == V3{};
  for (const LentHit& hit : fx.lent_hits) {
    if (hit.kind == LentHit::Kind::bolt) {
      take_bolt(hit, hand);
      continue;
    }
    // On a slow frame the viewer's bolt has only its beat on the wall to show for it.
    if (hit.own && hit.entity != 0 && !told_bolt(hit.entity)) {
      LentHit bolt = hit;
      bolt.at = {hand.mouth[0], hand.mouth[1], hand.mouth[2]};
      bolt.end = hit.at;
      take_bolt(bolt, hand);
    }
    ++turn_;
    if (const auto out = told_of(hit, hand)) told_.push_back(*out);
  }
}

void RtcwLentFx::take_flights(const FxFrame& fx, bool smoke, int32_t now_ms) {
  for (const Placed& p : fx.models) {
    if (!flies(p.modelindex)) continue;
    const V3 at = of(p.origin);
    Flown& was = flown_.try_emplace(p.entity, Flown{at, now_ms}).first->second;
    const int32_t since = now_ms - was.seen_ms;
    if (since < 0) was = {at, now_ms};
    RtcwSceneFlight f;
    f.entity = p.entity;
    f.trail = trails_[static_cast<size_t>(p.modelindex)];
    std::ranges::copy(at, std::begin(f.origin));
    f.path.kind = ge::gen3::PathKind::linear;
    f.path.time = was.seen_ms;
    f.path.base = {was.at[0], was.at[1], was.at[2]};
    if (since > 0) {
      const float rate = 1000.0F / static_cast<float>(since);
      was.moves = at != was.at;
      for (size_t i = 0; was.moves && i < 3; ++i) was.speed[i] = (at[i] - was.at[i]) * rate;
      if (was.moves) f.path.delta = {was.speed[0], was.speed[1], was.speed[2]};
    }
    if (f.trail == RtcwTrailKind::kSmoke) f.light[0] = 0.75F, f.light[1] = 0.3F, f.reach = 200;
    if (smoke) flights_.push_back(f);
    was.at = at, was.seen_ms = now_ms;
  }
  std::erase_if(flown_, [now_ms](const auto& kept) { return kept.second.seen_ms != now_ms; });
}

ge::gen3::FigureAxes RtcwLentFx::lies(const Placed& missile, int32_t now_ms) const {
  const auto flown = flown_.find(missile.entity);
  if (flown == flown_.end() || flown->second.speed == V3{}) {
    // Not seen to move yet: as the rules turned it, whose missiles look up by a positive pitch.
    const float turned[3] = {-missile.angles.x, missile.angles.y, missile.angles.z};
    return ge::gen3::figure_axes(turned);
  }
  const Flown& f = flown->second;
  const float speed[3] = {f.speed[0], f.speed[1], f.speed[2]};
  return rtcw_flying_axes(speed, f.moves ? static_cast<float>(now_ms / 4 % 360) : 0);
}

void RtcwLentFx::step(const ThingsFrame& f, const Hand& hand, const RtcwGlowEye& eye,
                      int32_t now_ms) {
  if (map_ != f.map) {
    map_ = f.map;
    const bool solids = !map_->brushes.empty();
    brushes_ = solids ? std::make_unique<ge::bsp::BrushTracer>(*map_) : nullptr;
    flown_.clear();
    on_bodies_.clear();
  }
  const RtcwTracer tracer(*map_, brushes_.get());
  const bool classic = f.classic || f.picture == nullptr || f.picture->classic;
  effects_ = rtcw_effects();
  effects_.shared = rtcw_shared_fx(f.picture, classic, true);
  hits_.set(effects_);
  flights_.clear();
  told_.clear();
  struck_.clear();
  lights_.clear();
  muzzles_.assign(1, RtcwMuzzle{.entity = kViewer});
  std::ranges::copy(hand.mouth, std::begin(muzzles_[0].at));
  air_.begin();
  take_hits(*f.fx, hand);
  take_flights(*f.fx, !effects_.shared.trails, now_ms);

  RtcwScene scene;
  scene.time_ms = now_ms;
  const auto wet = [&tracer](const float(&at)[3]) {
    return (tracer.contents(at) & gc::kRtcwMaskWater) != 0;
  };
  step_rtcw_trails(air_.trails, flights_, now_ms, dice_, wet);
  // All that is known of a body is where it was struck and from where: it stands behind that.
  const auto body = [this](int32_t row, RtcwHitBody* out) {
    if (row < 0 || static_cast<size_t>(row) >= told_.size()) return false;
    const RtcwSceneHit& hit = told_[static_cast<size_t>(row)];
    const auto from = std::ranges::find(muzzles_, hit.shooter, &RtcwMuzzle::entity);
    if (from == muzzles_.end()) return false;
    constexpr float kDeep = 10, kLow = 8, kHigh = 24;
    const float x = hit.at[0] - from->at[0], y = hit.at[1] - from->at[1];
    const float far = std::max(1.0F, std::hypot(x, y));
    const V3 middle{hit.at[0] + x / far * kDeep, hit.at[1] + y / far * kDeep, hit.at[2]};
    for (float* part : {out->origin, out->torso, out->head, out->mouth})
      std::ranges::copy(middle, part);
    out->torso[2] -= kLow;
    out->head[2] += kHigh, out->mouth[2] += kHigh;
    return true;
  };
  hits_.step(scene, told_, *map_, tracer, muzzles_, body, air_.trails, dice_, eye);
  air_.step(scene, tracer, struck_, eye, classic, dice_);
  for (const RtcwTrailLight& l : air_.trails.lights) add_light(l);
  for (const RtcwTrailLight& l : air_.lights()) add_light(l);
  for (const RtcwBolts::Scorch& s : air_.scorches()) {
    RtcwMarkAsked mark{.kind = RtcwMarkKind::kShock, .half = 4};
    std::ranges::copy(s.at, std::begin(mark.at));
    std::ranges::copy(s.way, std::begin(mark.way));
    mark.turn = static_cast<float>(ge::core::range(dice_, 0, 360));
    hits_.press(mark, *map_, now_ms);
  }
}

void RtcwLentFx::add_marks(ge::gen3::MeshList& list, int32_t now_ms) const {
  hits_.add_marks(list, now_ms);
}

void RtcwLentFx::add(ge::gen3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms) {
  air_.add(list, eye, now_ms, effects_);
  hits_.add_flying(list, eye, now_ms);
}

}  // namespace shooters_edge::client
