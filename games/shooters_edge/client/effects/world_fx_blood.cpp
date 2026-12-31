// THE BLOOD IN THE MODERN LOOK (r_blood, client/effects/world_fx.hpp § The blood): a body struck
// sprays blood shaped by what struck it (app/weapon_fx.hpp's `blood_spray`) and paints the walls
// and the floor near it (engine/detail's blood decals, pressed on the marks' faces, drying and
// fading).
//
// The hit's message carries only its place and its count, so the blow is worked out from what the
// effects see: the arc gun's blood is its own message; a nail that flew within reach of the wound
// a frame ago drove it (along that nail's flight); else the player whose aim runs through the
// wound fired it (the viewer's own eye and aim first, then each other player's facing): a blade's
// cut when he stands within arm's reach, a pellet's otherwise; nobody: a pellet's, from the eye. A
// blast that goes off near another player bleeds him too (Quake sends no blood for it).
// THE VIEWER'S OWN BLOOD stays out of his eyes: while the eye is his own (not a chase view or a
// demo's free one), a blow on his own body and his own wounds throw no spray and no falling drops,
// which would hang before the lens and flicker as he moves (`own_body_hit`); the walls, the floor
// and the pools under him still take his blood.
//
// The blood on the faces stays for r_blood_time and darkens as it dries. What falls under the
// wound GATHERS INTO A POOL on the floor: a drop near a pool still there runs into it and the pool
// is pressed again a little larger in its own slot, spreading on from its edge, so a fight leaves
// one growing pool under the fighters and not a scatter of spots; a wet pool mirrors the room
// (render/marks.hpp's paint, r_blood_reflect). A big splash on a wall DRIPS: a run of blood down
// the wall from it (engine/detail's blood_drip), running for a few seconds.
//
// THE WOUNDS: a blow wounds the body along its line (world_fx.cpp's `wound`): where the line first
// crosses the skin, and for a blow that goes through (a nail; a point-blank load of pellets) where
// it comes out, whose spray and spatter leave from there onto what is behind. Each wound's blood
// soaks the cloth round it and runs down it (world_fx.cpp's `body_blood`); a fresh one lets drops
// fall (`let_drop`) that mark the floor where they land (`land_drops`): a trail behind a wounded
// player, a pool under a still one. A body standing in a wet pool takes blood on its soles and
// leaves kPrints prints a stride apart as it walks on, fainter each step (`tread_blood`).
//
// ge:summary The modern look's blood: a spray by the weapon, splashes, drips, pools, burst bodies
// ge:keywords blood r_blood gore splatter spray decal wound by-weapon blast-blood bleed_fx
// ge:keywords blood_blow splash floor-pool blood-pool gather drip run-down r_blood_time
// ge:keywords exit-wound entry-wound through-and-through back-spatter boot-print bloody-footprints
// ge:keywords own-blood own_body_hit eye_is_own
// ge:keywords tread_blood let_drop land_drops blood-trail gib-blood r_blood_gibs burst
// ge:keywords body-burst ceiling-drip note_gib_piece step_gib_blood
// ge:skill render shooter detail
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#include <algorithm>
#include <cmath>

#include "bsp/light_probe.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "detail/mesh.hpp"
#include "detail/receivers.hpp"
#include "shooters_edge/app/gib_blood.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

namespace {

constexpr float kNailReachU = 48;     // a nail this near the wound a frame ago drove it
constexpr float kAimMissU = 40;       // a hit this far off a player's aim line is not his
constexpr float kOwnSpread = 0.12f;   // and the share of the range a pellet's spread adds to it
constexpr float kBladeReachU = 80;    // a striker this near cut it
constexpr float kBlastBleedU = 160;   // a player this near a blast bleeds
constexpr float kChestU = 8;          // a body's middle over its origin
constexpr double kOwnEyeM = 0.6;      // the camera this near the player's eye: his own eyes
constexpr float kOwnBoxU = 24;        // a blow this near his origin across is on his own body,
constexpr float kOwnBelowU = 32;      // down to his feet
constexpr float kOwnAboveU = 48;      // and up over his head
constexpr double kFloorUp = 0.7;      // a face turned up past this is a floor (pools)
constexpr double kWallUp = 0.35;      // one turned less than this up or down is a wall (drips)
constexpr double kPoolMaxM = 2.0;     // a pool grows no wider, m (its box; the blood ~70 % of it)
constexpr double kPoolGrow = 0.7;     // the share of a drop's area a pool gains from it
constexpr double kPoolEdge = 0.36;    // a pool's edge from its middle, as a share of its box
constexpr double kPoolRunM = 0.1;     // a drop this far off a pool's edge still runs into it, m
constexpr double kDripShare = 0.6;    // a drip's width as a share of the splash it runs from
constexpr double kDripMinM = 0.18;    // a splash smaller than this does not drip
constexpr double kHeldOff = 0.06;     // a stuck piece's middle off the face it sticks to, m
constexpr double kSmearStepM = 0.04;  // a sliding piece's smear, a streak a stretch this long
constexpr double kBackS = 0.35;       // s a fallen piece takes to come back onto the game's place
constexpr double kFallMostS = 1.5;    // and at most this long falling
constexpr double kDropM = 0.05;       // a drop fallen from a wound, its mark across, m
constexpr double kStrideM = 0.75;     // a print every this far a body walks, m
constexpr int kPrints = 6;            // the prints a step in wet blood leaves
constexpr double kPrintM = 0.34;      // a print's box, m
constexpr double kStepPoolM = 0.3;    // a pool smaller than this (a drop's) wets no sole, m
constexpr double kWetGloss = 0.35;    // a pool glossier than this is wet enough to step out of
constexpr double kFeetU = 24;         // a body's feet under its origin, units
constexpr double kGravity = 9.81;

void put(const ge::camera::Vec3& v, double out[3]) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

double len3(const double d[3]) { return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); }

