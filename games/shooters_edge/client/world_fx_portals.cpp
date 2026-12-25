// WHAT THE TELEPORTERS' WATER IS TOLD (world_fx.hpp's `FxFrame::portals`): where the maps'
// teleporters are drawn as standing water (r_teleports, `WorldModels::portals`), every shot's and
// missile's way through one, everybody taken by one or come out of one, and the blasts beside it;
// the drawer hands them to the water (world_draw_glass.cpp).
//
// - A ROUND is told by the wall it struck (`portal_round`, from strike_map), a rail by its line
//   (FxState::slugs), a held bolt some ten times a second, a missile by the way it flew since the
//   last frame, and the last one on past its end: the wall it met may lie right behind the face.
// - WHO GOES IN is a player who left (warps.hpp) within reach of a teleporter's face. Who comes OUT
//   of one arrived with a face close by, or behind his back. Whoever comes out where there is no
//   water is built up there (WarpWay::built).
//
// ge:summary What stirs a teleporter's water: shots, missiles, blasts, who goes in and comes out
// ge:keywords portal teleporter water splash world-fx step_fx_portals portal_round came_through
// ge:keywords warp-way built dry-pad teleport_exits portal-shot crossing slipgate arrival departure
// ge:skill render shooter water
// ge:test tests/shooters_edge_world_fx_portals_test.cpp
#include <algorithm>
#include <array>
#include <cmath>

#include "brush/windows.hpp"
#include "core/math.hpp"
#include "shooters_edge/client/world_fx_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_fx;

namespace {

// How hard each strikes the water: 1 is a bullet.
constexpr double kPellet = 0.35, kBullet = 1, kRail = 2.5, kBolt = 0.6;
constexpr double kNail = 0.6, kGrenade = 3, kRocket = 4, kThrown = 1;
constexpr double kBoltEveryS = 0.1;               // a held bolt strikes it this often
constexpr double kJumpM = 10;                     // a missile that moved this far in a frame jumped
constexpr double kPastEndM = 0.8;                 // how far a missile's last way runs on, at most
constexpr double kTakenM = 2;                     // who left this near a face went into it
constexpr double kOutBackM = 4, kOutNearM = 1.2;  // who came out of one stands no farther off
constexpr float kExitUnits = 48;         // who appears this near a teleporter's way out came by it
constexpr double kInMs = 5, kOutMs = 6;  // how fast, m/s

void shot(FxFrame& out, const double from[3], const double to[3], double weight) {
  PortalShot s;
  for (int k = 0; k < 3; ++k) s.from[k] = from[k], s.to[k] = to[k];
  s.weight = weight;
  out.portals.shots.push_back(s);
}

double weight_of(const Missile& m) {
  if (m.grenade) return kGrenade;
  if (m.rocket || m.bfg) return kRocket;
  return m.bolt || m.plasma ? kBolt : kNail;
}

// The missiles' ways since the last frame.
void missile_ways(FxState& s, std::span<const Missile> missiles, FxFrame& out) {
  FxState::PortalWatch& w = s.portals;
  w.next.clear();
  const auto fly = [&](int entity, const double at[3], double weight) {
    FxState::PortalWatch::Flown now;
    std::copy_n(at, 3, now.at);
    now.weight = weight;
    if (const auto was = w.flown.find(entity); was != w.flown.end()) {
      const double* a = was->second.at;
      const double far = ge::core::hypot3(at[0] - a[0], at[1] - a[1], at[2] - a[2]);
      if (far > 1e-4 && far < kJumpM) {
        for (int k = 0; k < 3; ++k) now.step[k] = at[k] - a[k];
        shot(out, a, at, weight);
      } else if (far <= 1e-4) {
        std::copy_n(was->second.step, 3, now.step);
      }
    }
    w.next[entity] = now;
  };
  for (const Missile& m : missiles) {
    double at[3];
    put(engine_point(m.origin), at);
    fly(m.entity, at, weight_of(m));
  }
  for (const auto& [entity, f] : s.monster_flights) {
    double at[3];
    put(f.at, at);
    fly(entity, at, kThrown);
  }
  // Those gone, in entity order (each splash draws on the water's own seed in turn).
  w.gone.clear();
  for (const auto& [entity, f] : w.flown)
    if (!w.next.contains(entity)) w.gone.push_back(entity);
  std::ranges::sort(w.gone);
  for (const int entity : w.gone) {
    const FxState::PortalWatch::Flown& f = w.flown[entity];
    const double len = ge::core::hypot3(f.step[0], f.step[1], f.step[2]);
    if (len <= 0) continue;
    const double on = std::min(len, kPastEndM) / len;
    double to[3];
    for (int k = 0; k < 3; ++k) to[k] = f.at[k] + f.step[k] * on;
    shot(out, f.at, to, f.weight);
  }
  w.flown.swap(w.next);
}

}  // namespace

