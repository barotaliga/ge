// The ways between a built bot map's areas (q3_botmap_ways.hpp says what is made and why).
//
// ge:summary A bot map's ways built from its areas: swim, walk, step, barrier jump,
// ge:summary water jump, ledges and jumps
// ge:keywords q3 bot-map aas-build botmap ways reachability travel-time
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "shooters_edge/q3/server/q3_botmap_ways.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_item_roles.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_botmap_movers.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace br = ge::brush;

// The routing's costs (hundredths).
constexpr float kSillStride = 32;  // how far past a drop's landing a bot may come down
constexpr int32_t kCostCrouchIn = 300, kCostWaterJump = 400, kCostBarrier = 100, kCostFall = 70,
                  kCostJump = 300, kCostHurt5 = 300, kCostHurt10 = 500, kCostTeleport = 50,
                  kCostJumpPad = 250, kCostSteeredPad = 300, kCostLadder = 10;
// A ladder way's end: this far toward the rungs (so a climber faces them), and this far down.
constexpr float kLadderToward = 24, kLadderDown = 16;
// How far into an area a way's ends go: a step's start, a walk's end, a water jump's end.
constexpr float kInStart = 0.1f, kInEnd = 5, kInWater = 15, kIn = 2;
constexpr float kStepGap = 8;   // the widest sliver a step's bevel leaves between two floors
constexpr float kLipReach = 4;  // how far past an overhanging floor edge its water jump starts
constexpr float kLandIn = 64;   // how far onto its floor a drop that a slow start burns is aimed
constexpr float kFloorUp = 0.7f, kOnePlane = 0.1f, kNear = 10, kGrid = 256;
// The highest fall a jump is planned to land from (its distance follows from it).
constexpr float kJumpFallMost = 450;
constexpr int32_t kForesightFrames = 30;
// Where a teleported body is looked for when the bot map has a wall where it comes out: there, or
// a stride to one side.
constexpr int32_t kCostOntoTrap = 3000;  // a teleporter that sends a body out onto a trap
constexpr sh::Vec3f kAsides[] = {{0, 0, 0}, {-16, 0, 0}, {16, 0, 0}, {0, -16, 0}, {0, 16, 0}};

struct Rim {            // an edge of a floor (or of a level face in a liquid)
  sh::Vec3f a, b, out;  // its ends, and level and away from its face
  int32_t edge = 0;
};

struct Spot {  // what the ways ask of an area
  bool grounded = false, swims = false, stands = false, pad = false, gate = false, harms = false;
  bool ladder = false;  // against a ladder (a version 38 map's)
  sh::Vec3f mins, maxs;
  sh::Vec3f into;  // a ladder area's: the level way to its ladder
  std::vector<Rim> floors, wets;
};

sh::Vec3f corner(const Q3Aas& aas, int32_t signed_edge, int32_t end) {
  const Q3AasEdge& e = aas.edges[static_cast<size_t>(std::abs(signed_edge))];
  return aas.corners[static_cast<size_t>(e.v[(signed_edge < 0) != (end == 1) ? 1 : 0])];
}

sh::Vec3f level(sh::Vec3f v) { return {v.x, v.y, 0}; }

// The middle of a face's corners.
sh::Vec3f face_mid(const Q3Aas& aas, const Q3AasFace& face) {
  sh::Vec3f mid{};
  for (int32_t k = 0; k < face.edge_count; ++k)
    mid =
        mid +
        corner(aas, aas.edge_index[(static_cast<size_t>(face.first_edge) + static_cast<size_t>(k))],
               0);
  return mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
}

// The rims of one face, each with its level direction away from the face's middle.
void rims_of(const Q3Aas& aas, const Q3AasFace& face, std::vector<Rim>& into) {
  sh::Vec3f mid{};
  for (int32_t k = 0; k < face.edge_count; ++k)
    mid =
        mid +
        corner(aas, aas.edge_index[(static_cast<size_t>(face.first_edge) + static_cast<size_t>(k))],
               0);
  mid = mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
  for (int32_t k = 0; k < face.edge_count; ++k) {
    const int32_t signed_edge =
        aas.edge_index[(static_cast<size_t>(face.first_edge) + static_cast<size_t>(k))];
    Rim r{corner(aas, signed_edge, 0), corner(aas, signed_edge, 1), {}, std::abs(signed_edge)};
    const sh::Vec3f along = level(r.b - r.a);
    r.out = {along.y, -along.x, 0};
    if (sh::normalize(r.out) < 1e-3f) continue;
    if (sh::dot(r.out, level((r.a + r.b) * 0.5f - mid)) < 0) r.out = -r.out;
    into.push_back(r);
  }
}

std::vector<Spot> spots_of(const Q3Aas& aas) {
  std::vector<Spot> spots(aas.areas.size());
  for (size_t i = 1; i < aas.areas.size(); ++i) {
    const Q3AasAreaSettings& s = aas.settings[i];
    Spot& p = spots[i];
    p.grounded = (s.flags & kQ3AasGrounded) != 0;
    p.swims = (s.flags & kQ3AasLiquid) != 0;
    p.stands = (s.presence & kQ3AasPresenceStand) != 0;
    p.pad = (s.contents & kQ3AasJumpPad) != 0;
    p.gate = (s.contents & kQ3AasTeleporter) != 0;
    p.harms = (s.contents & (kQ3AasLava | kQ3AasSlime)) != 0;
    p.ladder = (s.flags & kQ3AasLadder) != 0;
    p.mins = aas.areas[i].mins;
    p.maxs = aas.areas[i].maxs;
    const Q3AasArea& area = aas.areas[i];
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t signed_face =
          aas.face_index[(static_cast<size_t>(area.first_face) + static_cast<size_t>(k))];
      const Q3AasFace& face = aas.faces[static_cast<size_t>(std::abs(signed_face))];
      if ((face.flags & kQ3AasFaceLadder) && p.ladder) {
        // The ladder's way: along the face's normal, toward the face from the area's middle.
        sh::Vec3f n = level(aas.planes[static_cast<size_t>(face.plane)].normal);
        sh::normalize(n);
        if (sh::dot(n, level(face_mid(aas, face) - aas.areas[i].center)) < 0) n = -n;
        p.into = n;
      }
      if (face.flags & kQ3AasFaceGround) {
        rims_of(aas, face, p.floors);
      } else if (p.swims) {
        const sh::Vec3f n = aas.planes[static_cast<size_t>(face.plane)].normal;
        if ((signed_face > 0 ? n.z : -n.z) >= kFloorUp) rims_of(aas, face, p.wets);
      }
    }
  }
  return spots;
}