// The way from `a` to `b` (map units) as a unit one in the engine's axes; false when they meet.
bool way_of(const sh::Vec3f& a, const sh::Vec3f& b, double out[3]) {
  const ge::camera::Vec3 d = engine_point({b.x - a.x, b.y - a.y, b.z - a.z});
  out[0] = d.x, out[1] = d.y, out[2] = d.z;
  const double l = len3(out);
  if (l < 1e-9) return false;
  for (int k = 0; k < 3; ++k) out[k] /= l;
  return true;
}

// How far `at` lies off the aim from `eye` along `fwd` (map units, unit), ahead of it; -1 behind.
float off_aim(const sh::Vec3f& eye, const sh::Vec3f& fwd, const sh::Vec3f& at) {
  const sh::Vec3f d = {at.x - eye.x, at.y - eye.y, at.z - eye.z};
  const float along = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
  if (along <= 0) return -1;
  const float x = d.x - fwd.x * along, y = d.y - fwd.y * along, z = d.z - fwd.z * along;
  return std::sqrt(x * x + y * y + z * z);
}

// A facing (pitch down positive, yaw; degrees) as a unit way in map units, z up.
sh::Vec3f facing(float pitch, float yaw) {
  const double p = pitch * ge::core::kPi / 180, y = yaw * ge::core::kPi / 180;
  const double cp = ge::core::libm::cos(p);
  return {static_cast<float>(cp * ge::core::libm::cos(y)),
          static_cast<float>(cp * ge::core::libm::sin(y)),
          static_cast<float>(-ge::core::libm::sin(p))};
}

}  // namespace

bool eye_is_own(const FxScene& l) {
  if (l.own <= 0) return false;
  const PlayerState& me = l.me;
  const ge::camera::Vec3 eye = engine_point(
      {me.origin.x + me.view_ofs.x, me.origin.y + me.view_ofs.y, me.origin.z + me.view_ofs.z});
  const double dx = l.pose.eye.x - eye.x, dy = l.pose.eye.y - eye.y, dz = l.pose.eye.z - eye.z;
  return dx * dx + dy * dy + dz * dz <= kOwnEyeM * kOwnEyeM;
}

namespace {

bool on_own_body(const FxScene& l, const sh::Vec3f& at) {
  const sh::Vec3f& o = l.me.origin;
  return std::abs(at.x - o.x) <= kOwnBoxU && std::abs(at.y - o.y) <= kOwnBoxU &&
         at.z >= o.z - kOwnBelowU && at.z <= o.z + kOwnAboveU;
}

}  // namespace

bool own_body_hit(const FxScene& l, const sh::Vec3f& at) {
  return eye_is_own(l) && on_own_body(l, at);
}

bool own_shot_blood(const FxScene& l, const sh::Vec3f& eye_map, const sh::Vec3f& at) {
  return l.own > 0 && !l.me.dead && !on_own_body(l, at) && own_aim_at(l, eye_map, at);
}

bool own_aim_at(const FxScene& l, const sh::Vec3f& eye_map, const sh::Vec3f& at) {
  if (l.own == 0) return false;
  const float dx = at.x - eye_map.x, dy = at.y - eye_map.y, dz = at.z - eye_map.z;
  // A pellet's spread widens with the range: the aim's miss allowed grows with it.
  const float reach = std::max(kAimMissU, kOwnSpread * std::sqrt(dx * dx + dy * dy + dz * dz));
  const float miss = off_aim(eye_map, facing(l.me.v_angle.x, l.me.v_angle.y), at);
  return miss >= 0 && miss < reach;
}

bool aimed_from(const FxScene& l, const sh::Vec3f& eye_map, const sh::Vec3f& at, float reach,
                sh::Vec3f& from) {
  if (l.own != 0) {
    const float miss = off_aim(eye_map, facing(l.me.v_angle.x, l.me.v_angle.y), at);
    if (miss >= 0 && miss < reach) {
      from = eye_map;
      return true;
    }
  }
  if (!l.placed_of) return false;
  float best = -1;
  for (const Body& body : l.bodies) {
    if (!body.alive || body.entity == l.own) continue;
    const Placed m = l.placed_of(body.entity);
    if (m.entity == 0) continue;
    const sh::Vec3f eye = {body.origin.x, body.origin.y, body.origin.z + 22};
    // A figure's pitch is a third of its aim's, the other way (the classic models').
    const float miss = off_aim(eye, facing(-3 * m.angles.x, m.angles.y), at);
    if (miss < 0 || miss >= reach || (best >= 0 && miss >= best)) continue;
    best = miss;
    from = eye;
  }
  return best >= 0;
}

namespace {

struct BloodBlow {
  fx::BloodBy by = fx::BloodBy::any;
  double dir[3] = {0, 0, 1};
};

// What struck the body at `e.at` and the way it went (see the file's head).
BloodBlow blow_of(const FxScene& l, const FxState& s, const Effect& e, const sh::Vec3f& eye_map) {
  BloodBlow b;
  if (!way_of(eye_map, e.at, b.dir)) b.dir[1] = -1;
  if (l.staged_by != fx::BloodBy::any) {  // a staged fight's (a lab)
    b.by = l.staged_by;
    if (!way_of(l.staged_from, e.at, b.dir)) b.dir[1] = -1;
    return b;
  }
  if (e.code == 13) {
    b.by = fx::BloodBy::arc;
    return b;
  }
  // A program's burst carries its own way.
  if (e.code == -1 && (e.way.x != 0 || e.way.y != 0 || e.way.z != 0)) {
    way_of({0, 0, 0}, e.way, b.dir);
    return b;
  }
  for (const auto& [id, f] : s.flights_was) {
    if (!f.nail) continue;
    const float dx = f.at.x - e.at.x, dy = f.at.y - e.at.y, dz = f.at.z - e.at.z;
    if (dx * dx + dy * dy + dz * dz > kNailReachU * kNailReachU) continue;
    b.by = fx::BloodBy::nail;
    if (!way_of({0, 0, 0}, f.dir, b.dir)) way_of(f.at, e.at, b.dir);
    return b;
  }
  // The striker: the viewer, else the player whose aim runs nearest the wound.
  sh::Vec3f from = eye_map;
  if (!aimed_from(l, eye_map, e.at, kAimMissU, from)) return b;  // nobody's: a pellet's look
  way_of(from, e.at, b.dir);
  const float dx = from.x - e.at.x, dy = from.y - e.at.y, dz = from.z - e.at.z;
  const bool close = dx * dx + dy * dy + dz * dz < kBladeReachU * kBladeReachU;
  b.by = close && e.count <= 3 ? fx::BloodBy::blade : fx::BloodBy::pellet;
  return b;
}

}  // namespace

