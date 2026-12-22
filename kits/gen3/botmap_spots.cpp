// What the ways ask of an area, and the grid of areas (botmap_spots.hpp).
//
// ge:summary An area's rims and boxes read off a bot map, and the grid that finds the areas near
// ge:keywords bot-map aas-build botmap ways rims floor-edges broad-phase grid
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "gen3/botmap_spots.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

#include "gen3/aas.hpp"

namespace ge::gen3::spots {

namespace {

// An area wider than this (units) does not widen the grid.
constexpr float kWide = 4096;

// The rims of one face, each with its level direction away from the face's middle.
void rims_of(const Aas& aas, const AasFace& face, std::vector<Rim>& into) {
  const sh::Vec3f mid = face_mid(aas, face);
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

}  // namespace

sh::Vec3f corner(const Aas& aas, int32_t signed_edge, int32_t end) {
  const AasEdge& e = aas.edges[static_cast<size_t>(std::abs(signed_edge))];
  return aas.corners[static_cast<size_t>(e.v[(signed_edge < 0) != (end == 1) ? 1 : 0])];
}

sh::Vec3f face_mid(const Aas& aas, const AasFace& face) {
  sh::Vec3f mid{};
  for (int32_t k = 0; k < face.edge_count; ++k)
    mid =
        mid +
        corner(aas, aas.edge_index[(static_cast<size_t>(face.first_edge) + static_cast<size_t>(k))],
               0);
  return mid * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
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
  g.nx = 1 + static_cast<int32_t>((hi_x - g.lo_x) / Grid::kCell);
  g.ny = 1 + static_cast<int32_t>((hi_y - g.lo_y) / Grid::kCell);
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

}  // namespace ge::gen3::spots