// The areas' boxes on a level grid, each area under every cell its box touches.
struct Grid {
  float lo_x = 0, lo_y = 0;
  int32_t nx = 1, ny = 1;
  std::vector<std::vector<int32_t>> cells;
  int32_t cell(float v, float lo, int32_t n) const {
    return std::clamp(static_cast<int32_t>((v - lo) / kGrid), 0, n - 1);
  }
  // Every area whose box comes within `reach` of `p`'s box, level, in number order.
  void near(const Spot& p, float reach, std::vector<int32_t>& out) const {
    out.clear();
    for (int32_t y = cell(p.mins.y - reach, lo_y, ny); y <= cell(p.maxs.y + reach, lo_y, ny); ++y)
      for (int32_t x = cell(p.mins.x - reach, lo_x, nx); x <= cell(p.maxs.x + reach, lo_x, nx); ++x)
        for (const int32_t a :
             cells[(static_cast<size_t>(y) * static_cast<size_t>(nx) + static_cast<size_t>(x))])
          out.push_back(a);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
  }
};

Grid grid_of(const std::vector<Spot>& spots) {
  Grid g;
  float hi_x = -1e9f, hi_y = -1e9f;
  g.lo_x = g.lo_y = 1e9f;
  for (size_t i = 1; i < spots.size(); ++i) {
    g.lo_x = std::min(g.lo_x, spots[i].mins.x);
    g.lo_y = std::min(g.lo_y, spots[i].mins.y);
    hi_x = std::max(hi_x, spots[i].maxs.x);
    hi_y = std::max(hi_y, spots[i].maxs.y);
  }
  if (spots.size() < 2) return g;
  g.nx = 1 + static_cast<int32_t>((hi_x - g.lo_x) / kGrid);
  g.ny = 1 + static_cast<int32_t>((hi_y - g.lo_y) / kGrid);
  g.cells.resize(static_cast<size_t>(g.nx) * static_cast<size_t>(g.ny));
  for (size_t i = 1; i < spots.size(); ++i)
    for (int32_t y = g.cell(spots[i].mins.y, g.lo_y, g.ny);
         y <= g.cell(spots[i].maxs.y, g.lo_y, g.ny); ++y)
      for (int32_t x = g.cell(spots[i].mins.x, g.lo_x, g.nx);
           x <= g.cell(spots[i].maxs.x, g.lo_x, g.nx); ++x)
        g.cells[(static_cast<size_t>(y) * static_cast<size_t>(g.nx) + static_cast<size_t>(x))]
            .push_back(static_cast<int32_t>(i));
  return g;
}

bool apart(const Spot& a, const Spot& b, float reach, bool upright) {
  if (a.mins.x > b.maxs.x + reach || a.maxs.x < b.mins.x - reach) return true;
  if (a.mins.y > b.maxs.y + reach || a.maxs.y < b.mins.y - reach) return true;
  return upright && (a.mins.z > b.maxs.z + reach || a.maxs.z < b.mins.z - reach);
}

// Where one rim meets another standing in its upright plane: the rise from the first to the
// second, the points on each, and how long they run side by side.
struct Meet {
  bool found = false;
  float rise = 1e9f, length = 0;
  sh::Vec3f from, to, out;
  int32_t edge = 0;
};

void meet(const Rim& r, const Rim& s, Meet& best, float gap = 0) {
  const float plane = sh::dot(r.out, r.a);
  const float sa_off = sh::dot(r.out, s.a) - plane, sb_off = sh::dot(r.out, s.b) - plane;
  if (sa_off < -kOnePlane || sa_off > gap + kOnePlane) return;
  if (sb_off < -kOnePlane || sb_off > gap + kOnePlane) return;
  if (gap > 0 && sh::dot(r.out, s.out) > -0.99f) return;  // across a gap the rims face each other
  const sh::Vec3f along{-r.out.y, r.out.x, 0};
  float r0 = sh::dot(along, r.a), r1 = sh::dot(along, r.b);
  float s0 = sh::dot(along, s.a), s1 = sh::dot(along, s.b);
  sh::Vec3f ra = r.a, rb = r.b, sa = s.a, sb = s.b;
  if (r0 > r1) std::swap(r0, r1), std::swap(ra, rb);
  if (s0 > s1) std::swap(s0, s1), std::swap(sa, sb);
  const float lo = std::max(r0, s0), hi = std::min(r1, s1);
  if (hi <= lo) return;
  const auto at = [](sh::Vec3f p, sh::Vec3f q, float p0, float q0, float x) {
    const float t = q0 > p0 ? (x - p0) / (q0 - p0) : 0.0f;
    return p + (q - p) * t;
  };
  const sh::Vec3f r_lo = at(ra, rb, r0, r1, lo), r_hi = at(ra, rb, r0, r1, hi);
  const sh::Vec3f s_lo = at(sa, sb, s0, s1, lo), s_hi = at(sa, sb, s0, s1, hi);
  const float rise_lo = s_lo.z - r_lo.z, rise_hi = s_hi.z - r_hi.z;
  Meet m;
  m.found = true;
  m.length = hi - lo;
  m.out = r.out;
  m.edge = r.edge;
  if (std::abs(rise_lo - rise_hi) < 1) {
    m.rise = rise_lo;
    m.from = (r_lo + r_hi) * 0.5f;
    m.to = (s_lo + s_hi) * 0.5f;
  } else if (rise_lo < rise_hi) {
    m.rise = rise_lo, m.from = r_lo, m.to = s_lo;
  } else {
    m.rise = rise_hi, m.from = r_hi, m.to = s_hi;
  }
  if (m.rise < best.rise || (m.rise < best.rise + 1 && m.length > best.length)) best = m;
}

