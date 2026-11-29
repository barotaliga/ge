// A SHOT'S PLACE IN THE WORLD AROUND IT (client/world_fx.hpp): a round of the viewer's through a
// dead body stops in it (`corpse_struck`: the body bleeds there); the floor what a wall's hit
// knocks loose comes down on (`wall_floor_under`: the lowest floor out along the face's normal, not
// the ledge under the hole), and a round of the viewer's that went into a liquid on its way
// (`shot_into_liquid`: the surface found along its line, the splash's drops thrown there and the
// liquid handed to the world's liquids to ring or crater, world_extras.hpp's `shot_extras`).
//
// ge:summary A shot's floor below a wall hit, and its splash where it went into a liquid
// ge:keywords wall-hit debris-floor ledge splash ripple ring water-hit liquid-hit shot_into_liquid
// ge:keywords wall_floor_under into_liquid splash_spray corpse_struck corpse dead-body
// ge:skill render shooter water
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#include <algorithm>
#include <cmath>

#include "brush/survey.hpp"
#include "core/prng.hpp"
#include "render/water_stream.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "water/float.hpp"

namespace shooters_edge::client {

namespace {

constexpr float kFloorReachU = 1024;  // a floor deeper than this under the line is none
constexpr float kDebrisOutU[] = {2, 16, 32, 56};

// Where the line from `from` to `to` (map units) first goes from the air into a liquid: stepped
// every kLiquidStepU, the step that crosses halved to the surface; false when it never does.
constexpr float kLiquidStepU = 8;
// A round's splash: its drops thrown as a body this wide going in this fast would throw them (a
// column about a metre high), and at most this many splashes a frame (a shotgun's pellets).
constexpr double kShotSplashM = 0.08, kShotSplashSpeed = 5;
// Its drops as water: half as many as the splash would throw, small, see-through and tinted by
// the water, round and soft (part glint) and drawn along their fall, never white flecks.
const ge::render::SprayLook kShotDrops{.share = 0.5,
                                       .size = 0.025,
                                       .opacity = 0.55,
                                       .albedo = 0.75,
                                       .tint = {0.72f, 0.86f, 1.0f},
                                       .glow = 0.5,
                                       .streak = 0.07};
constexpr size_t kLiquidHitsMost = 6;
bool into_liquid(const ge::brush::Map& map, const sh::Vec3f& from, const sh::Vec3f& to,
                 sh::Vec3f& at, ge::brush::Cell& cell) {
  using ge::brush::Cell;
  const auto wet = [&](const sh::Vec3f& q, Cell* c) {
    const float pt[3] = {q.x, q.y, q.z};
    const Cell k = ge::brush::cell_at(map, pt);
    if (c != nullptr) *c = k;
    return k == Cell::water || k == Cell::slime || k == Cell::lava;
  };
  if (wet(from, nullptr)) return false;  // fired from in it: no surface crossed going in
  const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
  const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
  const int n = std::max(1, static_cast<int>(len / kLiquidStepU));
  float before = 0;
  for (int i = 1; i <= n; ++i) {
    const float f = static_cast<float>(i) / static_cast<float>(n);
    if (!wet({from.x + dx * f, from.y + dy * f, from.z + dz * f}, &cell)) {
      before = f;
      continue;
    }
    float lo = before, hi = f;
    for (int k = 0; k < 10; ++k) {
      const float m = 0.5f * (lo + hi);
      (wet({from.x + dx * m, from.y + dy * m, from.z + dz * m}, nullptr) ? hi : lo) = m;
    }
    at = {from.x + dx * hi, from.y + dy * hi, from.z + dz * hi};
    return true;
  }
  return false;
}

}  // namespace

// The floor what a wall's hit knocks loose comes down on: debris flies out from the face, so the
// floor is looked for straight down at points out along the face's normal `out` (map units) as far
// as it flies, and the LOWEST one met is taken. The floor right under the hole is a ledge as often
// as not (a button, a sill): the debris flew past it, and the depth the last frame drew catches
// what does land on it.
double wall_floor_under(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& out,
                        const sh::Vec3f& shooter) {
  double lowest = map_floor_under(m, at, shooter);
  if (m.bsp.world.models.empty()) return lowest;
  const sh::Hull& hull = m.bsp.world.models[0].hulls[0];
  const float ol = std::sqrt(out.x * out.x + out.y * out.y + out.z * out.z);
  if (ol < 1e-3f) return lowest;
  const sh::Vec3f n = {out.x / ol, out.y / ol, out.z / ol};
  if (n.z > 0.7f || n.z < -0.7f) return lowest;  // a floor's or a ceiling's hit: under it is it
  const sh::Vec3f from = {at.x + n.x, at.y + n.y, at.z + n.z};
  for (const float d : kDebrisOutU) {
    // Out from the face as far as the open air goes, then down.
    const sh::HullTrace o =
        sh::trace_hull(hull, from, {from.x + n.x * d, from.y + n.y * d, from.z + n.z * d});
    if (o.startsolid) break;
    const sh::HullTrace tr =
        sh::trace_hull(hull, o.endpos, {o.endpos.x, o.endpos.y, o.endpos.z - kFloorReachU});
    if (!tr.startsolid && tr.fraction < 1) lowest = std::min(lowest, engine_point(tr.endpos).y);
    if (o.fraction < 1) break;  // met another wall: no further out
  }
  return lowest;
}

void blast_scorch(FxState& s, const double on[3], const double normal[3], const double centre[3],
                  const ge::render::Scorch& sc, double t) {
  ge::detail::DecalAt d;
  d.at = {on[0], on[1], on[2]};
  d.normal = {normal[0], normal[1], normal[2]};
  d.size_m = sc.size_m;
  d.spin_rad = sc.spin_rad;
  d.now_s = t;
  d.variant = sc.variant;
  d.kind = ge::detail::DecalKind::scorch;
  d.blast = true;
  d.centre = {centre[0], centre[1], centre[2]};
  press_mark(s, d);
}

bool corpse_struck(const FxScene& l, FxState& s, const sh::Vec3f& eye_map, const Effect& e,
                   double t, Effect& blood) {
  if (e.kind != EffectKind::impact && e.kind != EffectKind::spike) return false;
  sh::Vec3f in_body;
  if (!own_aim_at(l, eye_map, e.at) || !corpse_crossed(s, l, eye_map, e.at, t, in_body))
    return false;
  blood = e;
  blood.kind = EffectKind::blood;
  blood.code = 0;
  blood.at = in_body;
  return true;
}

void shot_into_liquid(FxState& s, const ge::brush::Map& map, const sh::Vec3f& eye_map,
                      const sh::Vec3f& at, FxFrame& out) {
  sh::Vec3f in_at;
  ge::brush::Cell cell = ge::brush::Cell::empty;
  if (!into_liquid(map, eye_map, at, in_at, cell)) return;
  const ge::camera::Vec3 w = engine_point(in_at);
  LiquidHit hit;
  hit.at[0] = w.x, hit.at[1] = w.y, hit.at[2] = w.z;
  hit.lava = cell == ge::brush::Cell::lava;
  hit.slime = cell == ge::brush::Cell::slime;
  if (out.liquid_hits.size() < kLiquidHitsMost) out.liquid_hits.push_back(hit);
  if (hit.lava || hit.slime) return;  // their drops are the world's liquids' (shot_extras)
  const ge::water::Splash sp{
      .x = w.x, .y = w.y, .z = w.z, .speed = kShotSplashSpeed, .size = kShotSplashM};
  ge::core::Rng rng = ge::core::make_rng(s.seed++);
  ge::render::splash_spray(sp, rng, out.births, kShotDrops);
}

}  // namespace shooters_edge::client
