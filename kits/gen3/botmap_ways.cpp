// The ways between a built bot map's areas (botmap_ways.hpp says what is made and why).
//
// ge:summary A bot map's ways built from its areas: swim, walk, step, barrier jump,
// ge:summary water jump, ledges and jumps
// ge:keywords bot-map aas-build botmap ways reachability travel-time
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "gen3/botmap_ways.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/own_threads.hpp"
#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_move.hpp"
#include "gen3/botmap_movers.hpp"
#include "gen3/contents.hpp"

namespace ge::gen3 {

namespace {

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
constexpr float kFloorUp = 0.7f, kOnePlane = 0.1f, kNear = 10, kGrid = 256, kWide = 4096;
// The highest fall a jump is planned to land from (its distance follows from it).
constexpr float kJumpFallMost = 450;
constexpr int32_t kForesightFrames = 30;
constexpr float kHop = 48;  // a gap this narrow between level floors is run across
// What is only ruled out by a box is ruled out by this much more than the rule asks (units).
constexpr float kBoxSlack = 0.25f;
// Where a teleported body is looked for when the bot map has a wall where it comes out: there, or
// a stride to one side.
constexpr int32_t kCostOntoTrap = 3000;  // a teleporter that sends a body out onto a trap
constexpr sh::Vec3f kAsides[] = {{0, 0, 0}, {-16, 0, 0}, {16, 0, 0}, {0, -16, 0}, {0, 16, 0}};

struct Rim {            // an edge of a floor (or of a level face in a liquid)
  sh::Vec3f a, b, out;  // its ends, and level and away from its face
  int32_t edge = 0;
};

// The box round rims: what two sets of them are held apart by before any of their points are.
struct RimBox {
  sh::Vec3f lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  void take_in(sh::Vec3f p) {
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
};

// How far apart two boxes are along each axis: never more than any of their points are.
sh::Vec3f box_gap(const RimBox& a, const RimBox& b) {
  return {std::max({0.0f, a.lo.x - b.hi.x, b.lo.x - a.hi.x}),
          std::max({0.0f, a.lo.y - b.hi.y, b.lo.y - a.hi.y}),
          std::max({0.0f, a.lo.z - b.hi.z, b.lo.z - a.hi.z})};
}

struct Spot {  // what the ways ask of an area
  bool grounded = false, swims = false, stands = false, pad = false, gate = false, harms = false;
  bool ladder = false;  // against a ladder (a version 38 map's)
  sh::Vec3f mins, maxs;
  sh::Vec3f into;  // a ladder area's: the level way to its ladder
  std::vector<Rim> floors, wets;
  RimBox floor_box;  // round every rim in `floors`
};

sh::Vec3f corner(const Aas& aas, int32_t signed_edge, int32_t end) {
  const AasEdge& e = aas.edges[static_cast<size_t>(std::abs(signed_edge))];
  return aas.corners[static_cast<size_t>(e.v[(signed_edge < 0) != (end == 1) ? 1 : 0])];
}

sh::Vec3f level(sh::Vec3f v) { return {v.x, v.y, 0}; }

// The middle of a face's corners.
sh::Vec3f face_mid(const Aas& aas, const AasFace& face) {
  sh::Vec3f mid{};
  for (int32_t k = 0; k < face.edge_count; ++k)
    mid =
        mid +
        corner(aas, aas.edge_index[(static_cast<size_t>(face.first_edge) + static_cast<size_t>(k))],
               0);
  return mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
}

// The rims of one face, each with its level direction away from the face's middle.
void rims_of(const Aas& aas, const AasFace& face, std::vector<Rim>& into) {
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

std::vector<Spot> spots_of(const Aas& aas) {
  std::vector<Spot> spots(aas.areas.size());
  for (size_t i = 1; i < aas.areas.size(); ++i) {
    const AasAreaSettings& s = aas.settings[i];
    Spot& p = spots[i];
    p.grounded = (s.flags & kAasGrounded) != 0;
    p.swims = (s.flags & kAasLiquid) != 0;
    p.stands = (s.presence & kAasPresenceStand) != 0;
    p.pad = (s.contents & kAasJumpPad) != 0;
    p.gate = (s.contents & kAasTeleporter) != 0;
    p.harms = (s.contents & (kAasLava | kAasSlime)) != 0;
    p.ladder = (s.flags & kAasLadder) != 0;
    p.mins = aas.areas[i].mins;
    p.maxs = aas.areas[i].maxs;
    const AasArea& area = aas.areas[i];
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t signed_face =
          aas.face_index[(static_cast<size_t>(area.first_face) + static_cast<size_t>(k))];
      const AasFace& face = aas.faces[static_cast<size_t>(std::abs(signed_face))];
      if ((face.flags & kAasFaceLadder) && p.ladder) {
        // The ladder's way: along the face's normal, toward the face from the area's middle.
        sh::Vec3f n = level(aas.planes[static_cast<size_t>(face.plane)].normal);
        sh::normalize(n);
        if (sh::dot(n, level(face_mid(aas, face) - aas.areas[i].center)) < 0) n = -n;
        p.into = n;
      }
      if (face.flags & kAasFaceGround) {
        rims_of(aas, face, p.floors);
      } else if (p.swims) {
        const sh::Vec3f n = aas.planes[static_cast<size_t>(face.plane)].normal;
        if ((signed_face > 0 ? n.z : -n.z) >= kFloorUp) rims_of(aas, face, p.wets);
      }
    }
    for (const Rim& r : p.floors) p.floor_box.take_in(r.a), p.floor_box.take_in(r.b);
  }
  return spots;
}

// The areas' boxes on a level grid: every cell a bit an area, set for each whose box touches it.
struct Grid {
  float lo_x = 0, lo_y = 0;
  int32_t nx = 1, ny = 1;
  size_t words = 0;  // a cell's
  std::vector<uint64_t> bits;
  int32_t cell(float v, float lo, int32_t n) const {
    return std::clamp(static_cast<int32_t>((v - lo) / kGrid), 0, n - 1);
  }
  // Calls `body` with each cell that `p`'s box, `reach` wider every way, touches.
  template <class Body>
  void cells(const Spot& p, float reach, Body body) const {
    const int32_t x0 = cell(p.mins.x - reach, lo_x, nx), x1 = cell(p.maxs.x + reach, lo_x, nx);
    const int32_t y0 = cell(p.mins.y - reach, lo_y, ny), y1 = cell(p.maxs.y + reach, lo_y, ny);
    for (int32_t y = y0; y <= y1; ++y)
      for (int32_t x = x0; x <= x1; ++x)
        body(static_cast<size_t>(y) * static_cast<size_t>(nx) + static_cast<size_t>(x));
  }
  // Every area whose box comes within `reach` of `p`'s box, level, in number order; `met` is kept
  // between calls for its room only.
  void near(const Spot& p, float reach, std::vector<uint64_t>& met,
            std::vector<int32_t>& out) const {
    out.clear();
    met.assign(words, 0);
    cells(p, reach, [&](size_t c) {
      for (size_t w = 0; w < words; ++w) met[w] |= bits[c * words + w];
    });
    for (size_t w = 0; w < words; ++w)
      for (uint64_t left = met[w]; left != 0; left &= left - 1)
        out.push_back(static_cast<int32_t>(w * 64) + std::countr_zero(left));
  }
};

Grid grid_of(const std::vector<Spot>& spots) {
  Grid g;
  float hi_x = -1e9f, hi_y = -1e9f;
  g.lo_x = g.lo_y = 1e9f;
  for (size_t i = 1; i < spots.size(); ++i) {
    // A sliver's box may run far out of the map: it lies in the cells at the grid's edge, and
    // the grid is no wider for it.
    if (spots[i].maxs.x - spots[i].mins.x > kWide || spots[i].maxs.y - spots[i].mins.y > kWide)
      continue;
    g.lo_x = std::min(g.lo_x, spots[i].mins.x);
    g.lo_y = std::min(g.lo_y, spots[i].mins.y);
    hi_x = std::max(hi_x, spots[i].maxs.x);
    hi_y = std::max(hi_y, spots[i].maxs.y);
  }
  if (g.lo_x > hi_x) g.lo_x = g.lo_y = hi_x = hi_y = 0;
  g.nx = 1 + static_cast<int32_t>((hi_x - g.lo_x) / kGrid);
  g.ny = 1 + static_cast<int32_t>((hi_y - g.lo_y) / kGrid);
  g.words = (spots.size() + 63) / 64;
  g.bits.assign(static_cast<size_t>(g.nx) * static_cast<size_t>(g.ny) * g.words, 0);
  for (size_t i = 1; i < spots.size(); ++i)
    g.cells(spots[i], 0,
            [&](size_t c) { g.bits[c * g.words + i / 64] |= uint64_t{1} << (i % 64); });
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

float fall_hurt(float drop, const AasPhysics& ph) {
  return 2 * std::abs(drop) * ph.gravity * 1e-4f;  // the speed at landing, squared, scaled
}

int32_t fall_cost(float drop, const Spot& lands, const AasPhysics& ph, const BotSettings& set) {
  if (lands.swims || lands.pad) return 0;
  const float hurt = fall_hurt(drop, ph);
  int32_t cost = 0;
  if (hurt > bot_setting_number(set, "phys_falldelta5")) cost += kCostHurt5;
  if (hurt > bot_setting_number(set, "phys_falldelta10")) cost += kCostHurt10;
  return cost;
}

int32_t fall_time(float drop, const AasPhysics& ph) {
  return kCostFall + static_cast<int32_t>(std::abs(drop) * 50 / ph.gravity);
}

int32_t holds_at(const Aas& aas, sh::Vec3f p) {
  const int32_t a = aas_area_at(aas, p);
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

sh::Vec3f face_middle(const Aas& aas, const AasFace& face) {
  sh::Vec3f mid{};
  for (int32_t e = 0; e < face.edge_count; ++e)
    mid = mid +
          corner(aas, aas.edge_index[static_cast<size_t>(face.first_edge) + static_cast<size_t>(e)],
                 0);
  return mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
}

struct Build {
  Aas& aas;
  const BotSettings& set;
  AasPhysics ph;
  AasWorld world;
  const std::vector<Spot>& spots;
  std::vector<std::vector<AasWay>>& ways;
  BotWays& out;

  bool has(int32_t from, int32_t to) const {
    for (const AasWay& w : ways[static_cast<size_t>(from)])
      if (w.area == to) return true;
    return false;
  }
  void add(int32_t from, int32_t to, Travel kind, sh::Vec3f start, sh::Vec3f end, int32_t edge,
           int32_t face, int32_t cost) {
    AasWay w;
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
    const AasArea& area = aas.areas[static_cast<size_t>(i)];
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t f =
          std::abs(aas.face_index[(static_cast<size_t>(area.first_face) + static_cast<size_t>(k))]);
      const AasFace& face = aas.faces[static_cast<size_t>(f)];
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
      add(i, j, Travel::swim, mid, face.front == j ? mid + n * kIn : mid - n * kIn, 0, f, 1);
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
    const AasArea& area = aas.areas[static_cast<size_t>(i)];
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t f =
          std::abs(aas.face_index[(static_cast<size_t>(area.first_face) + static_cast<size_t>(k))]);
      const AasFace& face = aas.faces[static_cast<size_t>(f)];
      if (face.front != j && face.back != j) continue;
      const sh::Vec3f mid = face_mid(aas, face);
      const sh::Vec3f n = aas.planes[static_cast<size_t>(face.plane)].normal;
      const sh::Vec3f up{0, 0, 1};
      if (std::abs(n.z) >= kFloorUp) {
        if (p.ladder && mid.z >= p.maxs.z - kNear) {  // up the rungs
          add(i, j, Travel::ladder, mid - up * kIn, mid + up * kIn + p.into * kLadderToward, 0, f,
              kCostLadder);
          return true;
        }
        if (q.ladder && mid.z <= p.mins.z + kNear && !p.grounded) {  // down them
          add(i, j, Travel::ladder, mid + up * kIn, mid - up * kLadderDown + q.into * kLadderToward,
              0, f, kCostLadder);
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
      add(i, j, Travel::ladder, start, end, 0, f, kCostLadder);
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
      if (aas_area_at(aas, start) != i) continue;
      add(i, j, Travel::water_jump, {start.x, start.y, top}, mid - s.out * kInWater, s.edge, 0,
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
    const auto step = [&](Travel kind, int32_t cost) {
      add(i, j, kind, ground.from + ground.out * kInStart, ground.to + ground.out * kInEnd,
          ground.edge, 0, cost);
      return true;
    };
    if (ground.found && ground.rise >= 0 && ground.rise < ph.max_step)
      return step(Travel::walk, 1 + crouch_in);
    if (water.found && p.stands && q.stands && water.rise < ph.max_water_jump + 24) {
      sh::Vec3f probe = water.to - water.out * kIn;
      probe.z -= ph.max_water_jump;
      const int32_t a = aas_area_at(aas, probe);
      if (a > 0 && (aas.settings[static_cast<size_t>(a)].flags & kAasLiquid)) {
        add(i, j, Travel::water_jump, water.from, water.to + water.out * kInWater, water.edge, 0,
            kCostWaterJump);
        return true;
      }
    }
    if (p.swims && p.stands && q.stands && lip_jump(i, j)) return true;
    if (ground.found && ground.rise > 0 && ground.rise < ph.max_barrier && p.stands && q.stands &&
        (!water.found || ground.rise - water.rise < 16))
      return step(Travel::barrier_jump, kCostBarrier);
    if (!ground.found || ground.rise >= 0) return false;
    if (ground.rise > -ph.max_step) return step(Travel::walk, 1);
    // Off the ledge: the column from the top down to the lower floor must be clear.
    const sh::Vec3f below = ground.to + ground.out * kIn;
    const sh::Vec3f top{below.x, below.y, ground.from.z};
    const AasHit down =
        aas_trace(aas, top, {below.x, below.y, below.z + 4}, kAasPresenceStand, nullptr, -1);
    if (down.start_solid || down.fraction < 1) return false;
    if (aas_area_at(aas, {down.end.x, down.end.y, down.end.z + 1}) != j) return false;
    if (sill_over_harm(down.end, ground.out)) return true;
    add(i, j, Travel::walk_off_ledge, ground.from, below, ground.edge, 0,
        fall_time(ground.rise, ph) + fall_cost(ground.rise, q, ph, set));
    return true;
  }

  // Whether a body dropped from `p` finds a floor within a barrier's height below (so it walks).
  bool floor_close(sh::Vec3f p) const {
    const AasHit down = aas_trace(aas, p, {p.x, p.y, p.z - 100}, kAasPresenceStand, nullptr, -1);
    if (down.start_solid) return true;
    if (down.fraction >= 1) return false;
    const sh::Vec3f n = aas.planes[static_cast<size_t>(down.plane)].normal;
    if (n.z < kFloorUp && -n.z < kFloorUp) return false;
    if (holds_at(aas, down.end) & (kAasLava | kAasSlime)) return false;
    return p.z - down.end.z <= ph.max_barrier;
  }

  // Whether a foreseen move ends in lava or slime: entered on the way, or a pool too shallow for
  // a frame's fall to be seen in, under where it comes down.
  bool burns(const AasMove& move) const {
    if (move.stopped_by & (aas_stop::kEnterSlime | aas_stop::kEnterLava)) return true;
    return (holds_at(aas, {move.end.x, move.end.y, move.end.z + 1}) & (kAasLava | kAasSlime)) != 0;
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
    for (const AasCrossing& c :
         aas_trace_areas(aas, {past.x, past.y, top + 1}, {past.x, past.y, top - 1000}, 64)) {
      if (c.area <= 0) return false;
      const AasAreaSettings& s = aas.settings[static_cast<size_t>(c.area)];
      if (s.contents & (kAasLava | kAasSlime)) return true;
      if (s.flags & kAasGrounded) return false;
    }
    return false;
  }

  // Whether a body thrown as `ask` says comes down in lava or slime.
  bool runs_into_harm(const AasMoveAsk& ask) {
    AasMove move;
    ++out.foresights;
    aas_predict(aas, nullptr, world, ph, ask, move);
    return burns(move);
  }

  // Whether no jump or drop gets from a floor inside one box to one inside the other: they lie
  // further apart than a body at the greatest speed flies in the longest fall between them.
  bool out_of_reach(const RimBox& from, const RimBox& to) const {
    const sh::Vec3f gap = box_gap(from, to);
    const float rise = ph.jump_speed / ph.gravity;
    const float fall = from.hi.z + 0.5f * ph.gravity * rise * rise - to.lo.z + kBoxSlack;
    const float airborne = fall > 0 ? sh::root_of(fall / (0.5f * ph.gravity)) + rise : 0;
    const float most = std::max(kHop, ph.max_velocity * airborne) + kBoxSlack;
    return gap.x * gap.x + gap.y * gap.y > most * most;
  }

  // The closest points of two rims; `close` is kept between pairs of areas for its room only.
  struct RimPair {
    sh::Vec3f from, to;
    float d;
  };
  std::vector<RimPair> close;

  void jump(int32_t i, int32_t j, float far, float high) {
    const Spot &p = at(i), &q = at(j);
    if (!p.grounded || !q.grounded || !p.stands || !q.stands || apart(p, q, far, false)) return;
    if (q.mins.z > p.maxs.z + high) return;
    ++out.pairs;
    if (out_of_reach(p.floor_box, q.floor_box)) return;
    // The closest points of the two floors' rims, and every pair as close (within 0.5).
    close.clear();
    float best = 1e9f;
    const auto weigh = [&](sh::Vec3f x, sh::Vec3f seg_a, sh::Vec3f seg_b, bool x_first) {
      const sh::Vec3f d = seg_b - seg_a;
      const float len2 = sh::dot(d, d);
      const float t = len2 > 0 ? std::clamp(sh::dot(x - seg_a, d) / len2, 0.0f, 1.0f) : 0;
      const sh::Vec3f y = seg_a + d * t;
      const float dist = sh::length(y - x);
      if (dist > best + 0.5f) return;
      best = std::min(best, dist);
      close.push_back(x_first ? RimPair{x, y, dist} : RimPair{y, x, dist});
    };
    for (const Rim& r : p.floors) {
      RimBox r_box;
      r_box.take_in(r.a), r_box.take_in(r.b);
      for (const Rim& s : q.floors) {
        // Two rims whose boxes are further apart than the closest points so far have none closer.
        RimBox s_box;
        s_box.take_in(s.a), s_box.take_in(s.b);
        const sh::Vec3f gap = box_gap(r_box, s_box);
        const float most = best + 0.5f + kBoxSlack;
        if (sh::dot(gap, gap) > most * most) continue;
        weigh(r.a, s.a, s.b, true);
        weigh(r.b, s.a, s.b, true);
        weigh(s.a, r.a, r.b, false);
        weigh(s.b, r.a, r.b, false);
      }
    }
    sh::Vec3f from{}, to{};
    int32_t n = 0;
    for (const RimPair& c : close)
      if (c.d <= best + 0.5f) from = from + c.from, to = to + c.to, ++n;
    if (n == 0 || best <= 4 || best >= far) return;
    from = from * (1.0f / static_cast<float>(n));
    to = to * (1.0f / static_cast<float>(n));
    Travel kind = Travel::walk_off_ledge;
    float speed = 0;
    if (best <= kHop && std::abs(from.z - to.z) < 8) {
      speed = 400;
    } else if (aas_jump_run_speed(ph, 0, from, to, speed)) {
      speed *= 1.2f;
    } else {
      if (!aas_jump_run_speed(ph, ph.jump_speed, from, to, speed)) return;
      speed *= 1.05f;
      kind = Travel::jump;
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
    if (kind != Travel::walk_off_ledge) return;
    const sh::Vec3f deeper = to + flat * kLandIn;
    if (aas_area_at(aas, {deeper.x, deeper.y, deeper.z + 1}) != j) return;
    if (!aas_jump_run_speed(ph, 0, from, deeper, speed)) return;
    lands_clear(i, j, kind, from, deeper, speed * 1.2f, flat);
  }

  enum class Landing : uint8_t { added, misses, harm };
  // Foresees a jump or a drop from `from` towards `to` at `speed` (and a little to either side)
  // and adds the way when it lands in `j` clear of harm.
  Landing lands_clear(int32_t i, int32_t j, Travel kind, sh::Vec3f from, sh::Vec3f to, float speed,
                      sh::Vec3f flat) {
    const Spot& q = at(j);
    const sh::Vec3f side{flat.y, -flat.x, 0};
    for (const sh::Vec3f aim : {to, to + side, to - side}) {
      AasMoveAsk ask;
      ask.origin = from;
      sh::Vec3f heading = level(aim - from);
      sh::normalize(heading);
      ask.velocity = heading * speed;
      ask.wish = {0, 0, kind == Travel::jump ? ph.jump_speed : 0};
      ask.wish_frames = 3;
      ask.frames = kForesightFrames;
      ask.frame_time = 0.1f;
      ask.stop = aas_stop::kHitGround | aas_stop::kEnterWater | aas_stop::kEnterSlime |
                 aas_stop::kEnterLava | aas_stop::kHardLanding;
      AasMove move;
      ++out.foresights;
      aas_predict(aas, nullptr, world, ph, ask, move);
      if (move.frames >= kForesightFrames) return Landing::misses;
      if (move.stopped_by & (aas_stop::kEnterSlime | aas_stop::kEnterLava)) return Landing::misses;
      sh::Vec3f back = move.end - heading * 64;
      back.z += 1;
      bool lands = false;
      for (const AasCrossing& c : aas_trace_areas(aas, move.end, back, 10))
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
          kind == Travel::walk_off_ledge && drop > sh::length(level(to - from))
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
      const AasHit down =
          aas_trace(aas, top, {top.x, top.y, top.z - 1000}, kAasPresenceCrouch, nullptr, -1);
      if (down.start_solid) continue;
      const float drop = top.z - down.end.z;
      if (drop <= ph.max_step) continue;
      const int32_t k = aas_area_at(aas, down.end);
      if (k <= 0 || k == i || has(i, k)) continue;
      const Spot& q = at(k);
      if ((!q.grounded && !q.swims) || q.harms || sill_over_harm(down.end, r.out)) continue;
      add(i, k, Travel::walk_off_ledge, top, down.end, r.edge, 0,
          fall_time(drop, ph) + fall_cost(drop, q, ph, set));
    }
  }
  // The areas a trigger's box reaches whose contents hold `mark`.
  std::vector<int32_t> marked_in(const Brushy& t, int32_t mark) const {
    sh::Vec3f lo, hi;
    aas_presence_box(kAasPresenceCrouch, lo, hi);
    std::vector<int32_t> found;
    for (const int32_t a : aas_box_areas(aas, t.mins - hi, t.maxs - lo, 128))
      if (aas.settings[static_cast<size_t>(a)].contents & mark) found.push_back(a);
    return found;
  }

  // A teleporter's ways: from each of its areas to where the destination lets the body come down.
  void teleporter(const Brushy& t, const br::Entity& dest) {
    const std::vector<int32_t> from = marked_in(t, kAasTeleporter);
    if (from.empty()) return;
    sh::Vec3f lands = botmap_point(dest.get("origin"));
    // A destination standing on its own pad (a map of the 38 family) sends a body out a little
    // over its origin, one of the 29 family higher still (the classic games' lifts: 10 and 27).
    for (const float lift : {10.0f, 17.0f})
      if (aas_area_at(aas, lands) <= 0) lands.z += lift;
    // A body sent out against a wall the bot map stands in its way (a door that slides away on
    // its own, so onto a trap) comes out a stride beside it, and the way is a last resort.
    const sh::Vec3f sent = lands;
    bool beside = false;
    for (const sh::Vec3f aside : kAsides) {
      lands = sent + aside;
      if (!aas_trace(aas, lands, lands, kAasPresenceStand, nullptr, -1).start_solid) break;
      beside = true;
    }
    int32_t to = aas_area_at(aas, lands);
    const bool marked =
        to > 0 && (aas.settings[static_cast<size_t>(to)].contents & (kAasTeleporter | kAasJumpPad));
    if (!marked) {
      const AasHit down =
          aas_trace(aas, lands, {lands.x, lands.y, lands.z - 64}, kAasPresenceCrouch, nullptr, -1);
      if (down.start_solid) return;
      AasMoveAsk ask;
      ask.origin = lands;
      const float yaw = std::strtof(dest.get("angle").c_str(), nullptr);
      if (yaw != 0) ask.velocity = heading_of(yaw) * 400;
      ask.on_ground = false;
      ask.wish_frames = 0;
      ask.frames = kForesightFrames;
      ask.frame_time = 0.1f;
      ask.stop = aas_stop::kHitGround | aas_stop::kEnterWater | aas_stop::kEnterSlime |
                 aas_stop::kEnterLava | aas_stop::kHardLanding | aas_stop::kJumpPad |
                 aas_stop::kTeleporter;
      AasMove move;
      aas_predict(aas, nullptr, world, ph, ask, move);
      lands = move.end;
      to = aas_area_at(aas, lands);
    }
    if (to <= 0) return;
    for (const int32_t a : from)
      add(a, to, Travel::teleport, t.middle, lands, 0, 0,
          kCostTeleport + (beside ? kCostOntoTrap : 0));
  }

  // A jump pad's ways: where its push throws a body, and where a body thrown nearly straight up
  // can steer to.
  void jump_pad(const Brushy& t, sh::Vec3f aim) {
    const std::vector<int32_t> pads = marked_in(t, kAasJumpPad);
    if (pads.empty()) return;
    const float height = aim.z - t.middle.z;
    if (height <= 0) return;
    const float time = sh::root_of(height / (0.5f * ph.gravity));
    sh::Vec3f push = aim - t.middle;
    const float dist = sh::normalize(push);
    push = push * (1.1f * dist / time);
    push.z = time * ph.gravity;
    sh::Vec3f start = t.middle;
    const AasHit settle =
        aas_trace(aas, {start.x, start.y, start.z + 64}, start, kAasPresenceCrouch, nullptr, -1);
    if (!settle.start_solid) start = settle.end;
    start.z += 0.125f;
    const auto on_pad = [&](int32_t a) {
      return std::find(pads.begin(), pads.end(), a) != pads.end();
    };
    const int32_t thrown_stop = aas_stop::kHitGround | aas_stop::kEnterWater |
                                aas_stop::kEnterSlime | aas_stop::kEnterLava |
                                aas_stop::kHardLanding | aas_stop::kJumpPad | aas_stop::kTeleporter;
    if (push.x != 0 || push.y != 0) {
      sh::Vec3f at = start, speed = push;
      AasMove move;
      int32_t to = 0, k = 0;
      for (; k < 20; ++k) {
        AasMoveAsk ask;
        ask.origin = at;
        ask.velocity = speed;
        ask.on_ground = false;
        ask.wish_frames = 0;
        ask.frames = kForesightFrames;
        ask.frame_time = 0.1f;
        ask.stop = thrown_stop;
        aas_predict(aas, nullptr, world, ph, ask, move);
        to = move.end_area;
        if (!on_pad(to)) break;
        at = move.end;
        speed = move.velocity;
      }
      if (to > 0 && k < 20)
        for (const int32_t a : pads)
          if (!has(a, to))
            add(a, to, Travel::jump_pad, start, move.end, level_speed(push),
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
      const AasArea& ar = aas.areas[j];
      for (int32_t f = 0; f < ar.face_count; ++f) {
        const int32_t fi =
            std::abs(aas.face_index[(static_cast<size_t>(ar.first_face) + static_cast<size_t>(f))]);
        const AasFace& face = aas.faces[static_cast<size_t>(fi)];
        if (!(face.flags & kAasFaceGround)) continue;
        const sh::Vec3f mid = face_middle(aas, face);
        if (mid.z < start.z) continue;
        float steer = 0;
        if (!aas_jump_run_speed(ph, push.z, start, mid, steer) || steer >= 150) continue;
        sh::Vec3f toward = level(mid - start);
        sh::normalize(toward);
        AasMoveAsk ask;
        ask.origin = start;
        ask.velocity = push;
        ask.on_ground = false;
        ask.wish = toward * steer;
        ask.wish_frames = kForesightFrames;
        ask.frames = kForesightFrames;
        ask.frame_time = 0.1f;
        ask.stop = aas_stop::kEnterWater | aas_stop::kEnterSlime | aas_stop::kEnterLava |
                   aas_stop::kHardLanding | aas_stop::kJumpPad | aas_stop::kTeleporter |
                   aas_stop::kGroundInArea;
        ask.stop_area = area;
        AasMove move;
        ++out.foresights;
        aas_predict(aas, nullptr, world, ph, ask, move);
        if (move.frames >= kForesightFrames) continue;
        if (move.stopped_by &
            (aas_stop::kEnterSlime | aas_stop::kEnterLava | aas_stop::kHardLanding))
          continue;
        if (!(move.stopped_by &
              (aas_stop::kGroundInArea | aas_stop::kJumpPad | aas_stop::kTeleporter)))
          continue;
        if (on_pad(move.end_area) || move.end_area <= 0) continue;
        for (const int32_t a : pads)
          if (!has(a, area))
            add(a, move.end_area, Travel::jump_pad, start, mid, static_cast<int32_t>(steer),
                static_cast<int32_t>(push.z), kCostSteeredPad);
        break;
      }
    }
  }
};

int32_t liquid_contents(void* context, sh::Vec3f point) {
  const int32_t holds = holds_at(*static_cast<const Aas*>(context), point);
  return ((holds & kAasWater) ? kContentsWater : 0) | ((holds & kAasSlime) ? kContentsSlime : 0) |
         ((holds & kAasLava) ? kContentsLava : 0);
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
      if (aim != nullptr && box_of(map, e, t)) b.jump_pad(t, botmap_point(aim->get("origin")));
      continue;
    }
    std::string target;
    if (cls == "misc_teleporter") {  // a point entity: the box over its pad sends
      target = e.get("target");
      const sh::Vec3f at = botmap_point(e.get("origin"));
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
                 int32_t /*pass*/, int32_t mask, AasWorldHit& hit) {
  auto& tracer = *static_cast<br::BrushTracer*>(context);
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const br::Trace t = tracer.trace(a, b, lo, hi, mask);
  hit.start_solid = t.start_solid;
  hit.all_solid = t.all_solid;
  hit.fraction = t.fraction;
  hit.end = t.fraction >= 1 ? to : sh::Vec3f{t.end[0], t.end[1], t.end[2]};
  hit.entity = t.fraction < 1 ? 0 : kAasNoEntity;
}

int32_t solid_contents(void* context, sh::Vec3f point) {
  const float p[3] = {point.x, point.y, point.z};
  return static_cast<br::BrushTracer*>(context)->contents(p);
}

// Kept from one area to the next for its room only.
struct Room {
  std::vector<int32_t> near;
  std::vector<uint64_t> met;
};

// `one(build, area, room)` for every area, a run of them at a time on up to `threads` threads. An
// area's step reads the map and writes its own ways alone, so the ways are the same on any number;
// what it counts goes to its run's own tally, added to `b.out`. `onward` is asked on the caller's
// thread; false when it gave the step up.
template <class One>
bool by_area(Build& b, const br::mapc::Onward& onward, size_t threads, const One& one) {
  constexpr size_t kRun = 32;
  const size_t count = b.spots.size(), runs = (count + kRun - 1) / kRun;
  std::vector<BotWays> tally(runs);
  std::atomic<bool> on{true};
  std::atomic<size_t> done{0};
  const std::thread::id caller = std::this_thread::get_id();
  br::on_own_threads(
      runs,
      [&](size_t r) {
        Build mine{b.aas, b.set, b.ph, b.world, b.spots, b.ways, tally[r], {}};
        Room room;
        for (size_t i = std::max<size_t>(1, r * kRun); i < std::min(count, (r + 1) * kRun); ++i) {
          if (!on) return;
          one(mine, static_cast<int32_t>(i), room);
        }
        const size_t so_far = ++done;
        if (onward && std::this_thread::get_id() == caller &&
            !onward(static_cast<double>(so_far - 1) / static_cast<double>(runs)))
          on = false;
      },
      threads);
  for (const BotWays& t : tally) {
    b.out.pairs += t.pairs;
    b.out.foresights += t.foresights;
    for (size_t k = 0; k < t.by_kind.size(); ++k) b.out.by_kind[k] += t.by_kind[k];
  }
  return on;
}

// The ways the movers found, each kept unless its pair is joined already.
void keep(Build& b, const std::vector<BotWayMade>& found) {
  for (const BotWayMade& m : found) {
    std::vector<AasWay>& from = b.ways[static_cast<size_t>(m.from)];
    from.push_back(m.way);
    ++b.out.by_kind[static_cast<size_t>(m.way.kind & kTravelKindMask)];
  }
}

}  // namespace

// Where each step ends, of the ways' whole time.
constexpr double kJumpsEnd = 0.6, kBlastEnd = 0.62, kLedgesEnd = 0.8, kMoversEnd = 0.82;

bool botmap_ways(Aas& aas, const ge::brush::Map& map, const BotSettings& settings,
                 const BlastGear& gear, BotWays& out, const br::mapc::Onward& onward,
                 size_t threads) {
  out = {};
  const std::vector<Spot> spots = spots_of(aas);
  std::vector<std::vector<AasWay>> ways(aas.areas.size());
  Build b{aas, settings, aas_physics_from(settings), {}, spots, ways, out, {}};
  b.world.context = &aas;
  b.world.contents = liquid_contents;
  const Grid grid = grid_of(spots);
  const float t_fall = sh::root_of(kJumpFallMost / (0.5f * b.ph.gravity));
  const float far = 2 * b.ph.max_velocity * (t_fall + b.ph.jump_speed / b.ph.gravity);
  const float high = 0.5f * b.ph.jump_speed * b.ph.jump_speed / b.ph.gravity;
  const auto count = static_cast<int32_t>(aas.areas.size());
  const bool joined = by_area(b, br::mapc::stretch(onward, 0, kJumpsEnd), threads,
                              [&](Build& mine, int32_t i, Room& room) {
                                const Spot& p = mine.at(i);
                                if (p.pad) return;  // a jump pad's ways are its own (below)
                                grid.near(p, far, room.met, room.near);
                                for (const int32_t j : room.near) {
                                  if (j == i || mine.has(i, j)) continue;
                                  if (p.gate && !mine.at(j).gate && !mine.at(j).pad) continue;
                                  if (mine.swim(i, j) || mine.ladder(i, j) || mine.afoot(i, j))
                                    continue;
                                  mine.jump(i, j, far, high);
                                }
                              });
  if (!joined) return false;
  br::BrushTracer tracer(map);
  AasWorld solids;
  solids.context = &tracer;
  solids.contents = solid_contents;
  solids.trace = solid_trace;
  const BotMoverAsk ask{aas, b.ph, b.world, solids, b.ways, far};
  std::vector<BotWayMade> found;
  const int32_t blasts = botmap_blast_jumps(ask, aas, map, gear, found,
                                            br::mapc::stretch(onward, kJumpsEnd, kBlastEnd));
  if (blasts < 0) return false;
  out.foresights += blasts;
  keep(b, found);
  if (!by_area(b, br::mapc::stretch(onward, kBlastEnd, kLedgesEnd), threads,
               [](Build& mine, int32_t i, Room&) { mine.ledges(i); }))
    return false;
  triggers(b, map);
  found.clear();
  botmap_lifts(ask, map, found);
  keep(b, found);
  found.clear();
  botmap_bobbing(ask, map, found);
  botmap_trains(ask, map, found);
  keep(b, found);
  aas.ways.assign(1, AasWay{});
  for (int32_t i = 1; i < count; ++i) {
    AasAreaSettings& s = aas.settings[static_cast<size_t>(i)];
    s.first_way = static_cast<int32_t>(aas.ways.size());
    s.way_count = static_cast<int32_t>(b.ways[static_cast<size_t>(i)].size());
    for (const AasWay& w : b.ways[static_cast<size_t>(i)]) aas.ways.push_back(w);
  }
  out.ways = static_cast<int32_t>(aas.ways.size()) - 1;
  if (!botmap_clusters(aas, out.clusters, br::mapc::stretch(onward, kMoversEnd, 1))) return false;
  out.way_areas = out.clusters.way_areas;
  return true;
}

}  // namespace ge::gen3