float fall_hurt(float drop, const Q3AasPhysics& ph) {
  return 2 * std::abs(drop) * ph.gravity * 1e-4f;  // the speed at landing, squared, scaled
}

int32_t fall_cost(float drop, const Spot& lands, const Q3AasPhysics& ph, const Q3BotSettings& set) {
  if (lands.swims || lands.pad) return 0;
  const float hurt = fall_hurt(drop, ph);
  int32_t cost = 0;
  if (hurt > q3_bot_setting_number(set, "phys_falldelta5")) cost += kCostHurt5;
  if (hurt > q3_bot_setting_number(set, "phys_falldelta10")) cost += kCostHurt10;
  return cost;
}

int32_t fall_time(float drop, const Q3AasPhysics& ph) {
  return kCostFall + static_cast<int32_t>(std::abs(drop) * 50 / ph.gravity);
}

int32_t holds_at(const Q3Aas& aas, sh::Vec3f p) {
  const int32_t a = ge::gen3::aas_area_at(aas, p);
  return a > 0 ? aas.settings[static_cast<size_t>(a)].contents : 0;
}

// A trigger's box (the brushes of its model) and its middle.
struct Brushy {
  sh::Vec3f mins, maxs, middle;
};

// The level direction of a yaw in degrees (east is 0, counter-clockwise from above).
sh::Vec3f heading_of(float yaw) {
  const double turn = static_cast<double>(yaw) * (ge::core::kPi / 180.0);
  return {static_cast<float>(ge::core::libm::cos(turn)),
          static_cast<float>(ge::core::libm::sin(turn)), 0};
}

int32_t level_speed(sh::Vec3f v) { return static_cast<int32_t>(sh::length({v.x, v.y, 0})); }

sh::Vec3f face_middle(const Q3Aas& aas, const Q3AasFace& face) {
  sh::Vec3f mid{};
  for (int32_t e = 0; e < face.edge_count; ++e)
    mid = mid +
          corner(aas, aas.edge_index[static_cast<size_t>(face.first_edge) + static_cast<size_t>(e)],
                 0);
  return mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
}

struct Build {
  Q3Aas& aas;
  const Q3BotSettings& set;
  Q3AasPhysics ph;
  Q3AasWorld world;
  std::vector<Spot> spots;
  std::vector<std::vector<Q3AasWay>> ways;
  Q3BotWays& out;

  bool has(int32_t from, int32_t to) const {
    for (const Q3AasWay& w : ways[static_cast<size_t>(from)])
      if (w.area == to) return true;
    return false;
  }
  void add(int32_t from, int32_t to, Q3Travel kind, sh::Vec3f start, sh::Vec3f end, int32_t edge,
           int32_t face, int32_t cost) {
    Q3AasWay w;
    w.area = to;
    w.face = face;
    w.edge = edge;
    w.start = start;
    w.end = end;
    w.kind = static_cast<int32_t>(kind);
    w.time = static_cast<uint16_t>(std::clamp(cost, 0, 65535));
    ways[static_cast<size_t>(from)].push_back(w);
    ++out.by_kind[static_cast<size_t>(kind)];
  }
  const Spot& at(int32_t a) const { return spots[static_cast<size_t>(a)]; }