bool blood_light_at(const FxState& s, const double p[3], float rgb[3]) {
  if (!s.receivers || s.marked == nullptr) return false;
  if (s.models != nullptr && s.models->room_light && s.models->room_light(p, nullptr, rgb))
    return true;
  const float q[3] = {static_cast<float>(p[0] / ge::bsp::kUnitM),
                      static_cast<float>(p[2] / ge::bsp::kUnitM),
                      static_cast<float>(p[1] / ge::bsp::kUnitM)};
  if (!ge::bsp::light_below(s.receivers->probe, *s.marked, q, rgb)) return false;
  for (int k = 0; k < 3; ++k) rgb[k] *= 2;
  return true;
}

namespace {

// How the blood of each blow paints what is near: spatters thrown on along the blow (how many a
// hit, their cone, how far they reach, m, and their size, m) and the pool under the wound (m; 0
// none).
struct Splash {
  int spatters;
  double cone, reach_m, size_m, pool_m;
};
Splash splash_of(fx::BloodBy by) {
  switch (by) {
    case fx::BloodBy::nail:
      return {2, 0.2, 4.0, 0.24, 0.22};
    case fx::BloodBy::blade:
      return {3, 0.6, 2.0, 0.3, 0.3};
    case fx::BloodBy::arc:
      return {1, 0.8, 1.0, 0.14, 0};
    case fx::BloodBy::blast:
      return {7, 0.9, 4.0, 0.55, 0.8};
    case fx::BloodBy::drip:
    case fx::BloodBy::any:
    case fx::BloodBy::pellet:
      break;
  }
  return {1, 0.5, 3.0, 0.24, 0.18};
}

// How much bigger a splash, a pool or a stain is for this much blood (r_blood_amount).
double amount_grow(double amount) { return 0.6 + 0.4 * amount; }

}  // namespace

void pool_at(FxState& s, const ge::detail::Vec3& at, const ge::detail::Vec3& n, double size,
             double t, ge::core::Rng& r) {
  namespace gd = ge::detail;
  const gd::DecalPool& marks = s.marks;
  int best = -1;
  double best_d = 1e9;
  for (uint32_t i = 0; i < marks.capacity; ++i) {
    const gd::Decal& d = marks.decals[i];
    if (!d.live || d.kind != gd::DecalKind::blood_pool) continue;
    if (std::fabs(d.at.y - at.y) > 0.06 || gd::look_of(d, t).opacity < 0.2) continue;
    const double dx = d.at.x - at.x, dz = d.at.z - at.z;
    const double dist = std::sqrt(dx * dx + dz * dz);
    if (dist > kPoolEdge * (d.size_m + size) + kPoolRunM || dist >= best_d) continue;
    best = static_cast<int>(i);
    best_d = dist;
  }
  gd::DecalAt m;
  m.kind = gd::DecalKind::blood_pool;
  m.normal = n;
  m.now_s = t;
  m.life_s = s.on.blood_life_s;
  if (best >= 0) {
    const gd::Decal& d = marks.decals[static_cast<size_t>(best)];
    const double grown =
        std::min(kPoolMaxM, std::sqrt(d.size_m * d.size_m + kPoolGrow * size * size));
    // Its middle drawn toward the drop by the share of the area it brings.
    const double share = 0.5 * (1 - d.size_m * d.size_m / (grown * grown));
    m.at = {d.at.x + (at.x - d.at.x) * share, d.at.y, d.at.z + (at.z - d.at.z) * share};
    m.normal = d.normal;
    m.size_m = grown;
    m.spin_rad = d.spin_rad;
    m.variant = d.variant;
    m.slot = best;
    m.serial = d.serial;
    m.spread_from = gd::look_of(d, t).spread * d.size_m / grown;
  } else {
    m.at = at;
    m.size_m = size;
    m.spin_rad = ge::core::range(r, 0, ge::core::kTau);
    m.variant = static_cast<uint32_t>(ge::core::int_in(r, 0, 3));
  }
  press_mark(s, m);
}

void drip_at(FxState& s, const ge::detail::Vec3& at, const ge::detail::Vec3& n, double size,
             double t, ge::core::Rng& r) {
  namespace gd = ge::detail;
  // The way down the wall, laid flat on it.
  gd::Vec3 down{n.x * n.y, -1 + n.y * n.y, n.z * n.y};
  const double l = gd::length(down);
  if (l < 1e-6) return;
  down = gd::mul(down, 1 / l);
  gd::DecalAt m;
  m.kind = gd::DecalKind::blood_drip;
  m.normal = n;
  m.size_m = size * kDripShare * ge::core::range(r, 0.85, 1.15);
  m.length_m = gd::kDripAspect * m.size_m;
  m.along = down;
  // The blot at the top of its box on the splash.
  m.at = gd::mad(at, down, (0.5 - gd::kDripBlotU) * m.length_m);
  m.variant = static_cast<uint32_t>(ge::core::int_in(r, 0, 3));
  m.now_s = t;
  m.life_s = s.on.blood_life_s;
  press_mark(s, m);
}

