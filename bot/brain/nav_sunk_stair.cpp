// Stairs made of doors: ones that sink for good (map_nav.hpp `sunk_stair`), ones raised out of a
// liquid (`raised_step`), ones folded out of a plinth (`folded_stair`), a floor let down over a gap
// (`lowered_span`),
// a plate over a stair that climbs through it (`covers_stair`), and the walks over a pillar sunk in
// its floor (`nav_bridge_under`).
//
// ge:summary Which doors are a stair: sinking ones of one name, or steps raised out of a liquid
// ge:keywords hung_bridge drawbridge cables bunk1 covers_stair slab nav_bridge_under under
// ge:keywords start-open e2m6
// ge:keywords raised_step raised-stair lowered_span drawbridge lava e3m3
// ge:keywords folded_stair fold-out steps plinth boss1
// ge:keywords sunk_stair sunk_step sinking-stair pillar e1m6 e1m3
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include "bot/brain/map_nav.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <string>

#include "bot/brain/entities.hpp"

namespace ge::shooterbots {

namespace {

constexpr size_t kStairSteps = 3;  // a sunk stair: at least this many steps of one name

constexpr float kSpanThick = 32;  // a lowered span is no thicker, units
constexpr float kSpanWide = 48;   // no narrower either way
constexpr float kSpanDeep = 40;   // and the gap under it at least a player and this deep
constexpr float kStepWide = 24;   // a step's top this wide each way is stood on, units
constexpr float kStepUp = 18;     // the move steps up this far, units

}  // namespace

bool raised_step(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                 const MoveWorld& world, ge::shooter::Vec3f& move) {
  namespace sh = ge::shooter;
  const char* cn = block_value(b, "classname");
  const char* an = block_value(b, "angle");
  const char* sf = block_value(b, "spawnflags");
  if (!cn || std::strcmp(cn, "func_door") != 0 || !an || std::atoi(an) != -1 ||
      (sf && (std::atoi(sf) & 1) != 0) || !block_value(b, "targetname"))
    return false;
  const sh::Vec3f size = maxs - mins;
  if (size.x < kStepWide || size.y < kStepWide) return false;
  const char* lp = block_value(b, "lip");
  const float way = size.z - (lp ? static_cast<float>(std::atof(lp)) : 8.f);
  if (way <= 0) return false;
  move = {0, 0, way};
  const float x = (mins.x + maxs.x) * 0.5f, y = (mins.y + maxs.y) * 0.5f;
  const auto wet = [&](float z) {
    const int c = sh::water_contents(world, {x, y, z});
    return c == sh::kContentsWater || c == sh::kContentsSlime || c == sh::kContentsLava;
  };
  return wet(maxs.z + 1) && !wet(maxs.z + way + 1) &&
         sh::box_free(world, {x, y, maxs.z + way + 25});
}

bool lowered_span(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                  const MoveWorld& world, ge::shooter::Vec3f& move) {
  namespace sh = ge::shooter;
  const char* cn = block_value(b, "classname");
  const char* an = block_value(b, "angle");
  const char* sf = block_value(b, "spawnflags");
  if (!cn || std::strcmp(cn, "func_door") != 0 || !an || std::atoi(an) != -2 ||
      (sf && (std::atoi(sf) & 1) != 0) || !block_value(b, "targetname"))
    return false;
  const sh::Vec3f size = maxs - mins;
  if (size.z > kSpanThick || size.x < kSpanWide || size.y < kSpanWide) return false;
  const char* lp = block_value(b, "lip");
  const float way = size.z - (lp ? static_cast<float>(std::atof(lp)) : 8.f);
  if (way <= size.z) return false;  // no further than its own thickness: a floor's cover
  move = {0, 0, -way};
  const float x = (mins.x + maxs.x) * 0.5f, y = (mins.y + maxs.y) * 0.5f;
  // Room to stand on it there, and a gap under it (a floor that sinks flush into another is none).
  return sh::box_free(world, {x, y, maxs.z - way + 25}) &&
         sh::box_free(world, {x, y, mins.z - way - 33}) &&
         sh::box_free(world, {x, y, mins.z - way - 33 - kSpanDeep});
}

bool hung_bridge(ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs, const MoveWorld& world) {
  namespace sh = ge::shooter;
  constexpr float kStride = 16;  // walked over in strides of this, units
  constexpr float kPast = 24;    // from and to this far past its ends, and looked down this far
                                 // past its sides
  constexpr float kDrop = 64;    // the drop beside it, at least
  const bool along_x = maxs.x - mins.x >= maxs.y - mins.y;
  const float mid = along_x ? (mins.y + maxs.y) * 0.5f : (mins.x + maxs.x) * 0.5f;
  const float from = (along_x ? mins.x : mins.y) - kPast, to = (along_x ? maxs.x : maxs.y) + kPast;
  const auto at = [&](float run, float side, float z) {
    return along_x ? sh::Vec3f{run, side, z} : sh::Vec3f{side, run, z};
  };
  // The floor before its near end.
  float z = maxs.z + kPast + 1;
  while (z > mins.z && !sh::box_free(world, at(from, mid, z))) z -= kStride;
  const sh::HullTrace first =
      sh::player_trace(world, at(from, mid, z), at(from, mid, mins.z - kStepUp));
  if (first.startsolid || first.fraction >= 1) return false;
  z = first.endpos.z;
  const int strides = static_cast<int>(std::ceil((to - from) / kStride));
  for (int i = 1; i <= strides; i++) {
    const float a = from + kStride * static_cast<float>(i - 1), b = a + kStride;
    const sh::HullTrace up = sh::player_trace(world, at(a, mid, z), at(a, mid, z + kStepUp));
    const sh::HullTrace on = sh::player_trace(world, up.endpos, at(b, mid, up.endpos.z));
    if (on.startsolid || on.fraction < 1) return false;
    const sh::HullTrace down = sh::player_trace(world, on.endpos, at(b, mid, z - kStepUp));
    if (down.fraction >= 1) return false;
    z = down.endpos.z;
    if (i != strides / 2) continue;
    for (const float side :
         {(along_x ? mins.y : mins.x) - kPast, (along_x ? maxs.y : maxs.x) + kPast}) {
      const sh::Vec3f beside = at(b, side, z + 1);
      if (!sh::box_free(world, beside) ||
          sh::player_trace(world, beside, at(b, side, z - kDrop)).fraction < 1)
        return false;
    }
  }
  return true;
}

bool covers_stair(ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs, const MoveWorld& world) {
  namespace sh = ge::shooter;
  constexpr float kEvery = 16;     // the places looked at, this far apart
  constexpr float kUnderTop = 48;  // the stair's highest step in it, at most this under its top
  constexpr int kSteps = 3;        // the heights it takes at least, each more than a few units on
  std::vector<float> floors;
  float top = -1e9f;
  for (int i = 1; mins.x + kEvery * static_cast<float>(i) < maxs.x; i++)
    for (int j = 1; mins.y + kEvery * static_cast<float>(j) < maxs.y; j++) {
      const float x = mins.x + kEvery * static_cast<float>(i);
      const float y = mins.y + kEvery * static_cast<float>(j);
      const sh::Vec3f from{x, y, maxs.z + 25};
      if (!sh::box_free(world, from)) continue;
      const sh::HullTrace tr = sh::player_trace(world, from, {x, y, mins.z - 32});
      if (tr.startsolid || tr.fraction >= 1) continue;
      const float feet = tr.endpos.z - 24;
      if (feet > maxs.z - 1) continue;  // a floor over it
      top = std::max(top, feet);
      bool known = false;
      for (const float f : floors) known = known || std::fabs(f - feet) < 4;
      if (!known) floors.push_back(feet);
    }
  return static_cast<int>(floors.size()) >= kSteps && top >= maxs.z - kUnderTop;
}

namespace {

// Whether a bridge is a pillar the map starts sunk in its floor.
bool sinks(const NavBridge& br) { return br.solid > 0 && br.spawn.z < br.out_at.z; }

}  // namespace

std::unique_ptr<MoveWorld> pillars_down(const MoveWorld& world,
                                        std::span<const NavBridge> bridges) {
  std::unique_ptr<MoveWorld> down;
  for (const NavBridge& br : bridges) {
    if (!sinks(br)) continue;
    if (!down) down = std::make_unique<MoveWorld>(world);
    down->solids[br.solid].origin = br.spawn;
  }
  return down;
}

int64_t nav_bridge_under(const MoveWorld& world, const ge::shooter::MoveSettings& move,
                         const NavSettings& set, std::vector<NavBridge>& bridges, NavGraph& g) {
  namespace sh = ge::shooter;
  constexpr float kBeside = 48;  // a floor this near the pillar's side starts a walk over it, units
  constexpr float kStand = 24;   // a player's origin over the floor he stands on
  constexpr float kLevel = 40;   // and that floor this near the pillar's top, up or down
  constexpr float kLand = 40;    // the far floor's node this near the point straight across
  const std::unique_ptr<sh::MoveWorld> down = pillars_down(world, bridges);
  std::vector<NavExtraLink> links;
  for (NavBridge& br : bridges) {
    if (!sinks(br)) continue;
    const sh::Solid& so = down->solids[br.solid];
    const sh::Vec3f lo = so.origin + so.mins, hi = so.origin + so.maxs;
    const float stand = hi.z + kStand;
    const auto beside = [&](sh::Vec3f o) {
      return std::fabs(o.z - stand) <= kLevel && o.x > lo.x - kBeside && o.x < hi.x + kBeside &&
             o.y > lo.y - kBeside && o.y < hi.y + kBeside;
    };
    std::vector<int32_t> near;
    for (size_t n = 0; n < g.nodes.size(); n++)
      if (g.nodes[n].mover < 0 && beside(g.nodes[n].origin))
        near.push_back(static_cast<int32_t>(n));
    // From each floor node by one side, straight across to the nearest one by the other.
    for (const int32_t a : near) {
      const sh::Vec3f from = g.nodes[static_cast<size_t>(a)].origin;
      sh::Vec3f across = from;
      if (from.x > lo.x && from.x < hi.x && (from.y <= lo.y || from.y >= hi.y))
        across.y = from.y <= lo.y ? hi.y + 16 : lo.y - 16;
      else if (from.y > lo.y && from.y < hi.y && (from.x <= lo.x || from.x >= hi.x))
        across.x = from.x <= lo.x ? hi.x + 16 : lo.x - 16;
      else
        continue;
      int32_t to = -1;
      float best = kLand * kLand;
      for (const int32_t b : near) {
        const sh::Vec3f d = g.nodes[static_cast<size_t>(b)].origin - across;
        const float dd = d.x * d.x + d.y * d.y;
        if (b == a || dd >= best) continue;
        to = b;
        best = dd;
      }
      if (to < 0) continue;
      const NavProof pr = prove_link(*down, move, from, g.nodes[static_cast<size_t>(to)].origin,
                                     NavKind::walk, 0, set);
      if (pr.reached) br.under.push_back({a, to, NavKind::walk, pr.time_s});
    }
    links.insert(links.end(), br.under.begin(), br.under.end());
  }
  if (!links.empty()) nav_add_links(g, links);
  return static_cast<int64_t>(links.size());
}

std::vector<uint8_t> sunk_stair(std::span<const EntityBlock* const> steps) {
  std::vector<uint8_t> out(steps.size(), 0);
  for (size_t i = 0; i < steps.size(); i++) {
    const char* name = block_value(*steps[i], "targetname");
    std::vector<std::string> lips;
    for (const EntityBlock* o : steps) {
      const char* on = block_value(*o, "targetname");
      const char* lp = block_value(*o, "lip");
      const std::string lip = lp ? lp : "8";
      if (name && on && std::strcmp(name, on) == 0 &&
          std::find(lips.begin(), lips.end(), lip) == lips.end())
        lips.push_back(lip);
    }
    out[i] = lips.size() >= kStairSteps ? 1 : 0;
  }
  return out;
}

namespace {

// How far door `b`, drawn from `mins` to `maxs`, slides level for good once named, or none.
ge::shooter::Vec3f folds_out(const EntityBlock& b, ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                             const MoveWorld& world) {
  namespace sh = ge::shooter;
  const char* cn = block_value(b, "classname");
  const char* an = block_value(b, "angle");
  const char* sf = block_value(b, "spawnflags");
  const char* wt = block_value(b, "wait");
  if (!cn || std::strcmp(cn, "func_door") != 0 || !an || (sf && (std::atoi(sf) & 1) != 0) || !wt ||
      std::atof(wt) >= 0 || !block_value(b, "targetname"))
    return {};
  const int angle = std::atoi(an);
  const sh::Vec3f dir = angle == 0     ? sh::Vec3f{1, 0, 0}
                        : angle == 90  ? sh::Vec3f{0, 1, 0}
                        : angle == 180 ? sh::Vec3f{-1, 0, 0}
                        : angle == 270 ? sh::Vec3f{0, -1, 0}
                                       : sh::Vec3f{};
  const sh::Vec3f size = maxs - mins;
  if ((dir.x == 0 && dir.y == 0) || size.z > kStepUp) return {};
  const char* lp = block_value(b, "lip");
  const float way = std::fabs(dir.x) * size.x + std::fabs(dir.y) * size.y -
                    (lp ? static_cast<float>(std::atof(lp)) : 8.f);
  if (way <= 0) return {};
  // Room to stand on it over its front edge, once out.
  const float x = (mins.x + maxs.x + dir.x * size.x) * 0.5f + dir.x * way;
  const float y = (mins.y + maxs.y + dir.y * size.y) * 0.5f + dir.y * way;
  return sh::box_free(world, {x, y, maxs.z + 25}) ? dir * way : sh::Vec3f{};
}

}  // namespace

std::vector<uint8_t> folded_stair(std::span<const EntityBlock* const> doors,
                                  std::span<const ge::shooter::Vec3f> mins,
                                  std::span<const ge::shooter::Vec3f> maxs, const MoveWorld& world,
                                  std::vector<ge::shooter::Vec3f>& moves) {
  std::vector<uint8_t> out(doors.size(), 0);
  moves.assign(doors.size(), {});
  for (size_t i = 0; i < doors.size(); i++)
    moves[i] = folds_out(*doors[i], mins[i], maxs[i], world);
  // Another step of its stair: the same name and way out, one above the other at rest, the lower
  // one out further.
  const auto pair = [&](size_t i, size_t j) {
    const ge::shooter::Vec3f a = moves[i], b = moves[j];
    const float one = a.x * b.x + a.y * b.y;
    if (one <= 0 || std::strcmp(block_value(*doors[i], "targetname"),
                                block_value(*doors[j], "targetname")) != 0)
      return false;
    const bool over = mins[i].x < maxs[j].x && mins[j].x < maxs[i].x && mins[i].y < maxs[j].y &&
                      mins[j].y < maxs[i].y;
    const bool lower = mins[i].z < mins[j].z;
    const float far_i = std::fabs(a.x) + std::fabs(a.y), far_j = std::fabs(b.x) + std::fabs(b.y);
    return over && mins[i].z != mins[j].z && std::fabs(mins[i].z - mins[j].z) <= kStepUp &&
           (lower ? far_i > far_j : far_j > far_i);
  };
  for (size_t i = 0; i < doors.size(); i++)
    for (size_t j = 0; j < doors.size() && out[i] == 0; j++)
      if (i != j && pair(i, j)) out[i] = 1;
  return out;
}

}  // namespace ge::shooterbots