  bool swim(int32_t i, int32_t j) {
    const Spot &p = at(i), &q = at(j);
    if (!p.swims || !q.swims || !q.stands || apart(p, q, kNear, true)) return false;
    const Q3AasArea& area = aas.areas[static_cast<size_t>(i)];
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t f =
          std::abs(aas.face_index[(static_cast<size_t>(area.first_face) + static_cast<size_t>(k))]);
      const Q3AasFace& face = aas.faces[static_cast<size_t>(f)];
      if (face.front != j && face.back != j) continue;
      sh::Vec3f mid{};
      for (int32_t e = 0; e < face.edge_count; ++e)
        mid =
            mid +
            corner(aas,
                   aas.edge_index[(static_cast<size_t>(face.first_edge) + static_cast<size_t>(e))],
                   0);
      mid = mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
      const sh::Vec3f n = aas.planes[static_cast<size_t>(face.plane)].normal;
      add(i, j, Q3Travel::swim, mid, face.front == j ? mid + n * kIn : mid - n * kIn, 0, f, 1);
      return true;
    }
    return false;
  }

  // On a ladder: up the rungs into the area over a ladder area, down them into a ladder area
  // under, and off the top onto a floor beside a ladder area that has none of its own. Each way
  // ends a little toward the ladder, so a bot climbing faces the rungs.
  bool ladder(int32_t i, int32_t j) {
    const Spot &p = at(i), &q = at(j);
    if (!p.ladder && !q.ladder) return false;
    const Q3AasArea& area = aas.areas[static_cast<size_t>(i)];
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t f =
          std::abs(aas.face_index[(static_cast<size_t>(area.first_face) + static_cast<size_t>(k))]);
      const Q3AasFace& face = aas.faces[static_cast<size_t>(f)];
      if (face.front != j && face.back != j) continue;
      const sh::Vec3f mid = face_mid(aas, face);
      const sh::Vec3f n = aas.planes[static_cast<size_t>(face.plane)].normal;
      const sh::Vec3f up{0, 0, 1};
      if (std::abs(n.z) >= kFloorUp) {
        if (p.ladder && mid.z >= p.maxs.z - kNear) {  // up the rungs
          add(i, j, Q3Travel::ladder, mid - up * kIn, mid + up * kIn + p.into * kLadderToward, 0, f,
              kCostLadder);
          return true;
        }
        if (q.ladder && mid.z <= p.mins.z + kNear && !p.grounded) {  // down them
          add(i, j, Q3Travel::ladder, mid + up * kIn,
              mid - up * kLadderDown + q.into * kLadderToward, 0, f, kCostLadder);
          return true;
        }
        return false;
      }
      // Off the top: a floor beside a ladder area, no lower than its bottom and within the climb;
      // from a ladder area with a floor of its own, only one higher than a step from it.
      if (!p.ladder || !q.grounded) return false;
      if (q.mins.z < p.mins.z - kNear || q.mins.z > p.maxs.z) return false;
      if (p.grounded && q.mins.z <= p.mins.z + ph.max_step) return false;
      sh::Vec3f away = level(mid - area.center);
      sh::normalize(away);
      const sh::Vec3f start{mid.x - away.x * kIn, mid.y - away.y * kIn, p.mins.z + kIn};
      const sh::Vec3f end{mid.x + away.x * kLadderToward, mid.y + away.y * kLadderToward,
                          q.mins.z + kIn};
      add(i, j, Q3Travel::ladder, start, end, 0, f, kCostLadder);
      return true;
    }
    return false;
  }

  // Out of the water onto a floor whose edge overhangs it: no rim of the water's top stands in
  // the floor edge's upright plane, so the edge is met from the water just past it instead.
  bool lip_jump(int32_t i, int32_t j) {
    const Spot &p = at(i), &q = at(j);
    const float top = p.maxs.z;
    for (const Rim& s : q.floors) {
      const sh::Vec3f mid = (s.a + s.b) * 0.5f;
      const float rise = mid.z - top;
      if (rise < 0 || rise >= ph.max_water_jump + 24) continue;
      const sh::Vec3f start{mid.x + s.out.x * kLipReach, mid.y + s.out.y * kLipReach, top - kIn};
      if (ge::gen3::aas_area_at(aas, start) != i) continue;
      add(i, j, Q3Travel::water_jump, {start.x, start.y, top}, mid - s.out * kInWater, s.edge, 0,
          kCostWaterJump);
      return true;
    }
    return false;
  }

  bool afoot(int32_t i, int32_t j) {
    const Spot &p = at(i), &q = at(j);
    if (!(p.grounded || p.swims) || !(q.grounded || q.swims) || apart(p, q, kNear, false))
      return false;
    Meet ground, water;
    for (const Rim& s : q.floors) {
      for (const Rim& r : p.floors) meet(r, s, ground);
      for (const Rim& r : p.wets) meet(r, s, water);
    }
    if (!ground.found) {  // a step's edge bevelled into a slope leaves a sliver between the floors
      Meet across;
      for (const Rim& s : q.floors)
        for (const Rim& r : p.floors) meet(r, s, across, kStepGap);
      if (across.found && std::abs(across.rise) < ph.max_step) ground = across;
    }
    const int32_t crouch_in = (p.stands && !q.stands) ? kCostCrouchIn : 0;
    const auto step = [&](Q3Travel kind, int32_t cost) {
      add(i, j, kind, ground.from + ground.out * kInStart, ground.to + ground.out * kInEnd,
          ground.edge, 0, cost);
      return true;
    };
    if (ground.found && ground.rise >= 0 && ground.rise < ph.max_step)
      return step(Q3Travel::walk, 1 + crouch_in);
    if (water.found && p.stands && q.stands && water.rise < ph.max_water_jump + 24) {
      sh::Vec3f probe = water.to - water.out * kIn;
      probe.z -= ph.max_water_jump;
      const int32_t a = ge::gen3::aas_area_at(aas, probe);
      if (a > 0 && (aas.settings[static_cast<size_t>(a)].flags & kQ3AasLiquid)) {
        add(i, j, Q3Travel::water_jump, water.from, water.to + water.out * kInWater, water.edge, 0,
            kCostWaterJump);
        return true;
      }
    }
    if (p.swims && p.stands && q.stands && lip_jump(i, j)) return true;
    if (ground.found && ground.rise > 0 && ground.rise < ph.max_barrier && p.stands && q.stands &&
        (!water.found || ground.rise - water.rise < 16))
      return step(Q3Travel::barrier_jump, kCostBarrier);
    if (!ground.found || ground.rise >= 0) return false;
    if (ground.rise > -ph.max_step) return step(Q3Travel::walk, 1);
    // Off the ledge: the column from the top down to the lower floor must be clear.
    const sh::Vec3f below = ground.to + ground.out * kIn;
    const sh::Vec3f top{below.x, below.y, ground.from.z};
    const Q3AasHit down = ge::gen3::aas_trace(aas, top, {below.x, below.y, below.z + 4},
                                              kQ3AasPresenceStand, nullptr, -1);
    if (down.start_solid || down.fraction < 1) return false;
    if (ge::gen3::aas_area_at(aas, {down.end.x, down.end.y, down.end.z + 1}) != j) return false;
    if (sill_over_harm(down.end, ground.out)) return true;
    add(i, j, Q3Travel::walk_off_ledge, ground.from, below, ground.edge, 0,
        fall_time(ground.rise, ph) + fall_cost(ground.rise, q, ph, set));
    return true;
  }

  // Whether a body dropped from `p` finds a floor within a barrier's height below (so it walks).
  bool floor_close(sh::Vec3f p) const {
    const Q3AasHit down =
        ge::gen3::aas_trace(aas, p, {p.x, p.y, p.z - 100}, kQ3AasPresenceStand, nullptr, -1);
    if (down.start_solid) return true;
    if (down.fraction >= 1) return false;
    const sh::Vec3f n = aas.planes[static_cast<size_t>(down.plane)].normal;
    if (n.z < kFloorUp && -n.z < kFloorUp) return false;
    if (holds_at(aas, down.end) & (kQ3AasLava | kQ3AasSlime)) return false;
    return p.z - down.end.z <= ph.max_barrier;
  }

  // Whether a foreseen move ends in lava or slime: entered on the way, or a pool too shallow for
  // a frame's fall to be seen in, under where it comes down.
  bool burns(const Q3AasMove& move) const {
    if (move.stopped_by & (q3se::kEnterSlime | q3se::kEnterLava)) return true;
    return (holds_at(aas, {move.end.x, move.end.y, move.end.z + 1}) & (kQ3AasLava | kQ3AasSlime)) !=
           0;
  }

  // Whether a drop landing at `at`, coming out along `out_of`, lands on a sill over lava or
  // slime: a little further on there is no floor until the harm, so a bot that lands a stride
  // long falls in.
  bool sill_over_harm(sh::Vec3f at, sh::Vec3f out_of) const {
    sh::Vec3f flat = level(out_of);
    sh::normalize(flat);
    // Straight on and an eighth of a turn to either side: a bot seldom comes in square.
    constexpr float kSlant = 0.70710678f;
    for (const sh::Vec3f along :
         {flat, sh::Vec3f{(flat.x - flat.y) * kSlant, (flat.y + flat.x) * kSlant, 0},
          sh::Vec3f{(flat.x + flat.y) * kSlant, (flat.y - flat.x) * kSlant, 0}})
      if (harm_below(at + along * kSillStride, at.z)) return true;
    return false;
  }
  // Down from `top` at `past`, through the areas there: the first with a floor is safe, harm
  // first is not.
  bool harm_below(sh::Vec3f past, float top) const {
    for (const Q3AasCrossing& c : ge::gen3::aas_trace_areas(aas, {past.x, past.y, top + 1},
                                                            {past.x, past.y, top - 1000}, 64)) {
      if (c.area <= 0) return false;
      const Q3AasAreaSettings& s = aas.settings[static_cast<size_t>(c.area)];
      if (s.contents & (kQ3AasLava | kQ3AasSlime)) return true;
      if (s.flags & kQ3AasGrounded) return false;
    }
    return false;
  }

  // Whether a body thrown as `ask` says comes down in lava or slime.
  bool runs_into_harm(const Q3AasMoveAsk& ask) {
    Q3AasMove move;
    ++out.foresights;
    ge::gen3::aas_predict(aas, nullptr, world, ph, ask, move);
    return burns(move);
  }

  void jump(int32_t i, int32_t j, float far, float high) {
    const Spot &p = at(i), &q = at(j);
    if (!p.grounded || !q.grounded || !p.stands || !q.stands || apart(p, q, far, false)) return;
    if (q.mins.z > p.maxs.z + high) return;
    ++out.pairs;
    // The closest points of the two floors' rims, and every pair as close (within 0.5).
    struct Pair {
      sh::Vec3f from, to;
      float d;
    };
    std::vector<Pair> close;
    float best = 1e9f;
    for (const Rim& r : p.floors)
      for (const Rim& s : q.floors)
        for (const auto& [x, seg_a, seg_b, x_first] :
             {std::tuple{r.a, s.a, s.b, true}, std::tuple{r.b, s.a, s.b, true},
              std::tuple{s.a, r.a, r.b, false}, std::tuple{s.b, r.a, r.b, false}}) {
          const sh::Vec3f d = seg_b - seg_a;
          const float len2 = sh::dot(d, d);
          const float t = len2 > 0 ? std::clamp(sh::dot(x - seg_a, d) / len2, 0.0f, 1.0f) : 0;
          const sh::Vec3f y = seg_a + d * t;
          const float dist = sh::length(y - x);
          if (dist > best + 0.5f) continue;
          best = std::min(best, dist);
          close.push_back(x_first ? Pair{x, y, dist} : Pair{y, x, dist});
        }
    sh::Vec3f from{}, to{};
    int32_t n = 0;
    for (const Pair& c : close)
      if (c.d <= best + 0.5f) from = from + c.from, to = to + c.to, ++n;
    if (n == 0 || best <= 4 || best >= far) return;
    from = from * (1.0f / static_cast<float>(n));
    to = to * (1.0f / static_cast<float>(n));
    Q3Travel kind = Q3Travel::walk_off_ledge;
    float speed = 0;
    if (best <= 48 && std::abs(from.z - to.z) < 8) {
      speed = 400;
    } else if (ge::gen3::aas_jump_run_speed(ph, 0, from, to, speed)) {
      speed *= 1.2f;
    } else {
      if (!ge::gen3::aas_jump_run_speed(ph, ph.jump_speed, from, to, speed)) return;
      speed *= 1.05f;
      kind = Q3Travel::jump;
      if (sh::length(level(to - from)) < 10) return;
    }
    sh::Vec3f dir = to - from;
    sh::normalize(dir);
    if (floor_close(from + dir) || floor_close(to - dir)) return;
    sh::Vec3f flat = level(to - from);
    sh::normalize(flat);
    if (lands_clear(i, j, kind, from, to, speed, flat) != Landing::harm) return;
    // A long drop that only a misjudged start burns: aimed further onto the floor it lands on,
    // the start a bot misjudges still comes down on that floor.
    if (kind != Q3Travel::walk_off_ledge) return;
    const sh::Vec3f deeper = to + flat * kLandIn;
    if (ge::gen3::aas_area_at(aas, {deeper.x, deeper.y, deeper.z + 1}) != j) return;
    if (!ge::gen3::aas_jump_run_speed(ph, 0, from, deeper, speed)) return;
    lands_clear(i, j, kind, from, deeper, speed * 1.2f, flat);
  }

  enum class Landing : uint8_t { added, misses, harm };
  // Foresees a jump or a drop from `from` towards `to` at `speed` (and a little to either side)
  // and adds the way when it lands in `j` clear of harm.
  Landing lands_clear(int32_t i, int32_t j, Q3Travel kind, sh::Vec3f from, sh::Vec3f to,
                      float speed, sh::Vec3f flat) {
    const Spot& q = at(j);
    const sh::Vec3f side{flat.y, -flat.x, 0};
    for (const sh::Vec3f aim : {to, to + side, to - side}) {
      Q3AasMoveAsk ask;
      ask.origin = from;
      sh::Vec3f heading = level(aim - from);
      sh::normalize(heading);
      ask.velocity = heading * speed;
      ask.wish = {0, 0, kind == Q3Travel::jump ? ph.jump_speed : 0};
      ask.wish_frames = 3;
      ask.frames = kForesightFrames;
      ask.frame_time = 0.1f;
      ask.stop = q3se::kHitGround | q3se::kEnterWater | q3se::kEnterSlime | q3se::kEnterLava |
                 q3se::kHardLanding;
      Q3AasMove move;
      ++out.foresights;
      ge::gen3::aas_predict(aas, nullptr, world, ph, ask, move);
      if (move.frames >= kForesightFrames) return Landing::misses;
      if (move.stopped_by & (q3se::kEnterSlime | q3se::kEnterLava)) return Landing::misses;
      sh::Vec3f back = move.end - heading * 64;
      back.z += 1;
      bool lands = false;
      for (const Q3AasCrossing& c : ge::gen3::aas_trace_areas(aas, move.end, back, 10))
        lands = lands || c.area == j;
      if (!lands) continue;
      // A bot's legs are not a pilot's: a jump or a drop whose arc runs over lava or slime must
      // keep clear of it at a fifth less or a quarter more speed too, or a bot that misjudges it
      // burns.
      for (const float off : {0.8f, 1.25f}) {
        ask.velocity = heading * (speed * off);
        if (runs_into_harm(ask)) return Landing::harm;
      }
      if (sill_over_harm(move.end, heading)) return Landing::harm;
      const float drop = from.z - to.z;
      const int32_t cost =
          kind == Q3Travel::walk_off_ledge && drop > sh::length(level(to - from))
              ? fall_time(drop, ph)
              : kCostJump + static_cast<int32_t>(sh::length(to - from) * 240 / ph.max_walk);
      add(i, j, kind, from, to, 0, 0, cost + (drop > 0 ? fall_cost(drop, q, ph, set) : 0));
      return Landing::added;
    }
    return Landing::misses;
  }

  // From each floor rim, a drop 8 units beyond it to the area that catches a ducked box.
  void ledges(int32_t i) {
    const Spot& p = at(i);
    if (!p.grounded || p.swims || p.pad || p.gate) return;
    for (const Rim& r : p.floors) {
      const sh::Vec3f top = (r.a + r.b) * 0.5f + r.out * 8;
      const Q3AasHit down = ge::gen3::aas_trace(aas, top, {top.x, top.y, top.z - 1000},
                                                kQ3AasPresenceCrouch, nullptr, -1);
      if (down.start_solid) continue;
      const float drop = top.z - down.end.z;
      if (drop <= ph.max_step) continue;
      const int32_t k = ge::gen3::aas_area_at(aas, down.end);
      if (k <= 0 || k == i || has(i, k)) continue;
      const Spot& q = at(k);
      if ((!q.grounded && !q.swims) || q.harms || sill_over_harm(down.end, r.out)) continue;
      add(i, k, Q3Travel::walk_off_ledge, top, down.end, r.edge, 0,
          fall_time(drop, ph) + fall_cost(drop, q, ph, set));
    }
  }
  // The areas a trigger's box reaches whose contents hold `mark`.
  std::vector<int32_t> marked_in(const Brushy& t, int32_t mark) const {
    sh::Vec3f lo, hi;
    ge::gen3::aas_presence_box(kQ3AasPresenceCrouch, lo, hi);
    std::vector<int32_t> found;
    for (const int32_t a : ge::gen3::aas_box_areas(aas, t.mins - hi, t.maxs - lo, 128))
      if (aas.settings[static_cast<size_t>(a)].contents & mark) found.push_back(a);
    return found;
  }

  // A teleporter's ways: from each of its areas to where the destination lets the body come down.
  void teleporter(const Brushy& t, const br::Entity& dest) {
    const std::vector<int32_t> from = marked_in(t, kQ3AasTeleporter);
    if (from.empty()) return;
    sh::Vec3f lands = q3_botmap_point(dest.get("origin"));
    // A destination standing on its own pad (a map of the 38 family) sends a body out a little
    // over its origin, one of the 29 family higher still (the classic games' lifts: 10 and 27).
    for (const float lift : {10.0f, 17.0f})
      if (ge::gen3::aas_area_at(aas, lands) <= 0) lands.z += lift;
    // A body sent out against a wall the bot map stands in its way (a door that slides away on
    // its own, so onto a trap) comes out a stride beside it, and the way is a last resort.
    const sh::Vec3f sent = lands;
    bool beside = false;
    for (const sh::Vec3f aside : kAsides) {
      lands = sent + aside;
      if (!ge::gen3::aas_trace(aas, lands, lands, kQ3AasPresenceStand, nullptr, -1).start_solid)
        break;
      beside = true;
    }
    int32_t to = ge::gen3::aas_area_at(aas, lands);
    const bool marked = to > 0 && (aas.settings[static_cast<size_t>(to)].contents &
                                   (kQ3AasTeleporter | kQ3AasJumpPad));
    if (!marked) {
      const Q3AasHit down = ge::gen3::aas_trace(aas, lands, {lands.x, lands.y, lands.z - 64},
                                                kQ3AasPresenceCrouch, nullptr, -1);
      if (down.start_solid) return;
      Q3AasMoveAsk ask;
      ask.origin = lands;
      const float yaw = std::strtof(dest.get("angle").c_str(), nullptr);
      if (yaw != 0) ask.velocity = heading_of(yaw) * 400;
      ask.on_ground = false;
      ask.wish_frames = 0;
      ask.frames = kForesightFrames;
      ask.frame_time = 0.1f;
      ask.stop = q3se::kHitGround | q3se::kEnterWater | q3se::kEnterSlime | q3se::kEnterLava |
                 q3se::kHardLanding | q3se::kJumpPad | q3se::kTeleporter;
      Q3AasMove move;
      ge::gen3::aas_predict(aas, nullptr, world, ph, ask, move);
      lands = move.end;
      to = ge::gen3::aas_area_at(aas, lands);
    }
    if (to <= 0) return;
    for (const int32_t a : from)
      add(a, to, Q3Travel::teleport, t.middle, lands, 0, 0,
          kCostTeleport + (beside ? kCostOntoTrap : 0));
  }

  // A jump pad's ways: where its push throws a body, and where a body thrown nearly straight up
  // can steer to.
  void jump_pad(const Brushy& t, sh::Vec3f aim) {
    const std::vector<int32_t> pads = marked_in(t, kQ3AasJumpPad);
    if (pads.empty()) return;
    const float height = aim.z - t.middle.z;
    if (height <= 0) return;
    const float time = sh::root_of(height / (0.5f * ph.gravity));
    sh::Vec3f push = aim - t.middle;
    const float dist = sh::normalize(push);
    push = push * (1.1f * dist / time);
    push.z = time * ph.gravity;
    sh::Vec3f start = t.middle;
    const Q3AasHit settle = ge::gen3::aas_trace(aas, {start.x, start.y, start.z + 64}, start,
                                                kQ3AasPresenceCrouch, nullptr, -1);
    if (!settle.start_solid) start = settle.end;
    start.z += 0.125f;
    const auto on_pad = [&](int32_t a) {
      return std::find(pads.begin(), pads.end(), a) != pads.end();
    };
    const int32_t thrown_stop = q3se::kHitGround | q3se::kEnterWater | q3se::kEnterSlime |
                                q3se::kEnterLava | q3se::kHardLanding | q3se::kJumpPad |
                                q3se::kTeleporter;
    if (push.x != 0 || push.y != 0) {
      sh::Vec3f at = start, speed = push;
      Q3AasMove move;
      int32_t to = 0, k = 0;
      for (; k < 20; ++k) {
        Q3AasMoveAsk ask;
        ask.origin = at;
        ask.velocity = speed;
        ask.on_ground = false;
        ask.wish_frames = 0;
        ask.frames = kForesightFrames;
        ask.frame_time = 0.1f;
        ask.stop = thrown_stop;
        ge::gen3::aas_predict(aas, nullptr, world, ph, ask, move);
        to = move.end_area;
        if (!on_pad(to)) break;
        at = move.end;
        speed = move.velocity;
      }
      if (to > 0 && k < 20)
        for (const int32_t a : pads)
          if (!has(a, to))
            add(a, to, Q3Travel::jump_pad, start, move.end, level_speed(push),
                static_cast<int32_t>(push.z), kCostJumpPad);
    }
    if (std::abs(push.x) > 100 || std::abs(push.y) > 100) return;
    // Thrown nearly straight up: every floor above the pad a body can steer onto.
    for (size_t j = 1; j < aas.areas.size(); ++j) {
      const auto area = static_cast<int32_t>(j);
      if (on_pad(area)) continue;
      bool known = false;
      for (const int32_t a : pads) known = known || has(a, area);
      if (known) continue;
      const Q3AasArea& ar = aas.areas[j];
      for (int32_t f = 0; f < ar.face_count; ++f) {
        const int32_t fi =
            std::abs(aas.face_index[(static_cast<size_t>(ar.first_face) + static_cast<size_t>(f))]);
        const Q3AasFace& face = aas.faces[static_cast<size_t>(fi)];
        if (!(face.flags & kQ3AasFaceGround)) continue;
        const sh::Vec3f mid = face_middle(aas, face);
        if (mid.z < start.z) continue;
        float steer = 0;
        if (!ge::gen3::aas_jump_run_speed(ph, push.z, start, mid, steer) || steer >= 150) continue;
        sh::Vec3f toward = level(mid - start);
        sh::normalize(toward);
        Q3AasMoveAsk ask;
        ask.origin = start;
        ask.velocity = push;
        ask.on_ground = false;
        ask.wish = toward * steer;
        ask.wish_frames = kForesightFrames;
        ask.frames = kForesightFrames;
        ask.frame_time = 0.1f;
        ask.stop = q3se::kEnterWater | q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding |
                   q3se::kJumpPad | q3se::kTeleporter | q3se::kGroundInArea;
        ask.stop_area = area;
        Q3AasMove move;
        ++out.foresights;
        ge::gen3::aas_predict(aas, nullptr, world, ph, ask, move);
        if (move.frames >= kForesightFrames) continue;
        if (move.stopped_by & (q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding)) continue;
        if (!(move.stopped_by & (q3se::kGroundInArea | q3se::kJumpPad | q3se::kTeleporter)))
          continue;
        if (on_pad(move.end_area) || move.end_area <= 0) continue;
        for (const int32_t a : pads)
          if (!has(a, area))
            add(a, move.end_area, Q3Travel::jump_pad, start, mid, static_cast<int32_t>(steer),
                static_cast<int32_t>(push.z), kCostSteeredPad);
        break;
      }
    }
  }
};