namespace {

// The share of a blow's splashes on a wall that run down it.
double drip_share(fx::BloodBy by) {
  switch (by) {
    case fx::BloodBy::blast:
      return 0.8;
    case fx::BloodBy::blade:
      return 0.7;
    case fx::BloodBy::nail:
      return 0.4;
    case fx::BloodBy::arc:
      return 0;
    case fx::BloodBy::drip:
    case fx::BloodBy::any:
    case fx::BloodBy::pellet:
      break;
  }
  return 0.55;
}

// The blood of blow `by` at `p` (engine m) along `dir` (unit) painted onto the faces near.
void splatter(FxState& s, fx::BloodBy by, const double p[3], const double dir[3], int count,
              double t) {
  if (!s.receivers || s.on.blood_amount <= 0) return;
  const ge::detail::Receivers& rec = s.receivers->receivers;
  ge::core::Rng r = ge::core::make_rng(s.seed++ * 2246822519u + 0xb100du);
  Splash k = splash_of(by);
  // More blood (r_blood_amount): more splashes, and each and the pool bigger.
  const double grow = amount_grow(s.on.blood_amount);
  k.size_m *= grow;
  k.pool_m *= grow;
  // A blade's spatter flies sideways across the cut.
  double axis[3] = {dir[0], dir[1], dir[2]};
  if (by == fx::BloodBy::blade) axis[0] = -dir[2], axis[1] = 0.2, axis[2] = dir[0];
  const auto paint = [&](const ge::detail::Vec3& from, const ge::detail::Vec3& d, double reach,
                         double size, bool pool) {
    const ge::detail::Hit hit = ge::detail::raycast(rec, from, d, reach, s.marks.scratch);
    if (!hit.hit) return;
    ge::detail::Vec3 n = ge::detail::normal_of(*rec.mesh, hit.tri);
    if (n.x * d.x + n.y * d.y + n.z * d.z > 0) n = {-n.x, -n.y, -n.z};
    if (pool && n.y > kFloorUp) {
      pool_at(s, hit.at, n, size, t, r);
      return;
    }
    ge::detail::DecalAt m;
    m.kind = ge::detail::DecalKind::blood;
    m.at = hit.at;
    m.normal = n;
    // Further off, a spatter spreads wider.
    m.size_m = size * (0.7 + 0.5 * hit.t / std::max(reach, 0.1)) * ge::core::range(r, 0.7, 1.1);
    m.spin_rad = ge::core::range(r, 0, ge::core::kTau);
    m.variant = static_cast<uint32_t>(ge::core::int_in(r, 0, 3));
    m.now_s = t;
    m.life_s = s.on.blood_life_s;
    press_mark(s, m);
    // A big splash on a wall runs down it.
    if (std::fabs(n.y) < kWallUp && m.size_m >= kDripMinM && ge::core::next(r) < drip_share(by))
      drip_at(s, hit.at, n, m.size_m, t, r);
  };
  const ge::detail::Vec3 from{p[0], p[1], p[2]};
  const int spatters =
      std::clamp(static_cast<int>(std::lround(std::min(k.spatters * std::clamp(count, 1, 4), 10) *
                                              s.on.blood_amount)),
                 1, 30);
  for (int i = 0; i < spatters; ++i) {
    double d[3];
    for (int j = 0; j < 3; ++j) d[j] = axis[j] + k.cone * ge::core::range(r, -1, 1);
    d[1] -= 0.15;  // it falls as it flies
    const double l = len3(d);
    if (l < 1e-6) continue;
    paint(from, {d[0] / l, d[1] / l, d[2] / l}, k.reach_m, k.size_m, false);
  }
  if (k.pool_m > 0)
    paint(from, {ge::core::range(r, -0.15, 0.15), -1, ge::core::range(r, -0.15, 0.15)}, 2.5,
          k.pool_m * (1 + 0.2 * (std::clamp(count, 1, 6) - 1)), true);
}

// How deep a blow `by` of `count` pellets wounds: whether it goes through, and its wounds' soaked
// patch and run (m).
WoundCut cut_of(fx::BloodBy by, int count) {
  switch (by) {
    case fx::BloodBy::nail:
      return {true, 0.08f, 0.4f};
    case fx::BloodBy::blade:
      return {false, 0.12f, 0.55f};
    case fx::BloodBy::blast:
      return {false, 0.12f, 0.45f};
    case fx::BloodBy::arc:
      return {false, 0.03f, 0.1f};
    case fx::BloodBy::drip:
    case fx::BloodBy::any:
    case fx::BloodBy::pellet:
      break;
  }
  // A shotgun's pellets lodge; only a point-blank load of them goes through.
  return {count >= 8, 0.065f + 0.005f * static_cast<float>(std::min(count, 10)), 0.35f};
}

}  // namespace

void note_blow(const FxScene& l, FxState& s, const Effect& e, const double p[3],
               const sh::Vec3f& eye_map, double t) {
  const BloodBlow b = blow_of(l, s, e, eye_map);
  const int count = e.code == -1 ? std::clamp(e.count / 8, 1, 6) : std::max(e.count, 1);
  s.blows.push_back(round_blow(b.by, count, p, b.dir, t));
}

