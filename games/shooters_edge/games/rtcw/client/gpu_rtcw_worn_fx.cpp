// Quake's and Quake II's own effects for their weapons in this game (gpu_rtcw_worn_fx.hpp).
//
// ge:summary Each worn weapon's end thrown: specks, the explosion's sprite, model effects, the rail
// ge:keywords rtcw classic-remix worn-fx specks model-fx rail trail
// ge:skill render classic
// ge:test tests/rtcw_worn_fx_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_fx.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string_view>
#include <vector>

#include "bsp/trace.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/effects/shells.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_fx.hpp"

namespace shooters_edge::client {

namespace {

namespace fx = shooters_edge::effects;
namespace sh = ge::shooter;
using Left = RtcwWornLeft;

constexpr float kRailReach = 8192;

// What a line from `eye` as far as `way` meets on the map.
ge::bsp::Trace met_on_map(const FxScene& l, FxState& s, const sh::Vec3f& eye,
                          const sh::Vec3f& way) {
  const sh::Vec3f far = eye + way;
  ge::bsp::Trace met;
  met.fraction = 1;
  met.end[0] = far.x, met.end[1] = far.y, met.end[2] = far.z;
  if (l.map == nullptr) return met;
  constexpr uint32_t kSolid = 1;
  const float point[3] = {}, from[3] = {eye.x, eye.y, eye.z}, to[3] = {far.x, far.y, far.z};
  if (s.limb_map != &l.map->bsp.map || s.limb_brushes == nullptr) {
    s.limb_brushes = std::make_shared<ge::bsp::BrushTracer>(l.map->bsp.map);
    s.limb_map = &l.map->bsp.map;
  }
  return s.limb_brushes->trace(from, to, point, point, kSolid);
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
    const ge::bsp::Trace met =
        met_on_map(h.l, s, h.e.count == 0 ? h.eye_map : h.e.end, h.e.way * kRailReach);
    e.end = {met.end[0], met.end[1], met.end[2]};
    as_quake2(h, FxStage::trail, e, s, t, out);
  }

  // Quake III Arena's rail in the modern look; its own drawer draws the classic one.
  void rail3() const {
    if (!s.on.beams) return;
    Effect e = h.e;
    e.kind = EffectKind::named_trail;
    e.name = "q3_railtrail";
    const ge::bsp::Trace met =
        met_on_map(h.l, s, h.e.count == 0 ? h.eye_map : h.e.end, h.e.way * kRailReach);
    e.end = {met.end[0], met.end[1], met.end[2]};
    const FxModule& game = fx_of("q3");
    if (game.named_trail == nullptr) return;
    double from[3], to[3];
    const auto put = [](const ge::camera::Vec3& v, double(&into)[3]) {
      into[0] = v.x, into[1] = v.y, into[2] = v.z;
    };
    put(engine_point(e.at), from), put(engine_point(e.end), to);
    game.named_trail(h.l, s, e, from, to, t, out);
  }

  // Lightning held on the shared list, as Quake's own is; the classic look's is laid of its model
  // (rtcw_worn_lines.hpp).
  void arc(bool pronged) const {
    constexpr double kSparksEvery = 0.1;  // as often as Quake's server strikes
    if (!s.on.beams) return;
    const bool own = h.e.count == 0;
    sh::Vec3f eye = h.e.end, way = h.e.way;
    if (own) {
      const ge::camera::Vec3 f = ge::camera::look_forward(h.l.pose.yaw, h.l.pose.pitch);
      eye = h.eye_map;
      way = sh::Vec3f{float(f.x), float(f.z), float(f.y)} * sh::length(way);
    }
    const ge::bsp::Trace met = met_on_map(h.l, s, eye, way);
    const sh::Vec3f root = own && s.own_shots.has_muzzle ? s.own_shots.muzzle : h.e.at;
    const sh::Vec3f end{met.end[0], met.end[1], met.end[2]};
    const sh::Vec3f off = met.fraction < 1
                              ? sh::Vec3f{met.plane.n[0], met.plane.n[1], met.plane.n[2]}
                              : way * (-1 / std::max(sh::length(way), 1.0f));
    auto held = std::ranges::find_if(
        s.beams, [this](const HeldBeam& b) { return b.entity == h.e.entity && b.shot.end_s < 0; });
    const bool fresh = held == s.beams.end();
    if (fresh) {
      HeldBeam& b = s.beams.emplace_back();
      b.entity = h.e.entity;
      b.shot.born_s = t;
      b.shot.seed = s.seed++;
      held = s.beams.end() - 1;
    }
    const auto put = [](const ge::camera::Vec3& v, double(&to)[3]) {
      to[0] = v.x, to[1] = v.y, to[2] = v.z;
    };
    put(engine_point(root), held->shot.from);
    put(engine_point(end), held->shot.to);
    held->shot.normal[0] = off.x, held->shot.normal[1] = off.z, held->shot.normal[2] = off.y;
    held->map_from = held->server_from = root;
    held->map_to = held->server_to = end;
    held->grapple = true;  // it is aimed here already: never turned again
    if (fresh || std::floor(t / kSparksEvery) != std::floor(held->seen / kSparksEvery))
      fx::bolt_hit(held->shot.to, held->shot.normal, s.seed++, &out.births);
    held->seen = t;
    if (own && pronged) across(*held);
  }

  // The crackle between the two prongs of the viewer's own, either side of its muzzle.
  void across(const HeldBeam& bolt) const {
    constexpr double kProng = 5.5 * ge::bsp::kUnitM;
    HeldBeam& arc = out.beams.emplace_back(bolt);
    arc.across = true;
    arc.shot.seed ^= 0x5bd1e995u;
    arc.shot.lands = false;
    const ge::camera::Vec3 f = ge::camera::look_forward(h.l.pose.yaw, 0);
    const double right[3] = {f.z, 0, -f.x};
    for (int k = 0; k < 3; ++k) {
      arc.shot.to[k] = bolt.shot.from[k] + kProng * right[k];
      arc.shot.from[k] = bolt.shot.from[k] - kProng * right[k];
      arc.shot.normal[k] = 0;
    }
    arc.shot.normal[1] = 1;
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
    case Left::kArc:
    case Left::kArc3:
      at.arc(what == Left::kArc);
      break;
    case Left::kRail3:
      at.rail3();
      break;
    default:
      at.trail(what);
  }
  return true;
}

LentFire rtcw_worn_lent_fire(const RtcwWornLook& look) {
  for (const FxModule* game : fx_modules())
    if (game->lent_fire != nullptr && std::string_view(game->id) != "rtcw")
      if (const LentFire fire = game->lent_fire(look.held); !fire.fire.empty()) return fire;
  return {{}, held_ejection(look.view)};
}

const Ejection* rtcw_any_flash_case(int flash, bool monster) {
  if (flash < kRtcwWornCases) return rtcw_flash_case(flash, monster);
  static const std::vector<const Ejection*> kCases = [] {
    std::vector<const Ejection*> all;
    for (const std::string_view id : rtcw_worn_games())
      for (const RtcwWornLook& look : rtcw_worn_looks(id))
        all.push_back(rtcw_worn_lent_fire(look).cases);
    return all;
  }();
  const auto n = static_cast<size_t>(flash - kRtcwWornCases);
  return n < kCases.size() ? kCases[n] : nullptr;
}

}  // namespace shooters_edge::client