int32_t liquid_contents(void* context, sh::Vec3f point) {
  const int32_t holds = holds_at(*static_cast<const Q3Aas*>(context), point);
  return ((holds & kQ3AasWater) ? gc::kQ3Water : 0) | ((holds & kQ3AasSlime) ? gc::kQ3Slime : 0) |
         ((holds & kQ3AasLava) ? gc::kQ3Lava : 0);
}

// The entity whose targetname is `name`, or none.
const br::Entity* named(const br::Map& map, const std::string& name) {
  if (name.empty()) return nullptr;
  for (const br::Entity& e : map.entities)
    if (e.get("targetname") == name) return &e;
  return nullptr;
}

// A brush entity's box, or false when it has no model of its own.
bool box_of(const br::Map& map, const br::Entity& e, Brushy& out) {
  const std::string& model = e.get("model");
  if (model.size() < 2 || model[0] != '*') return false;
  const auto n = static_cast<size_t>(std::strtoul(model.c_str() + 1, nullptr, 10));
  if (n == 0 || n >= map.models.size()) return false;
  const br::Model& m = map.models[n];
  out.mins = {m.mins[0], m.mins[1], m.mins[2]};
  out.maxs = {m.maxs[0], m.maxs[1], m.maxs[2]};
  out.middle = (out.mins + out.maxs) * 0.5f;
  return true;
}