void bleed_fx(const FxScene& l, FxState& s, const Effect& e, const double p[3],
              const sh::Vec3f& eye_map, double floor_y, double t, FxFrame& out) {
  if (s.on.blood_amount <= 0) return;  // r_blood_amount 0: no blood
  const BloodBlow b = blow_of(l, s, e, eye_map);
  fx::BloodHit h;
  h.amount = s.on.blood_amount;
  for (int k = 0; k < 3; ++k) {
    h.at[k] = p[k];
    h.dir[k] = b.dir[k];
  }
  // A program's burst counts its drops; a match's message its pellets.
  h.count = e.code == -1 ? std::clamp(e.count / 8, 1, 6) : std::max(e.count, 1);
  h.by = b.by;
  h.floor_y = floor_y;
  // The wound on the body along the blow's line (not the arc's sizzle), and its way out.
  if (b.by != fx::BloodBy::arc) {
    const ge::camera::Vec3 from{p[0] - b.dir[0] * 3, p[1] - b.dir[1] * 3, p[2] - b.dir[2] * 3};
    WoundCut cut = cut_of(b.by, h.count);
    cut.stain *= static_cast<float>(amount_grow(h.amount));
    cut.run *= static_cast<float>(amount_grow(h.amount));
    h.through = wound(s, out.models, e.at, p, from, std::clamp(h.count, 1, 8), t, cut, h.exit);
  }
  blood_light_at(s, p, h.light);
  if (!own_body_hit(l, e.at)) fx::blood_spray(h, s.seed++, &out.births);  // not before his lens
  // A round through the body throws its spatter out of the exit, onto what is behind.
  splatter(s, b.by, h.through ? h.exit : p, b.dir, h.count, t);
}

void blast_blood(const FxScene& l, FxState& s, const sh::Vec3f& boom, double t, FxFrame& out) {
  if (s.on.blood_amount <= 0) return;  // r_blood_amount 0: no blood
  for (const Body& body : l.bodies) {
    if (!body.alive || body.entity == l.own) continue;  // the eye's own: not in its face
    const sh::Vec3f mid = {body.origin.x, body.origin.y, body.origin.z + kChestU};
    const float dx = mid.x - boom.x, dy = mid.y - boom.y, dz = mid.z - boom.z;
    const float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 > kBlastBleedU * kBlastBleedU) continue;
    fx::BloodHit h;
    put(engine_point(mid), h.at);
    if (!way_of(boom, mid, h.dir)) h.dir[1] = 1;
    // Nearer, harder: up to three bursts' worth.
    h.count = 1 + static_cast<int>(2 * (1 - std::sqrt(d2) / kBlastBleedU));
    h.by = fx::BloodBy::blast;
    if (l.map) h.floor_y = map_floor_under(*l.map, mid, mid);
    // The side toward the blast torn: a wound along the line from it.
    const ge::camera::Vec3 from = engine_point(boom);
    h.amount = s.on.blood_amount;
    WoundCut cut = cut_of(fx::BloodBy::blast, h.count);
    cut.stain *= static_cast<float>(amount_grow(h.amount));
    cut.run *= static_cast<float>(amount_grow(h.amount));
    wound(s, out.models, mid, h.at, from, 4, t, cut);
    blood_light_at(s, h.at, h.light);
    for (int i = 0; i < h.count; ++i) fx::blood_spray(h, s.seed++, &out.births);
    splatter(s, fx::BloodBy::blast, h.at, h.dir, h.count, t);
  }
}

void let_drop(FxState& s, const double at[3], double t, FxFrame& out, bool shown) {
  if (!s.receivers) return;
  const ge::detail::Receivers& rec = s.receivers->receivers;
  const ge::detail::Vec3 from{at[0], at[1], at[2]};
  const ge::detail::Hit hit = ge::detail::raycast(rec, from, {0, -1, 0}, 3.0, s.marks.scratch);
  fx::BloodHit h;
  for (int k = 0; k < 3; ++k) h.at[k] = at[k];
  h.dir[0] = h.dir[1] = h.dir[2] = 0;
  h.by = fx::BloodBy::drip;
  h.floor_y = hit.hit ? hit.at.y : -1e9;
  blood_light_at(s, at, h.light);
  if (shown) fx::blood_spray(h, s.seed++, &out.births);
  if (!hit.hit) return;
  ge::detail::Vec3 n = ge::detail::normal_of(*rec.mesh, hit.tri);
  if (n.y < 0) n = {-n.x, -n.y, -n.z};
  if (n.y < kFloorUp) return;
  s.dropping.push_back({hit.at, n, t + std::sqrt(2 * hit.t / kGravity)});
}

void land_drops(FxState& s, double t) {
  if (s.dropping.empty()) return;
  ge::core::Rng r = ge::core::make_rng(s.seed++ * 2654435761u + 0xd7u);
  std::erase_if(s.dropping, [&](const FxState::Dropping& d) {
    if (d.land_s > t) return false;
    pool_at(s, d.at, d.n, kDropM * ge::core::range(r, 0.7, 1.3), t, r);
    return true;
  });
}

