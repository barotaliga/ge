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

#include <deque>

namespace shooters_edge::server {

namespace {

constexpr float kWalkFactor = 0.33f, kCrouchFactor = 1.3f, kSwimFactor = 1.0f;

// What entering an area needs, by what it holds.
int32_t entering(const Q3AasAreaSettings& s) {
  int32_t tfl = 0;
  if (s.contents & kQ3AasWater)
    tfl |= q3tfl::kWater;
  else if (s.contents & kQ3AasSlime)
    tfl |= q3tfl::kSlime;
  else if (s.contents & kQ3AasLava)
    tfl |= q3tfl::kLava;
  else
    tfl |= q3tfl::kAir;
  if (s.contents & kQ3AasDoNotEnter) tfl |= q3tfl::kDoNotEnter;
  if (s.contents & kQ3AasNotRed) tfl |= q3tfl::kNotRed;
  if (s.contents & kQ3AasNotBlue) tfl |= q3tfl::kNotBlue;
  if (s.flags & kQ3AasBridge) tfl |= q3tfl::kBridge;
  return tfl;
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
      const int32_t p = aas.portal_index[static_cast<size_t>(c.first_portal + i)];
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
      const Q3AasWay& leaving = aas.ways[static_cast<size_t>(s.first_way + out)];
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

bool q3_aas_route(Q3AasRoutes& r, int32_t area, const sh::Vec3f* origin, int32_t goal,
                  int32_t allowed, int32_t& time, int32_t& way) {
  const Q3Aas& aas = *r.aas;
  const auto areas = static_cast<int32_t>(aas.areas.size());
  if (area == goal) {
    time = 1;
    way = 0;
    return true;
  }
  if (area <= 0 || area >= areas || goal <= 0 || goal >= areas) return false;
  if ((aas.settings[static_cast<size_t>(area)].contents & kQ3AasDoNotEnter) ||
      (aas.settings[static_cast<size_t>(goal)].contents & kQ3AasDoNotEnter))
    allowed |= q3tfl::kDoNotEnter;
  const auto first_way = [&](int32_t out) {
    return aas.settings[static_cast<size_t>(area)].first_way + out;
  };
  const auto start_run = [&](int32_t w) -> int32_t {
    return origin == nullptr
               ? 0
               : q3_aas_area_time(aas, area, *origin, aas.ways[static_cast<size_t>(w)].start);
  };
  int32_t cluster = aas.settings[static_cast<size_t>(area)].cluster;
  int32_t goal_cluster = aas.settings[static_cast<size_t>(goal)].cluster;
  // A portal of the other's cluster counts as in it.
  if (cluster < 0 && goal_cluster > 0) {
    const Q3AasPortal& p = aas.portals[static_cast<size_t>(-cluster)];
    if (p.front == goal_cluster || p.back == goal_cluster) cluster = goal_cluster;
  } else if (cluster > 0 && goal_cluster < 0) {
    const Q3AasPortal& p = aas.portals[static_cast<size_t>(-goal_cluster)];
    if (p.front == cluster || p.back == cluster) goal_cluster = cluster;
  }
  if (cluster > 0 && cluster == goal_cluster) {
    const Q3AasTable& t = cluster_table(r, cluster, goal, allowed);
    const int32_t k = in_cluster(aas, cluster, area);
    if (k >= aas.clusters[static_cast<size_t>(cluster)].way_area_count) return false;
    if (t.time[static_cast<size_t>(k)] != 0) {
      way = first_way(t.way[static_cast<size_t>(k)]);
      time = t.time[static_cast<size_t>(k)] + start_run(way);
      return true;
    }
  }
  // Across clusters: through the portal of the start's cluster that reaches the goal soonest.
  cluster = aas.settings[static_cast<size_t>(area)].cluster;
  goal_cluster = aas.settings[static_cast<size_t>(goal)].cluster;
  if (goal_cluster < 0) goal_cluster = aas.portals[static_cast<size_t>(-goal_cluster)].front;
  const Q3AasTable& portals = portal_table(r, goal_cluster, goal, allowed);
  if (cluster < 0) {
    time = portals.time[static_cast<size_t>(-cluster)];
    way = first_way(portals.way[static_cast<size_t>(-cluster)]);
    return true;
  }
  const Q3AasCluster& c = aas.clusters[static_cast<size_t>(cluster)];
  uint16_t best = 0;
  int32_t best_way = -1;
  for (int32_t i = 0; i < c.portal_count; ++i) {
    const int32_t p = aas.portal_index[static_cast<size_t>(c.first_portal + i)];
    if (portals.time[static_cast<size_t>(p)] == 0) continue;
    const Q3AasTable& inside =
        cluster_table(r, cluster, aas.portals[static_cast<size_t>(p)].area, allowed);
    const int32_t k = in_cluster(aas, cluster, area);
    if (k >= c.way_area_count || inside.time[static_cast<size_t>(k)] == 0) continue;
    auto t = static_cast<uint16_t>(portals.time[static_cast<size_t>(p)] +
                                   inside.time[static_cast<size_t>(k)] +
                                   r.portal_most[static_cast<size_t>(p)]);
    int32_t w = way;
    if (origin != nullptr) {
      w = first_way(inside.way[static_cast<size_t>(k)]);
      t = static_cast<uint16_t>(t + start_run(w));
    }
    if (best == 0 || t < best) {
      best = t;
      best_way = w;
    }
  }
  if (best_way < 0) return false;
  way = best_way;
  time = best;
  return true;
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