bool portal_near(const FxState& s, const double at[3], double within) {
  return s.models != nullptr && s.models->portals != nullptr &&
         ge::brush::near_portal(*s.models->portals, at, within).sheet >= 0;
}

void portal_round(const FxState& s, const sh::Vec3f& from, const sh::Vec3f& at,
                  const ge::render::StrikeRound& round, FxFrame& out) {
  static const ge::render::StrikeRound* const kPelletRound =
      ge::render::strike_round("round.pellet");
  static const ge::render::StrikeRound* const kSlugRound = ge::render::strike_round("round.slug");
  if (s.models == nullptr || s.models->portals == nullptr) return;
  // A nail, a bolt and a slug are told by their own flight and line; a blade flies nowhere.
  if (round.nail_m > 0 || round.melt > 0 || round.cut_m > 0 || round.id == kSlugRound->id) return;
  double a[3], b[3];
  put(engine_point(from), a);
  put(engine_point(at), b);
  shot(out, a, b, round.id == kPelletRound->id ? kPellet : kBullet);
}

bool came_through(const ge::glass::Plan& plan, const double at[3], double yaw,
                  PortalCrossing& out) {
  const ge::brush::PortalNear n = ge::brush::near_portal(plan, at, kOutBackM);
  if (n.sheet < 0) return false;
  const double way[3] = {std::cos(yaw), 0, std::sin(yaw)};
  const double before = (n.at[0] - at[0]) * way[0] + (n.at[2] - at[2]) * way[2];
  if (n.off > kOutNearM && before >= -0.5 * n.off) return false;  // beside him, or ahead
  for (int k = 0; k < 3; ++k) out.at[k] = n.at[k], out.way[k] = way[k] * kOutMs;
  out.leaving = true;
  return true;
}

void portal_warps(const FxScene& l, FxState& s, FxFrame& out) {
  if (s.models == nullptr) return;
  const ge::glass::Plan* plan = s.models->portals;
  for (Warp& w : s.began) {
    double at[3];
    put(engine_point(w.at), at);
    PortalCrossing c;
    if (!w.arriving) {
      if (plan == nullptr) continue;
      const ge::brush::PortalNear n = ge::brush::near_portal(*plan, at, kTakenM);
      if (n.sheet < 0) continue;
      const double off = std::max(n.off, 0.05);
      for (int k = 0; k < 3; ++k) {
        c.at[k] = at[k];
        // Taken inside a column already, or on the face: the way in is against the way out.
        const bool toward = n.off > 0.05 && !n.round;
        c.way[k] = toward ? (n.at[k] - at[k]) / off * kInMs : -n.out[k] * kInMs;
      }
      out.portals.crossings.push_back(c);
      set_way(s.warps, w, WarpWay::water);
      continue;
    }
    // A teleport whose near end is out of sight shows its far end alone: known by the place.
    const bool by_place = std::ranges::any_of(s.models->exits, [&](const sh::Vec3f& e) {
      return std::fabs(e.x - w.at.x) < kExitUnits && std::fabs(e.y - w.at.y) < kExitUnits &&
             std::fabs(e.z - w.at.z) < kExitUnits;
    });
    if (!by_place && !teleported(s.warps, w)) continue;
    const double yaw =
        l.placed_of ? double(l.placed_of(w.entity).angles.y) * ge::core::kPi / 180 : 0;
    const bool wet = plan != nullptr && l.placed_of && came_through(*plan, at, yaw, c);
    if (wet) out.portals.crossings.push_back(c);
    set_way(s.warps, w, wet ? WarpWay::water : WarpWay::built);
  }
}

void step_fx_portals(FxState& s, double t, std::span<const Missile> missiles, FxFrame& out) {
  FxState::PortalWatch& w = s.portals;
  if (s.models == nullptr || s.models->portals == nullptr) {
    w.flown.clear();
    out.portals.clear();
    return;
  }
  missile_ways(s, missiles, out);
  for (const SlugLine& g : s.slugs)
    if (g.t == t) shot(out, g.from, g.to, kRail);
  if (t < w.bolt_s || t - w.bolt_s >= kBoltEveryS) {
    w.bolt_s = t;
    for (const HeldBeam& b : out.beams)
      if (b.shot.end_s < 0 && !b.across && !b.bfg && !b.laser && !b.q2_trail)
        shot(out, b.shot.from, b.shot.to, kBolt);
  }
}

}  // namespace shooters_edge::client