void tread_blood(const FxScene& l, FxState& s, std::span<const Placed> placed, double t) {
  namespace gd = ge::detail;
  if (!s.receivers) return;
  const gd::Receivers& rec = s.receivers->receivers;
  for (auto it = s.treads.begin(); it != s.treads.end();) {
    const bool there = std::any_of(placed.begin(), placed.end(),
                                   [&](const Placed& m) { return m.entity == it->first; });
    it = there ? std::next(it) : s.treads.erase(it);
  }
  (void)l;
  for (const Placed& m : placed) {
    if (m.entity < 1) continue;
    // Its feet on the floor under it.
    const ge::camera::Vec3 o = engine_point({m.origin.x, m.origin.y, m.origin.z - 12});
    const gd::Hit hit = gd::raycast(rec, {o.x, o.y, o.z}, {0, -1, 0},
                                    (kFeetU + 12) * ge::bsp::kUnitM, s.marks.scratch);
    if (!hit.hit) continue;
    const gd::Vec3 feet = hit.at;
    // Standing in a wet pool: its soles take blood.
    bool wet = false;
    for (const gd::Decal& d : s.marks.decals) {
      if (!d.live || d.kind != gd::DecalKind::blood_pool || d.size_m < kStepPoolM ||
          std::fabs(d.at.y - feet.y) > 0.1)
        continue;
      const gd::DecalLook look = gd::look_of(d, t);
      if (look.gloss < kWetGloss || look.opacity < 0.3) continue;
      const double dx = d.at.x - feet.x, dz = d.at.z - feet.z;
      const double edge = kPoolEdge * d.size_m * look.spread;
      if (dx * dx + dz * dz < edge * edge) {
        wet = true;
        break;
      }
    }
    FxState::Tread* tr = nullptr;
    if (wet) {
      tr = &s.treads[m.entity];
      tr->left = kPrints;
      tr->from[0] = feet.x, tr->from[1] = feet.y, tr->from[2] = feet.z;
      continue;
    }
    const auto found = s.treads.find(m.entity);
    if (found == s.treads.end()) continue;
    tr = &found->second;
    if (tr->left <= 0) continue;
    const double dx = feet.x - tr->from[0], dz = feet.z - tr->from[2];
    const double moved = std::sqrt(dx * dx + dz * dz);
    if (moved < kStrideM) continue;
    // A print beside the line it walks, the feet in turn, toe on along it; fainter each step.
    const double fx_ = dx / moved, fz = dz / moved;
    const double side = (tr->right ? 1 : -1) * 0.09;
    gd::DecalAt d;
    d.kind = gd::DecalKind::blood_print;
    d.at = {feet.x - fz * side, feet.y, feet.z + fx_ * side};
    d.normal = {0, 1, 0};
    d.size_m = kPrintM;
    d.spin_rad = ge::core::libm::atan2(fx_, fz) + ge::core::kPi / 2;
    d.variant = (tr->right ? 1u : 0u) + 2u * static_cast<uint32_t>(s.seed++ & 1u);
    d.now_s = t;
    d.life_s = s.on.blood_life_s;
    d.strength = 0.35 + 0.65 * static_cast<double>(tr->left) / kPrints;
    press_mark(s, d);
    tr->right = !tr->right;
    tr->left--;
    tr->from[0] = feet.x, tr->from[1] = feet.y, tr->from[2] = feet.z;
  }
}

// THE BLOOD OF A BODY BURST APART IN THE MODERN LOOK (r_blood_gibs under r_blood; world_fx.hpp's
// `note_gib_piece` and `step_gib_blood`), for every game whose pieces come through the effects'
// loop as models that bleed (a model file's trail flag, Quake II's gib bit): Quake, QuakeWorld,
// Quake II and their mission packs.
//
// - **The burst, read off its pieces.** No game says "this body burst"; its pieces just appear.
//   Each piece seen for the first time is noted with where and when; once the oldest of those
//   noted near it (kBurstReachU) has flown kWayS, the pieces that set off together are one burst
//   when there are two or more and they are moving (pieces already lying about when a map or a
//   recording starts are not). The burst sits at their first places' middle, and its blood rides
//   their mean way (a rocket's push, a fall).
// - **Its blood** is app/gib_blood.hpp's: blobs flown through the map's faces (the marks'
//   receivers), drawn as specks that end where each lands. At the frame each blob lands its stain
//   is pressed on the face it struck: stretched along its slide, a floor's big blob gathering into
//   the pool there (world_fx_blood.cpp's `pool_at`), a wall's big stain running down it (`drip_at`)
//   and a ceiling's letting its drops fall one by one after (`let_drop`, which marks the floor
//   under where each lands).
// - Off (r_blood off, r_blood_gibs 0, a new map) everything waiting is dropped.
//

namespace {

namespace gd = ge::detail;
constexpr float kBurstReachU = 96;  // pieces first seen this near one another burst together
constexpr double kTogetherS = 0.2;  // and this soon after the first
constexpr double kWayS = 0.12;      // a piece's way read over this long (a 10 Hz server's step)
constexpr double kMovingMs = 1.0;   // pieces slower than this on the whole are lying, not flying
constexpr double kStaleS = 2.0;     // a piece never seen again is forgotten after this
constexpr float kBodyMidU = 4;      // a burst's middle over its pieces' first places

// The world the blobs fly through: the marks' receivers.
struct Faces {
  const gd::Receivers* rec;
  gd::ReceiverScratch* scratch;
};
bool trace_faces(void* ctx, const double a[3], const double b[3], fx::GibStrike* out) {
  const Faces& f = *static_cast<const Faces*>(ctx);
  const double d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
  const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (l < 1e-9) return false;
  const gd::Hit hit =
      gd::raycast(*f.rec, {a[0], a[1], a[2]}, {d[0] / l, d[1] / l, d[2] / l}, l, *f.scratch);
  if (!hit.hit) return false;
  gd::Vec3 n = gd::normal_of(*f.rec->mesh, hit.tri);
  if (n.x * d[0] + n.y * d[1] + n.z * d[2] > 0) n = {-n.x, -n.y, -n.z};
  out->frac = hit.t / l;
  out->at[0] = hit.at.x, out->at[1] = hit.at.y, out->at[2] = hit.at.z;
  out->normal[0] = n.x, out->normal[1] = n.y, out->normal[2] = n.z;
  return true;
}

// The burst `b` thrown at `t`: its specks born, its blobs waiting to land.
void burst(FxState& s, const fx::GibBurst& b, double t, FxFrame& out) {
  Faces faces{&s.receivers->receivers, &s.marks.scratch};
  const fx::GibWorld world{&faces, &trace_faces};
  std::vector<fx::GibDrop> drops;
  const uint32_t seed = s.seed++;
  fx::gib_drops(b, seed, world, drops);
  fx::gib_spray(b, drops, seed, &out.births);
  for (const fx::GibDrop& d : drops)
    if (d.lands) s.gib_landing.push_back({d, t + d.land_s, s.seed++});
}

// The stain of the landed blob `l` pressed on its face.
void land(FxState& s, const FxState::GibLanding& l, double t, ge::core::Rng& r) {
  const fx::GibDrop& d = l.drop;
  const fx::GibSplat k = fx::gib_splat(d);
  const gd::Vec3 at{d.at[0], d.at[1], d.at[2]};
  const gd::Vec3 n{d.normal[0], d.normal[1], d.normal[2]};
  if (k.pools) pool_at(s, at, n, k.pool_m, t, r);
  if (!k.pools || k.length_m > 1.4 * k.width_m) {  // a pool's slide still streaks the floor
    gd::DecalAt m;
    m.kind = gd::DecalKind::blood;
    m.at = at;
    m.normal = n;
    m.size_m = k.width_m;
    if (k.along[0] != 0 || k.along[1] != 0 || k.along[2] != 0) {
      m.length_m = k.length_m;
      m.along = {k.along[0], k.along[1], k.along[2]};
    }
    m.spin_rad = ge::core::range(r, 0, ge::core::kTau);
    m.variant = static_cast<uint32_t>(ge::core::int_in(r, 0, 3));
    m.now_s = t;
    m.life_s = s.on.blood_life_s;
    press_mark(s, m);
  }
  if (k.runs) drip_at(s, at, n, k.width_m, t, r);
  for (int i = 0; i < k.drips; ++i) {
    FxState::GibDrip drip;
    for (int c = 0; c < 3; ++c) drip.at[c] = d.at[c] + d.normal[c] * 0.01;  // just under it
    drip.t = t + fx::gib_drip_s(i, l.seed);
    s.gib_drips.push_back(drip);
  }
}

}  // namespace

