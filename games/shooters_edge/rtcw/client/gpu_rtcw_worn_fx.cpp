// Quake's and Quake II's own effects for their weapons in this game (gpu_rtcw_worn_fx.hpp).
//
// ge:summary Each worn weapon's end thrown: specks, the explosion's sprite, model effects, the rail
// ge:keywords rtcw classic-remix worn-fx specks model-fx rail trail
// ge:skill render classic
// ge:test tests/rtcw_worn_fx_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_worn_fx.hpp"

#include <memory>

#include "brush/trace.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/rtcw/client/rtcw_worn_fx.hpp"

namespace shooters_edge::client {

namespace {

namespace fx = shooters_edge::effects;
namespace sh = ge::shooter;
using Left = RtcwWornLeft;

constexpr float kRailReach = 8192;

// Where a rail aimed along `e.way` from the eye `e.end` ends on the map.
sh::Vec3f rail_end(const FxScene& l, FxState& s, const Effect& e, const sh::Vec3f& eye) {
  const sh::Vec3f far = eye + e.way * kRailReach;
  if (l.map == nullptr) return far;
  constexpr uint32_t kSolid = 1;
  const float point[3] = {}, from[3] = {eye.x, eye.y, eye.z}, to[3] = {far.x, far.y, far.z};
  if (s.limb_map != &l.map->bsp.map || s.limb_brushes == nullptr) {
    s.limb_brushes = std::make_shared<ge::brush::BrushTracer>(l.map->bsp.map);
    s.limb_map = &l.map->bsp.map;
  }
  const ge::brush::Trace met = s.limb_brushes->trace(from, to, point, point, kSolid);
  return {met.end[0], met.end[1], met.end[2]};
}

// `h` as Quake II's own effects would be told of it.
bool as_quake2(const FxHit& h, FxStage stage, const Effect& e, FxState& s, double t, FxFrame& out) {
  const FxHit same{h.l, e, h.p, h.eye_map, h.map, h.face, h.face_ctx, h.on_face};
  return fx_of("q2").effect(stage, same, s, t, out);
}

struct Throw {
  const FxHit& h;
  FxState& s;
  double t;
  FxFrame& out;

  void specks2(int count, int colour) const {
    const double off[3] = {h.e.way.x, h.e.way.y, h.e.way.z};
    fx::q2_specks(h.p, off, count, colour, 32, true, s.seed++, second_shades(s), &out.births);
  }

  void round(int specks) const {
    if (!s.on.hits) fx::impact(h.p, specks, s.seed++, first_shades(s), &out.births);
  }

  void round2(int code, int specks) const {
    if (s.on.hits) return;
    specks2(specks, 0);
    fx_of("q2").model_fx(s, code, h.e.at, h.e.way, t);
  }

  void bolt2() const {
    Effect e = h.e;
    e.name = "te_blaster";
    if (s.on.hits) {
      as_quake2(h, FxStage::named, e, s, t, out);
      return;
    }
    const double off[3] = {e.way.x, e.way.y, e.way.z};
    fx::q2_blaster_specks(h.p, off, s.seed++, second_shades(s), &out.births);
    fx_of("q2").model_fx(s, 2, e.at, e.way, t);
  }

  void blast() const {
    if (s.on.explosions) return;
    fx::explosion(h.p, s.seed++, first_shades(s), &out.births);
    s.lit.push_back({engine_point(h.e.at), t, h.e.at, false});
  }

  void blast2(int code) const {
    if (!s.on.explosions) fx_of("q2").classic_blast(s, code, h.e.at, h.p, false, t, out);
  }

  void rail2() const {
    Effect e = h.e;
    e.kind = EffectKind::named_trail;
    e.name = "te_railtrail";
    e.end = rail_end(h.l, s, h.e, h.e.count == 0 ? h.eye_map : h.e.end);
    as_quake2(h, FxStage::trail, e, s, t, out);
  }

  void trail(Left what) const {
    if (s.on.trails) return;
    const ge::camera::Vec3 end = engine_point(h.e.end);
    const double from[3] = {end.x, end.y, end.z};
    int fine = h.e.count;
    switch (what) {
      case Left::kFireTrail:
        return fx::rocket_trail(from, h.p, s.seed++, first_shades(s), &out.births);
      case Left::kSmokeTrail:
        return fx::grenade_trail(from, h.p, s.seed++, first_shades(s), &out.births);
      case Left::kBoltTrail2:
        return fx::q2_bolt_trail(from, h.p, s.seed++, second_shades(s), &out.births);
      default:
        break;
    }
    fx::q2_trail(from, h.p, fx::Q2Trail::smoke, fine, s.seed++, second_shades(s), &out.births);
    if (what == Left::kRocketTrail2)
      fx::q2_rocket_fire(from, h.p, s.seed++, second_shades(s), &out.births);
  }
};

}  // namespace

bool rtcw_worn_effect(const FxHit& h, FxState& s, double t, FxFrame& out) {
  if (h.e.name != kRtcwWornFx) return false;
  constexpr int kPuff = 20, kNailPuff = 10, kPuff2 = 40, kPelletPuff2 = 20, kBloodPuff2 = 60;
  constexpr int kBloodColour2 = 0xe8;
  const Throw at{h, s, t, out};
  switch (const Left what = static_cast<Left>(h.e.code)) {
    case Left::kNone:
      break;
    case Left::kPellet:
    case Left::kGreatNail:
      at.round(kPuff);
      break;
    case Left::kNail:
      at.round(kNailPuff);
      break;
    case Left::kBlood:
      if (!s.on.blood) fx::blood(h.p, kPuff, false, s.seed++, first_shades(s), &out.births);
      break;
    case Left::kBlast:
      at.blast();
      break;
    case Left::kPellet2:
      at.round2(4, kPelletPuff2);
      break;
    case Left::kBullet2:
      at.round2(0, kPuff2);
      break;
    case Left::kBolt2:
      at.bolt2();
      break;
    case Left::kBlood2:
      if (!s.on.blood) at.specks2(kBloodPuff2, kBloodColour2);
      break;
    case Left::kRocketBlast2:
      at.blast2(7);
      break;
    case Left::kGrenadeBlast2:
      at.blast2(8);
      break;
    case Left::kGreatBlast2:
      at.blast2(20), at.blast2(21);
      break;
    case Left::kRail2:
      at.rail2();
      break;
    default:
      at.trail(what);
  }
  return true;
}

}  // namespace shooters_edge::client
