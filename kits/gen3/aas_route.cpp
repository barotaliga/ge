// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The bot routes (aas_route.hpp): what each area needs to be entered, the ways
// into every area, the runs across it, the floods inside a cluster and across the portals.
//
// ge:summary The bot routes: cluster and portal floods, the route to a goal area
// ge:keywords aas bot-routes cluster-flood portal-flood travel-time aas_route
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/aas_route.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include <deque>

namespace ge::gen3 {

namespace {

constexpr float kWalkFactor = 0.33f, kCrouchFactor = 1.3f, kSwimFactor = 1.0f, kSteepCost = 19.0f;

// What entering an area needs, by what it holds: the first liquid it is filled with (or the air),
// and each mark on it a bot must be let past.
struct Need {
  int32_t has, needs;
};
constexpr Need kFilled[] = {
    {kAasWater, tfl::kWater}, {kAasSlime, tfl::kSlime}, {kAasLava, tfl::kLava}};
int32_t entering(const AasAreaSettings& s, const AasMarks& marks) {
  const auto filled = std::find_if(std::begin(kFilled), std::end(kFilled),
                                   [&](const Need& n) { return (s.contents & n.has) != 0; });
  int32_t needs = filled == std::end(kFilled) ? tfl::kAir : filled->needs;
  const Need marked[] = {{kAasDoNotEnter, tfl::kDoNotEnter},
                         {marks.do_not_enter_large, tfl::kDoNotEnterLarge},
                         {marks.not_red, tfl::kNotRed},
                         {marks.not_blue, tfl::kNotBlue}};
  for (const Need& mark : marked) needs |= (s.contents & mark.has) ? mark.needs : 0;
  return needs | ((s.flags & marks.bridge) ? tfl::kBridge : 0);
}

int32_t way_tfl(const AasWay& w) {
  const int32_t kind = w.kind & kTravelKindMask;
  if (kind < 0 || kind >= kTravelKinds) return tfl::kInvalid;
  return tfl_of(static_cast<Travel>(kind));
}

// An area's number inside `cluster`: its own when it lies in one, else its number on the side of
// the portal facing `cluster`.
int32_t in_cluster(const Aas& aas, int32_t cluster, int32_t area) {
  const int32_t own = aas.settings[static_cast<size_t>(area)].cluster;
  if (own > 0) return aas.settings[static_cast<size_t>(area)].cluster_area;
  const AasPortal& portal = aas.portals[static_cast<size_t>(-own)];
  return portal.cluster_area[portal.front != cluster ? 1 : 0];
}

uint16_t across_time(const AasRoutes& r, int32_t area, int32_t out, int32_t in) {
  return r.across[static_cast<size_t>(area)][static_cast<size_t>(out)][static_cast<size_t>(in)];
}

// The times from every area of `cluster` to `goal`: a flood back from the goal along the ways
// into each area, each area put back in line whenever a faster time reaches it.
AasTable flood_cluster(const AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const Aas& aas = *r.aas;
  const int32_t size = aas.clusters[static_cast<size_t>(cluster)].way_area_count;
  AasTable t{std::vector<uint16_t>(static_cast<size_t>(size), 0),
             std::vector<int32_t>(static_cast<size_t>(size), 0)};
  const int32_t start = in_cluster(aas, cluster, goal);
  if (start >= size) return t;
  const int32_t refused = ~allowed;
  struct Step {
    int32_t area = 0;
    uint16_t time = 0;
    int32_t way_out = -1;  // which way out of `area` the time was reached by (-1: the goal)
    bool waiting = false;
  };
  std::vector<Step> steps(static_cast<size_t>(size));
  std::deque<int32_t> line;
  t.time[static_cast<size_t>(start)] = 1;
  steps[static_cast<size_t>(start)] = {goal, 1, -1, true};
  line.push_back(start);
  while (!line.empty()) {
    Step& here = steps[static_cast<size_t>(line.front())];
    line.pop_front();
    here.waiting = false;
    const std::vector<AasRoutes::In>& ins = r.ins[static_cast<size_t>(here.area)];
    for (size_t i = 0; i < ins.size(); ++i) {
      const AasWay& way = aas.ways[static_cast<size_t>(ins[i].way)];
      if (way_tfl(way) & refused) continue;
      if (r.disabled[static_cast<size_t>(way.area)]) continue;
      if (r.area_tfl[static_cast<size_t>(way.area)] & refused) continue;
      const int32_t from = ins[i].from;
      const int32_t from_cluster = aas.settings[static_cast<size_t>(from)].cluster;
      if (from_cluster > 0 && from_cluster != cluster) continue;
      const int32_t k = in_cluster(aas, cluster, from);
      if (k >= size) continue;
      // Leaving toward the goal, the run across the area to the way out that set its time; in
      // the goal itself, version 8 charges the run to its first way's start, the others none.
      uint16_t across = 0;
      if (here.way_out >= 0)
        across = across_time(r, here.area, here.way_out, static_cast<int32_t>(i));
      else if (!r.goal_across.empty() && !r.goal_across[static_cast<size_t>(here.area)].empty())
        across = r.goal_across[static_cast<size_t>(here.area)][i];
      const auto time = static_cast<uint16_t>(here.time + across + way.time);
      uint16_t& best = t.time[static_cast<size_t>(k)];
      if (best != 0 && best <= time) continue;
      best = time;
      const int32_t out = ins[i].way - aas.settings[static_cast<size_t>(from)].first_way;
      t.way[static_cast<size_t>(k)] = out;
      Step& next = steps[static_cast<size_t>(k)];
      next.area = from;
      next.time = time;
      next.way_out = out;
      if (!next.waiting) {
        next.waiting = true;
        line.push_back(k);
      }
    }
  }
  return t;
}

const AasTable& cluster_table(AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const auto key = std::make_tuple(cluster, goal, allowed);
  auto at = r.area_tables.find(key);
  if (at == r.area_tables.end())
    at = r.area_tables.emplace(key, flood_cluster(r, cluster, goal, allowed)).first;
  return at->second;
}

// The times from every portal to `goal` (in `cluster`): from the goal's cluster out through its
// portals, each portal crossed charged its longest crossing.
AasTable flood_portals(AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const Aas& aas = *r.aas;
  const size_t portals = aas.portals.size();
  AasTable t{std::vector<uint16_t>(portals, 0), std::vector<int32_t>(portals, 0)};
  struct Step {
    int32_t cluster = 0, area = 0;
    uint16_t time = 0;
    bool waiting = false;
  };
  std::vector<Step> steps(portals + 1);  // the last is the goal's own
  std::deque<size_t> line;
  const int32_t own = aas.settings[static_cast<size_t>(goal)].cluster;
  if (own < 0) t.time[static_cast<size_t>(-own)] = 1;
  steps[portals] = {cluster, goal, 1, true};
  line.push_back(portals);
  while (!line.empty()) {
    const size_t n = line.front();
    line.pop_front();
    steps[n].waiting = false;
    const Step here = steps[n];
    const AasCluster& c = aas.clusters[static_cast<size_t>(here.cluster)];
    const AasTable& inside = cluster_table(r, here.cluster, here.area, allowed);
    for (int32_t i = 0; i < c.portal_count; ++i) {
      const int32_t p =
          aas.portal_index[static_cast<size_t>(c.first_portal) + static_cast<size_t>(i)];
      const AasPortal& portal = aas.portals[static_cast<size_t>(p)];
      if (portal.area == here.area) continue;
      const int32_t k = in_cluster(aas, here.cluster, portal.area);
      if (k >= c.way_area_count) continue;
      uint16_t time = inside.time[static_cast<size_t>(k)];
      if (time == 0) continue;
      time = static_cast<uint16_t>(time + here.time);
      uint16_t& best = t.time[static_cast<size_t>(p)];
      if (best != 0 && best <= time) continue;
      best = time;
      Step& next = steps[static_cast<size_t>(p)];
      next.cluster = portal.front == here.cluster ? portal.back : portal.front;
      next.area = portal.area;
      next.time = static_cast<uint16_t>(time + r.portal_most[static_cast<size_t>(p)]);
      if (!next.waiting) {
        next.waiting = true;
        line.push_back(static_cast<size_t>(p));
      }
    }
  }
  return t;
}

const AasTable& portal_table(AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const auto key = std::make_tuple(goal, allowed);
  auto at = r.portal_tables.find(key);
  if (at == r.portal_tables.end())
    at = r.portal_tables.emplace(key, flood_portals(r, cluster, goal, allowed)).first;
  return at->second;
}

}  // namespace

int32_t tfl_of(Travel kind) {
  switch (kind) {
    case Travel::walk:
      return tfl::kWalk;
    case Travel::crouch:
      return tfl::kCrouch;
    case Travel::barrier_jump:
      return tfl::kBarrierJump;
    case Travel::jump:
      return tfl::kJump;
    case Travel::ladder:
      return tfl::kLadder;
    case Travel::walk_off_ledge:
      return tfl::kWalkOffLedge;
    case Travel::swim:
      return tfl::kSwim;
    case Travel::water_jump:
      return tfl::kWaterJump;
    case Travel::teleport:
      return tfl::kTeleport;
    case Travel::elevator:
      return tfl::kElevator;
    case Travel::rocket_jump:
      return tfl::kRocketJump;
    case Travel::bfg_jump:
      return tfl::kBfgJump;
    case Travel::grapple:
      return tfl::kGrapple;
    case Travel::double_jump:
      return tfl::kDoubleJump;
    case Travel::ramp_jump:
      return tfl::kRampJump;
    case Travel::strafe_jump:
      return tfl::kStrafeJump;
    case Travel::jump_pad:
      return tfl::kJumpPad;
    case Travel::func_bob:
      return tfl::kFuncBob;
    default:
      return tfl::kInvalid;
  }
}

uint16_t aas_area_time(const Aas& aas, int32_t area, sh::Vec3f from, sh::Vec3f to) {
  const AasAreaSettings& s = aas.settings[static_cast<size_t>(area)];
  const bool steep_map = aas.version == 8;
  // Version 8 sums the squares and takes the root in double, rounded once to a float (a run
  // that lands on a whole number keeps it).
  const sh::Vec3f d = from - to;
  float dist = steep_map ? static_cast<float>(std::sqrt(static_cast<double>(d.x) * d.x +
                                                        static_cast<double>(d.y) * d.y +
                                                        static_cast<double>(d.z) * d.z))
                         : sh::length(d);
  // Version 8 charges steep ground: up to twenty times the run on the steepest.
  if (steep_map) dist *= 1.0f + s.steepness * kSteepCost;
  if (!(s.presence & kAasPresenceStand))
    dist *= kCrouchFactor;
  else if (s.flags & kAasLiquid)
    dist *= kSwimFactor;
  else
    dist *= kWalkFactor;
  // Versions 4 and 5 drop the fraction, version 8 rounds it up; never under 1.
  auto whole = static_cast<int32_t>(dist);
  if (steep_map && static_cast<float>(whole) < dist) ++whole;
  return static_cast<uint16_t>(whole <= 0 ? 1 : whole);
}

AasRoutes aas_routes(const Aas& aas) {
  AasRoutes r;
  r.aas = &aas;
  const size_t areas = aas.areas.size();
  r.area_tfl.resize(areas);
  r.ins.resize(areas);
  r.across.resize(areas);
  r.disabled.resize(areas);
  const AasMarks marks = aas_marks(aas.version);
  for (size_t a = 0; a < areas; ++a) {
    r.area_tfl[a] = entering(aas.settings[a], marks);
    r.disabled[a] = (aas.settings[a].flags & kAasDisabled) != 0;
  }
  // The ways into each area, the newest found first.
  for (size_t a = 1; a < areas; ++a) {
    const AasAreaSettings& s = aas.settings[a];
    for (int32_t n = 0; n < s.way_count && n < 128; ++n) {
      const int32_t w = s.first_way + n;
      std::vector<AasRoutes::In>& into =
          r.ins[static_cast<size_t>(aas.ways[static_cast<size_t>(w)].area)];
      into.insert(into.begin(), {static_cast<int32_t>(a), w});
    }
  }
  for (size_t a = 0; a < areas; ++a) {
    const AasAreaSettings& s = aas.settings[a];
    r.across[a].resize(static_cast<size_t>(s.way_count));
    for (int32_t out = 0; out < s.way_count; ++out) {
      const AasWay& leaving = aas.ways[static_cast<size_t>(s.first_way) + static_cast<size_t>(out)];
      std::vector<uint16_t>& row = r.across[a][static_cast<size_t>(out)];
      for (const AasRoutes::In& in : r.ins[a])
        row.push_back(aas_area_time(aas, static_cast<int32_t>(a),
                                    aas.ways[static_cast<size_t>(in.way)].end, leaving.start));
    }
  }
  if (aas.version == 8) {
    r.goal_across.resize(areas);
    for (size_t a = 1; a < areas; ++a) {
      const AasAreaSettings& s = aas.settings[a];
      if (s.way_count <= 0) continue;
      const sh::Vec3f first = aas.ways[static_cast<size_t>(s.first_way)].start;
      for (const AasRoutes::In& in : r.ins[a])
        r.goal_across[a].push_back(aas_area_time(aas, static_cast<int32_t>(a),
                                                 aas.ways[static_cast<size_t>(in.way)].end, first));
    }
  }
  r.portal_most.resize(aas.portals.size());
  for (size_t p = 0; p < aas.portals.size(); ++p) {
    int32_t most = 0;
    for (const std::vector<uint16_t>& row : r.across[static_cast<size_t>(aas.portals[p].area)])
      for (const uint16_t t : row) most = t > most ? t : most;
    r.portal_most[p] = most;
  }
  return r;
}

namespace {

// One route asked: from `area` (or a bot's place in it) to `goal`.
class RouteAsk {
 public:
  RouteAsk(AasRoutes& r, int32_t area, const sh::Vec3f* origin, int32_t goal, int32_t allowed)
      : r_(r), aas_(*r.aas), area_(area), goal_(goal), allowed_(allowed), origin_(origin) {}