void body_burst_blood(FxState& s, const double at[3], const double carry[3], double t,
                      FxFrame& out) {
  if (!s.on.blood || s.on.blood_gibs <= 0 || !s.receivers) return;
  fx::GibBurst b;
  for (int k = 0; k < 3; ++k) b.at[k] = at[k], b.carry[k] = carry[k];
  b.amount = s.on.blood_gibs * std::clamp(s.on.blood_amount, 0.0, 1.0);
  const gd::Hit down =
      gd::raycast(s.receivers->receivers, {at[0], at[1], at[2]}, {0, -1, 0}, 6.0, s.marks.scratch);
  b.floor_y = down.hit ? down.at.y : -1e9;
  blood_light_at(s, b.at, b.light);
  burst(s, b, t, out);
}

void note_gib_piece(FxState& s, int entity, const sh::Vec3f& at, double t) {
  s.gib_pieces.push_back({entity, at, t});
}

void step_gib_blood(FxState& s, double t, FxFrame& out) {
  if (!s.on.blood || s.on.blood_gibs <= 0 || !s.receivers) {
    s.gib_pieces.clear();
    s.gib_landing.clear();
    s.gib_drips.clear();
    s.gib_held.clear();
    return;
  }
  // The pieces noted that have flown long enough: grouped with those first seen near them at once.
  std::erase_if(s.gib_pieces, [&](const FxState::GibPiece& p) { return t - p.t > kStaleS; });
  for (size_t i = 0; i < s.gib_pieces.size();) {
    const FxState::GibPiece first = s.gib_pieces[i];
    if (t - first.t < kWayS) {
      ++i;
      continue;
    }
    sh::Vec3f mid{0, 0, 0}, way{0, 0, 0};
    int n = 0;
    std::vector<size_t> took;
    for (size_t j = i; j < s.gib_pieces.size(); ++j) {
      const FxState::GibPiece& p = s.gib_pieces[j];
      const float dx = p.at.x - first.at.x, dy = p.at.y - first.at.y, dz = p.at.z - first.at.z;
      if (p.t - first.t > kTogetherS || dx * dx + dy * dy + dz * dz > kBurstReachU * kBurstReachU)
        continue;
      took.push_back(j);
      const auto now = s.bleeding.find(p.entity);
      if (now == s.bleeding.end() || t - p.t < 1e-6) continue;
      // Its way: from its first place to where it is now (map units a second).
      const ge::camera::Vec3 e0 = engine_point(p.at);
      const double dt = t - p.t;
      const ge::camera::Vec3 v{(now->second.at.x - e0.x) / dt, (now->second.at.y - e0.y) / dt,
                               (now->second.at.z - e0.z) / dt};
      mid.x += p.at.x, mid.y += p.at.y, mid.z += p.at.z;
      way.x += static_cast<float>(v.x), way.y += static_cast<float>(v.y),
          way.z += static_cast<float>(v.z);
      ++n;
    }
    for (auto it = took.rbegin(); it != took.rend(); ++it)
      s.gib_pieces.erase(s.gib_pieces.begin() + static_cast<std::ptrdiff_t>(*it));
    if (took.size() < 2 || n == 0) continue;
    const auto fn = static_cast<float>(n);
    mid = {mid.x / fn, mid.y / fn, mid.z / fn + kBodyMidU};
    const double vx = way.x / fn, vy = way.y / fn, vz = way.z / fn;  // engine m/s
    if (std::sqrt(vx * vx + vy * vy + vz * vz) < kMovingMs) continue;
    const ge::camera::Vec3 at = engine_point(mid);
    const double a[3] = {at.x, at.y, at.z}, carry[3] = {vx, vy, vz};
    body_burst_blood(s, a, carry, t, out);
  }
  // The blobs that have landed by now, and the ceiling's drops due.
  if (s.gib_landing.empty() && s.gib_drips.empty()) return;
  ge::core::Rng r = ge::core::make_rng(s.seed++ * 2654435761u + 0x61b5u);
  std::vector<FxState::GibLanding> due;
  std::erase_if(s.gib_landing, [&](const FxState::GibLanding& l) {
    if (l.land_t > t) return false;
    due.push_back(l);
    return true;
  });
  for (const FxState::GibLanding& l : due) land(s, l, t, r);
  std::vector<FxState::GibDrip> drips;
  std::erase_if(s.gib_drips, [&](const FxState::GibDrip& d) {
    if (d.t > t) return false;
    drips.push_back(d);
    return true;
  });
  for (const FxState::GibDrip& d : drips) let_drop(s, d.at, t, out);
}

