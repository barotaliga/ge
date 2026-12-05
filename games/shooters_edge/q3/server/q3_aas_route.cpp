// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bot routes (q3_aas_route.hpp): what each area needs to be entered, the ways
// into every area, the runs across it, the floods inside a cluster and across the portals.
//
// ge:summary Quake III Arena's bot routes: cluster and portal floods, the route to a goal area
// ge:keywords q3 aas bot-routes cluster-flood portal-flood travel-time q3_aas_route
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_aas_route.hpp"

#include <algorithm>
#include <iterator>

#include <deque>

namespace shooters_edge::server {

namespace {

constexpr float kWalkFactor = 0.33f, kCrouchFactor = 1.3f, kSwimFactor = 1.0f;

// What entering an area needs, by what it holds: the first liquid it is filled with (or the air),
// and each mark on it a bot must be let past.
struct Need {
  int32_t has, needs;
};
constexpr Need kFilled[] = {
    {kQ3AasWater, q3tfl::kWater}, {kQ3AasSlime, q3tfl::kSlime}, {kQ3AasLava, q3tfl::kLava}};
constexpr Need kMarked[] = {{kQ3AasDoNotEnter, q3tfl::kDoNotEnter},
                            {kQ3AasNotRed, q3tfl::kNotRed},
                            {kQ3AasNotBlue, q3tfl::kNotBlue}};

int32_t entering(const Q3AasAreaSettings& s) {
  const auto filled = std::find_if(std::begin(kFilled), std::end(kFilled),
                                   [&](const Need& n) { return (s.contents & n.has) != 0; });
  int32_t needs = filled == std::end(kFilled) ? q3tfl::kAir : filled->needs;
  for (const Need& mark : kMarked) needs |= (s.contents & mark.has) ? mark.needs : 0;
  return needs | ((s.flags & kQ3AasBridge) ? q3tfl::kBridge : 0);
}

int32_t way_tfl(const Q3AasWay& w) {
  const int32_t kind = w.kind & kQ3TravelKindMask;
  if (kind < 0 || kind >= kQ3TravelKinds) return q3tfl::kInvalid;
  return q3_tfl_of(static_cast<Q3Travel>(kind));
}

// An area's number inside `cluster`: its own when it lies in one, else its number on the side of
// the portal facing `cluster`.
int32_t in_cluster(const Q3Aas& aas, int32_t cluster, int32_t area) {
  const int32_t own = aas.settings[static_cast<size_t>(area)].cluster;
  if (own > 0) return aas.settings[static_cast<size_t>(area)].cluster_area;
  const Q3AasPortal& portal = aas.portals[static_cast<size_t>(-own)];
  return portal.cluster_area[portal.front != cluster ? 1 : 0];
}

uint16_t across_time(const Q3AasRoutes& r, int32_t area, int32_t out, int32_t in) {
  return r.across[static_cast<size_t>(area)][static_cast<size_t>(out)][static_cast<size_t>(in)];
}

// The times from every area of `cluster` to `goal`: a flood back from the goal along the ways
// into each area, each area put back in line whenever a faster time reaches it.
Q3AasTable flood_cluster(const Q3AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const Q3Aas& aas = *r.aas;
  const int32_t size = aas.clusters[static_cast<size_t>(cluster)].way_area_count;
  Q3AasTable t{std::vector<uint16_t>(static_cast<size_t>(size), 0),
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
    const std::vector<Q3AasRoutes::In>& ins = r.ins[static_cast<size_t>(here.area)];
    for (size_t i = 0; i < ins.size(); ++i) {
      const Q3AasWay& way = aas.ways[static_cast<size_t>(ins[i].way)];
      if (way_tfl(way) & refused) continue;
      if (r.disabled[static_cast<size_t>(way.area)]) continue;
      if (r.area_tfl[static_cast<size_t>(way.area)] & refused) continue;
      const int32_t from = ins[i].from;
      const int32_t from_cluster = aas.settings[static_cast<size_t>(from)].cluster;
      if (from_cluster > 0 && from_cluster != cluster) continue;
      const int32_t k = in_cluster(aas, cluster, from);
      if (k >= size) continue;
      const uint16_t across =
          here.way_out < 0 ? uint16_t{0}
                           : across_time(r, here.area, here.way_out, static_cast<int32_t>(i));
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

const Q3AasTable& cluster_table(Q3AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const auto key = std::make_tuple(cluster, goal, allowed);
  auto at = r.area_tables.find(key);
  if (at == r.area_tables.end())
    at = r.area_tables.emplace(key, flood_cluster(r, cluster, goal, allowed)).first;
  return at->second;
}

// The times from every portal to `goal` (in `cluster`): from the goal's cluster out through its
// portals, each portal crossed charged its longest crossing.
Q3AasTable flood_portals(Q3AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const Q3Aas& aas = *r.aas;
  const size_t portals = aas.portals.size();
  Q3AasTable t{std::vector<uint16_t>(portals, 0), std::vector<int32_t>(portals, 0)};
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
    const Q3AasCluster& c = aas.clusters[static_cast<size_t>(here.cluster)];
    const Q3AasTable& inside = cluster_table(r, here.cluster, here.area, allowed);
    for (int32_t i = 0; i < c.portal_count; ++i) {
      const int32_t p =
          aas.portal_index[static_cast<size_t>(c.first_portal) + static_cast<size_t>(i)];
      const Q3AasPortal& portal = aas.portals[static_cast<size_t>(p)];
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

const Q3AasTable& portal_table(Q3AasRoutes& r, int32_t cluster, int32_t goal, int32_t allowed) {
  const auto key = std::make_tuple(goal, allowed);
  auto at = r.portal_tables.find(key);
  if (at == r.portal_tables.end())
    at = r.portal_tables.emplace(key, flood_portals(r, cluster, goal, allowed)).first;
  return at->second;
}

}  // namespace

int32_t q3_tfl_of(Q3Travel kind) {
  switch (kind) {
    case Q3Travel::walk:
      return q3tfl::kWalk;
    case Q3Travel::crouch:
      return q3tfl::kCrouch;
    case Q3Travel::barrier_jump:
      return q3tfl::kBarrierJump;
    case Q3Travel::jump:
      return q3tfl::kJump;
    case Q3Travel::ladder:
      return q3tfl::kLadder;
    case Q3Travel::walk_off_ledge:
      return q3tfl::kWalkOffLedge;
    case Q3Travel::swim:
      return q3tfl::kSwim;
    case Q3Travel::water_jump:
      return q3tfl::kWaterJump;
    case Q3Travel::teleport:
      return q3tfl::kTeleport;
    case Q3Travel::elevator:
      return q3tfl::kElevator;
    case Q3Travel::rocket_jump:
      return q3tfl::kRocketJump;
    case Q3Travel::bfg_jump:
      return q3tfl::kBfgJump;
    case Q3Travel::grapple:
      return q3tfl::kGrapple;
    case Q3Travel::double_jump:
      return q3tfl::kDoubleJump;
    case Q3Travel::ramp_jump:
      return q3tfl::kRampJump;
    case Q3Travel::strafe_jump:
      return q3tfl::kStrafeJump;
    case Q3Travel::jump_pad:
      return q3tfl::kJumpPad;
    case Q3Travel::func_bob:
      return q3tfl::kFuncBob;
    default:
      return q3tfl::kInvalid;
  }
}

uint16_t q3_aas_area_time(const Q3Aas& aas, int32_t area, sh::Vec3f from, sh::Vec3f to) {
  const Q3AasAreaSettings& s = aas.settings[static_cast<size_t>(area)];
  float dist = sh::length(from - to);
  if (!(s.presence & kQ3AasPresenceStand))
    dist *= kCrouchFactor;
  else if (s.flags & kQ3AasLiquid)
    dist *= kSwimFactor;
  else
    dist *= kWalkFactor;
  const auto whole = static_cast<int32_t>(dist);
  return static_cast<uint16_t>(whole <= 0 ? 1 : whole);
}

Q3AasRoutes q3_aas_routes(const Q3Aas& aas) {
  Q3AasRoutes r;
  r.aas = &aas;
  const size_t areas = aas.areas.size();
  r.area_tfl.resize(areas);
  r.ins.resize(areas);
  r.across.resize(areas);
  r.disabled.resize(areas);
  for (size_t a = 0; a < areas; ++a) {
    r.area_tfl[a] = entering(aas.settings[a]);
    r.disabled[a] = (aas.settings[a].flags & kQ3AasDisabled) != 0;
  }
  // The ways into each area, the newest found first.
  for (size_t a = 1; a < areas; ++a) {
    const Q3AasAreaSettings& s = aas.settings[a];
    for (int32_t n = 0; n < s.way_count && n < 128; ++n) {
      const int32_t w = s.first_way + n;
      std::vector<Q3AasRoutes::In>& into =
          r.ins[static_cast<size_t>(aas.ways[static_cast<size_t>(w)].area)];
      into.insert(into.begin(), {static_cast<int32_t>(a), w});
    }
  }
  for (size_t a = 0; a < areas; ++a) {
    const Q3AasAreaSettings& s = aas.settings[a];
    r.across[a].resize(static_cast<size_t>(s.way_count));
    for (int32_t out = 0; out < s.way_count; ++out) {
      const Q3AasWay& leaving =
          aas.ways[static_cast<size_t>(s.first_way) + static_cast<size_t>(out)];
      std::vector<uint16_t>& row = r.across[a][static_cast<size_t>(out)];
      for (const Q3AasRoutes::In& in : r.ins[a])
        row.push_back(q3_aas_area_time(aas, static_cast<int32_t>(a),
                                       aas.ways[static_cast<size_t>(in.way)].end, leaving.start));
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
  RouteAsk(Q3AasRoutes& r, int32_t area, const sh::Vec3f* origin, int32_t goal, int32_t allowed)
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
    const Q3AasTable& table = cluster_table(r_, cluster, goal_, allowed_);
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
    const Q3AasTable& by_portal = portal_table(r_, to_cluster, goal_, allowed_);
    const int32_t from_cluster = cluster_of(area_);
    if (from_cluster < 0) {  // the start is itself a portal
      time = by_portal.time[at(-from_cluster)];
      way = way_out(by_portal.way[at(-from_cluster)]);
      return true;
    }
    const Q3AasCluster& c = aas_.clusters[at(from_cluster)];
    const int32_t k = in_cluster(aas_, from_cluster, area_);
    uint16_t soonest = 0;
    int32_t chosen = -1;
    for (int32_t n = c.first_portal; n < c.first_portal + c.portal_count; ++n) {
      const int32_t portal = aas_.portal_index[at(n)];
      const uint16_t beyond = by_portal.time[at(portal)];
      if (beyond == 0) continue;
      const Q3AasTable& to_portal =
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
    const Q3AasPortal& p = aas_.portals[at(portal)];
    return p.front == cluster || p.back == cluster;
  }
  int32_t way_out(int32_t out) const { return aas_.settings[at(area_)].first_way + out; }
  // The run from the bot's place to the way's start (none without a place).
  int32_t run_to(int32_t way) const {
    return origin_ == nullptr ? 0
                              : q3_aas_area_time(aas_, area_, *origin_, aas_.ways[at(way)].start);
  }
  int32_t run_to_if(int32_t way) const { return origin_ == nullptr ? 0 : run_to(way); }

  Q3AasRoutes& r_;
  const Q3Aas& aas_;
  int32_t area_, goal_, allowed_;
  const sh::Vec3f* origin_;
};

}  // namespace

bool q3_aas_route(Q3AasRoutes& r, int32_t area, const sh::Vec3f* origin, int32_t goal,
                  int32_t allowed, int32_t& time, int32_t& way) {
  const Q3Aas& aas = *r.aas;
  if (area == goal) {
    time = 1;
    way = 0;
    return true;
  }
  const auto areas = static_cast<int32_t>(aas.areas.size());
  const auto inside = [&](int32_t a) { return a > 0 && a < areas; };
  if (!inside(area) || !inside(goal)) return false;
  const auto shut = [&](int32_t a) {
    return (aas.settings[static_cast<size_t>(a)].contents & kQ3AasDoNotEnter) != 0;
  };
  if (shut(area) || shut(goal)) allowed |= q3tfl::kDoNotEnter;
  RouteAsk ask(r, area, origin, goal, allowed);
  const int32_t shared = ask.shared_cluster();
  if (shared != 0) {
    const RouteAsk::Within w = ask.within(shared, time, way);
    if (w != RouteAsk::Within::not_found) return w == RouteAsk::Within::found;
  }
  return ask.across(time, way);
}

bool q3_aas_open_area(Q3AasRoutes& r, int32_t area, bool open) {
  if (area <= 0 || area >= static_cast<int32_t>(r.disabled.size())) return false;
  const bool was_open = !r.disabled[static_cast<size_t>(area)];
  if (was_open != open) {
    r.disabled[static_cast<size_t>(area)] = !open;
    r.area_tables.clear();
    r.portal_tables.clear();
  }
  return was_open;
}

}  // namespace shooters_edge::server