  // The cluster both ends share, a portal counting as in the cluster on either side of it; 0 when
  // they share none.
  int32_t shared_cluster() const {
    const int32_t mine = cluster_of(area_), theirs = cluster_of(goal_);
    if (mine > 0 && mine == theirs) return mine;
    if (mine < 0 && theirs > 0 && touches(-mine, theirs)) return theirs;
    if (theirs < 0 && mine > 0 && touches(-theirs, mine)) return mine;
    return 0;
  }

  // Within one cluster, by its table to the goal: found, not found (try the portals), or refused
  // (a start the cluster does not number).
  enum class Within : uint8_t { found, not_found, refused };
  Within within(int32_t cluster, int32_t& time, int32_t& way) {
    const AasTable& table = cluster_table(r_, cluster, goal_, allowed_);
    const int32_t k = in_cluster(aas_, cluster, area_);
    if (k >= aas_.clusters[at(cluster)].way_area_count) return Within::refused;
    if (table.time[at(k)] == 0) return Within::not_found;
    way = way_out(table.way[at(k)]);
    time = table.time[at(k)] + run_to(way);
    return Within::found;
  }

  // Through the portal that brings the start soonest to the goal's cluster. `way` comes in as the
  // way already known and is kept for a portal chosen without a bot's place.
  bool across(int32_t& time, int32_t& way) {
    int32_t to_cluster = cluster_of(goal_);
    if (to_cluster < 0) to_cluster = aas_.portals[at(-to_cluster)].front;
    const AasTable& by_portal = portal_table(r_, to_cluster, goal_, allowed_);
    const int32_t from_cluster = cluster_of(area_);
    if (from_cluster < 0) {  // the start is itself a portal
      time = by_portal.time[at(-from_cluster)];
      way = way_out(by_portal.way[at(-from_cluster)]);
      return true;
    }
    const AasCluster& c = aas_.clusters[at(from_cluster)];
    const int32_t k = in_cluster(aas_, from_cluster, area_);
    uint16_t soonest = 0;
    int32_t chosen = -1;
    for (int32_t n = c.first_portal; n < c.first_portal + c.portal_count; ++n) {
      const int32_t portal = aas_.portal_index[at(n)];
      const uint16_t beyond = by_portal.time[at(portal)];
      if (beyond == 0) continue;
      const AasTable& to_portal =
          cluster_table(r_, from_cluster, aas_.portals[at(portal)].area, allowed_);
      if (k >= c.way_area_count || to_portal.time[at(k)] == 0) continue;
      const int32_t out = origin_ != nullptr ? way_out(to_portal.way[at(k)]) : way;
      const auto total = static_cast<uint16_t>(beyond + to_portal.time[at(k)] +
                                               r_.portal_most[at(portal)] + run_to_if(out));
      if (soonest != 0 && total >= soonest) continue;  // a zero soonest is taken over
      soonest = total;
      chosen = out;
    }
    if (chosen < 0) return false;
    way = chosen;
    time = soonest;
    return true;
  }