// The ways the map's teleporters and jump pads make.
void triggers(Build& b, const br::Map& map) {
  for (const br::Entity& e : map.entities) {
    const std::string& cls = e.get("classname");
    Brushy t;
    if (cls == "trigger_push") {
      const br::Entity* aim = named(map, e.get("target"));
      if (aim != nullptr && box_of(map, e, t)) b.jump_pad(t, q3_botmap_point(aim->get("origin")));
      continue;
    }
    std::string target;
    if (cls == "misc_teleporter") {  // a point entity: the box over its pad sends
      target = e.get("target");
      const sh::Vec3f at = q3_botmap_point(e.get("origin"));
      t.mins = at + sh::Vec3f{-8, -8, 8};
      t.maxs = at + sh::Vec3f{8, 8, 24};
      t.middle = (t.mins + t.maxs) * 0.5f;
      const br::Entity* dest = named(map, target);
      if (dest != nullptr && !dest->get("origin").empty()) b.teleporter(t, *dest);
      continue;
    }
    if (cls == "trigger_teleport") {
      target = e.get("target");
    } else if (cls == "trigger_multiple") {
      const br::Entity* relay = named(map, e.get("target"));
      if (relay == nullptr || relay->get("classname") != "target_teleporter") continue;
      target = relay->get("target");
    } else {
      continue;
    }
    const br::Entity* dest = named(map, target);
    if (dest != nullptr && !dest->get("origin").empty() && box_of(map, e, t))
      b.teleporter(t, *dest);
  }
}