void piece_struck(FxState& s, const double at[3], const double v[3], double t, int entity,
                  double size_m) {
  if (!s.receivers) return;
  const double speed = len3(v);
  if (speed < 1e-6) return;
  // The face it met: along its way from where it last was, a little beyond its frame's flight.
  const gd::Vec3 dir{v[0] / speed, v[1] / speed, v[2] / speed};
  const gd::Hit hit = gd::raycast(s.receivers->receivers, {at[0], at[1], at[2]}, dir,
                                  std::max(0.6, speed * 0.1), s.marks.scratch);
  if (!hit.hit) return;
  gd::Vec3 n = gd::normal_of(*s.receivers->receivers.mesh, hit.tri);
  if (n.x * dir.x + n.y * dir.y + n.z * dir.z > 0) n = {-n.x, -n.y, -n.z};
  ge::core::Rng r = ge::core::make_rng(s.seed++ * 2654435761u + 0x5791u);
  gd::DecalAt m;
  m.kind = gd::DecalKind::blood;
  m.at = hit.at;
  m.normal = n;
  // A piece's smear: bigger the harder it struck, a little more blood at more r_blood_gibs.
  m.size_m = std::clamp(0.08 + 0.025 * speed, 0.1, 0.4) * (0.7 + 0.3 * s.on.blood_gibs) *
             ge::core::range(r, 0.8, 1.2);
  m.spin_rad = ge::core::range(r, 0, ge::core::kTau);
  m.variant = static_cast<uint32_t>(ge::core::int_in(r, 0, 3));
  m.now_s = t;
  m.life_s = s.on.blood_life_s;
  press_mark(s, m);
  if (std::fabs(n.y) < kWallUp && m.size_m >= kDripMinM) drip_at(s, hit.at, n, m.size_m, t, r);
  // A small piece struck hard: it sticks there on its own wet flesh.
  if (entity <= 0 || s.gib_held.contains(entity)) return;
  const double nn[3] = {n.x, n.y, n.z};
  const fx::GibStick k = fx::gib_stick(size_m, v, nn, s.seed++);
  if (!k.sticks) return;
  FxState::GibHeld& h = s.gib_held[entity];
  h.k = k;
  h.t = t;
  for (int c = 0; c < 3; ++c) h.n[c] = nn[c];
  h.at[0] = hit.at.x + n.x * kHeldOff, h.at[1] = hit.at.y + n.y * kHeldOff,
  h.at[2] = hit.at.z + n.z * kHeldOff;
  fx::gib_down_face(nn, h.down);
}

void hold_stuck_pieces(FxState& s, double t, FxFrame& out) {
  if (s.gib_held.empty()) return;
  ge::core::Rng r = ge::core::make_rng(s.seed++ * 2654435761u + 0x7e1du);
  std::erase_if(s.gib_held, [&](auto& kv) {
    FxState::GibHeld& h = kv.second;
    Placed* p = nullptr;
    for (Placed& m : out.models)
      if (m.entity == kv.first) p = &m;
    if (p == nullptr) return true;  // the piece is gone
    const fx::GibStuck st = fx::gib_stuck_at(h.k, t - h.t);
    double pos[3];
    for (int c = 0; c < 3; ++c) pos[c] = h.at[c] + h.down[c] * st.down_m;
    // Its slide smeared behind it: a short streak for each stretch.
    while (h.smeared + kSmearStepM <= st.down_m) {
      gd::DecalAt m;
      m.kind = gd::DecalKind::blood;
      const double mid = h.smeared + 0.5 * kSmearStepM;
      m.at = {h.at[0] + h.down[0] * mid - h.n[0] * kHeldOff,
              h.at[1] + h.down[1] * mid - h.n[1] * kHeldOff,
              h.at[2] + h.down[2] * mid - h.n[2] * kHeldOff};
      m.normal = {h.n[0], h.n[1], h.n[2]};
      m.size_m = ge::core::range(r, 0.05, 0.08);
      m.length_m = kSmearStepM * 1.6;
      m.along = {h.down[0], h.down[1], h.down[2]};
      m.variant = static_cast<uint32_t>(ge::core::int_in(r, 0, 3));
      m.now_s = t;
      m.life_s = s.on.blood_life_s;
      press_mark(s, m);
      h.smeared += kSmearStepM;
    }
    const ge::camera::Vec3 game = engine_point(p->origin);
    if (st.gone) {
      // Let go: it falls from there, drawn back onto the game's piece as it comes down to it.
      if (h.gone_t < 0) {
        h.gone_t = t;
        for (int c = 0; c < 3; ++c) h.end[c] = pos[c];
      }
      const double u = t - h.gone_t;
      const double fall = 0.5 * fx::kGibGravity * u * u;
      const double share = std::min(u / kBackS, 1.0);
      pos[0] = h.end[0] + (game.x - h.end[0]) * share;
      pos[2] = h.end[2] + (game.z - h.end[2]) * share;
      pos[1] = h.end[1] - fall;
      if (pos[1] <= game.y || u > kFallMostS) return true;  // back with the game's
    }
    p->origin = {static_cast<float>(pos[0] / ge::bsp::kUnitM),
                 static_cast<float>(pos[2] / ge::bsp::kUnitM),
                 static_cast<float>(pos[1] / ge::bsp::kUnitM)};
    return false;
  });
}

}  // namespace shooters_edge::client