 private:
  static size_t at(int32_t i) { return static_cast<size_t>(i); }
  int32_t cluster_of(int32_t a) const { return aas_.settings[at(a)].cluster; }
  bool touches(int32_t portal, int32_t cluster) const {
    const AasPortal& p = aas_.portals[at(portal)];
    return p.front == cluster || p.back == cluster;
  }
  int32_t way_out(int32_t out) const { return aas_.settings[at(area_)].first_way + out; }
  // The run from the bot's place to the way's start (none without a place).
  int32_t run_to(int32_t way) const {
    return origin_ == nullptr ? 0 : aas_area_time(aas_, area_, *origin_, aas_.ways[at(way)].start);
  }
  int32_t run_to_if(int32_t way) const { return origin_ == nullptr ? 0 : run_to(way); }

  AasRoutes& r_;
  const Aas& aas_;
  int32_t area_, goal_, allowed_;
  const sh::Vec3f* origin_;
};

}  // namespace

bool aas_route(AasRoutes& r, int32_t area, const sh::Vec3f* origin, int32_t goal, int32_t allowed,
               int32_t& time, int32_t& way) {
  const Aas& aas = *r.aas;
  if (area == goal) {
    time = 1;
    way = 0;
    return true;
  }
  const auto areas = static_cast<int32_t>(aas.areas.size());
  const auto inside = [&](int32_t a) { return a > 0 && a < areas; };
  if (!inside(area) || !inside(goal)) return false;
  // A start or goal in an area a bot must not enter lets it through such areas.
  const auto shut = [&](int32_t a, int32_t mark) {
    return (aas.settings[static_cast<size_t>(a)].contents & mark) != 0;
  };
  if (shut(area, kAasDoNotEnter) || shut(goal, kAasDoNotEnter)) allowed |= tfl::kDoNotEnter;
  const int32_t large = aas_marks(aas.version).do_not_enter_large;
  if (large != 0 && (shut(area, large) || shut(goal, large))) allowed |= tfl::kDoNotEnterLarge;
  RouteAsk ask(r, area, origin, goal, allowed);
  const int32_t shared = ask.shared_cluster();
  if (shared != 0) {
    const RouteAsk::Within w = ask.within(shared, time, way);
    if (w != RouteAsk::Within::not_found) return w == RouteAsk::Within::found;
  }
  return ask.across(time, way);
}

bool aas_open_area(AasRoutes& r, int32_t area, bool open) {
  if (area <= 0 || area >= static_cast<int32_t>(r.disabled.size())) return false;
  const bool was_open = !r.disabled[static_cast<size_t>(area)];
  if (was_open != open) {
    r.disabled[static_cast<size_t>(area)] = !open;
    r.area_tables.clear();
    r.portal_tables.clear();
  }
  return was_open;
}

}  // namespace ge::gen3