// The solids a blast's line and an item's drop meet: the map's own brushes.
void solid_trace(void* context, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to,
                 int32_t /*pass*/, int32_t mask, Q3AasWorldHit& hit) {
  auto& tracer = *static_cast<br::BrushTracer*>(context);
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const br::Trace t = tracer.trace(a, b, lo, hi, mask);
  hit.start_solid = t.start_solid;
  hit.all_solid = t.all_solid;
  hit.fraction = t.fraction;
  hit.end = t.fraction >= 1 ? to : sh::Vec3f{t.end[0], t.end[1], t.end[2]};
  hit.entity = t.fraction < 1 ? 0 : kQ3AasNoEntity;
}

int32_t solid_contents(void* context, sh::Vec3f point) {
  const float p[3] = {point.x, point.y, point.z};
  return static_cast<br::BrushTracer*>(context)->contents(p);
}

// The ways the movers found, each kept unless its pair is joined already.
void keep(Build& b, const std::vector<Q3BotWayMade>& found) {
  for (const Q3BotWayMade& m : found) {
    std::vector<Q3AasWay>& from = b.ways[static_cast<size_t>(m.from)];
    from.push_back(m.way);
    ++b.out.by_kind[static_cast<size_t>(m.way.kind & kQ3TravelKindMask)];
  }
}

}  // namespace

void q3_botmap_ways(Q3Aas& aas, const ge::brush::Map& map, const Q3BotSettings& settings,
                    const Q3BotBlastGear& gear, Q3BotWays& out) {
  out = {};
  Build b{aas, settings, q3_aas_physics_from(settings), {}, spots_of(aas), {}, out};
  b.world.context = &aas;
  b.world.contents = liquid_contents;
  b.ways.resize(aas.areas.size());
  const Grid grid = grid_of(b.spots);
  const float t_fall = sh::root_of(kJumpFallMost / (0.5f * b.ph.gravity));
  const float far = 2 * b.ph.max_velocity * (t_fall + b.ph.jump_speed / b.ph.gravity);
  const float high = 0.5f * b.ph.jump_speed * b.ph.jump_speed / b.ph.gravity;
  std::vector<int32_t> near;
  const auto count = static_cast<int32_t>(aas.areas.size());
  for (int32_t i = 1; i < count; ++i) {
    const Spot& p = b.at(i);
    if (p.pad) continue;  // a jump pad's ways are its own (the next step)
    grid.near(p, far, near);
    for (const int32_t j : near) {
      if (j == i || b.has(i, j)) continue;
      if (p.gate && !b.at(j).gate && !b.at(j).pad) continue;
      if (b.swim(i, j) || b.ladder(i, j) || b.afoot(i, j)) continue;
      b.jump(i, j, far, high);
    }
  }
  br::BrushTracer tracer(map);
  Q3AasWorld solids;
  solids.context = &tracer;
  solids.contents = solid_contents;
  solids.trace = solid_trace;
  const Q3BotMoverAsk ask{aas, b.ph, b.world, solids, b.ways, far};
  std::vector<Q3BotWayMade> found;
  out.foresights += q3_botmap_blast_jumps(ask, aas, map, gear, found);
  keep(b, found);
  for (int32_t i = 1; i < count; ++i) b.ledges(i);
  triggers(b, map);
  found.clear();
  q3_botmap_lifts(ask, map, found);
  keep(b, found);
  found.clear();
  q3_botmap_bobbing(ask, map, found);
  q3_botmap_trains(ask, map, found);
  keep(b, found);
  aas.ways.assign(1, Q3AasWay{});
  for (int32_t i = 1; i < count; ++i) {
    Q3AasAreaSettings& s = aas.settings[static_cast<size_t>(i)];
    s.first_way = static_cast<int32_t>(aas.ways.size());
    s.way_count = static_cast<int32_t>(b.ways[static_cast<size_t>(i)].size());
    for (const Q3AasWay& w : b.ways[static_cast<size_t>(i)]) aas.ways.push_back(w);
  }
  out.ways = static_cast<int32_t>(aas.ways.size()) - 1;
  q3_botmap_clusters(aas, out.clusters);
  out.way_areas = out.clusters.way_areas;
}

Q3BotBlastGear q3_bot_blast_gear() {
  return {&gc::kQ3GameItems, static_cast<float>(gc::q3_missile(gc::kQ3RocketLauncher).radius)};
}

}  // namespace shooters_edge::server
