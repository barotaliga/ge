// A built bot map's routing clusters (botmap_clusters.hpp says what is made and why).
//
// ge:summary A built bot map's routing clusters and portals, found at its doorways
// ge:keywords bot-map aas-build botmap clusters portals doorways routing union-find
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "gen3/botmap_clusters.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>
#include <vector>

namespace ge::gen3 {

namespace {

constexpr int32_t kDoorway = kAasClusterPortal | kAasRoutePortal | kAasViewPortal;
// The most areas one doorway gathers (itself and the slots tucked beside it).
constexpr size_t kMostTucked = 1024;
// A face this level (its normal's height) is a floor or a ceiling.
constexpr float kLevel = 0.7f;

// Who touches whom: over each open face, along each way out and each way in.
struct Touches {
  std::vector<std::vector<int32_t>> open, out, in;
};

Touches touches_of(const Aas& aas) {
  const size_t n = aas.areas.size();
  Touches t{std::vector<std::vector<int32_t>>(n), std::vector<std::vector<int32_t>>(n),
            std::vector<std::vector<int32_t>>(n)};
  for (size_t f = 1; f < aas.faces.size(); ++f) {
    const AasFace& face = aas.faces[f];
    if ((face.flags & kAasFaceSolid) != 0 || face.front <= 0 || face.back <= 0) continue;
    t.open[static_cast<size_t>(face.front)].push_back(face.back);
    t.open[static_cast<size_t>(face.back)].push_back(face.front);
  }
  for (size_t a = 1; a < n && a < aas.settings.size(); ++a) {
    const AasAreaSettings& s = aas.settings[a];
    for (int32_t w = 0; w < s.way_count; ++w) {
      const int32_t to = aas.ways[(static_cast<size_t>(s.first_way) + static_cast<size_t>(w))].area;
      if (to <= 0 || static_cast<size_t>(to) >= n) continue;
      t.out[a].push_back(to);
      t.in[static_cast<size_t>(to)].push_back(static_cast<int32_t>(a));
    }
  }
  return t;
}

bool is_doorway(const Aas& aas, int32_t area) {
  return (aas.settings[static_cast<size_t>(area)].contents & kAasClusterPortal) != 0;
}

// The open faces of `area` with the area beyond each.
template <class Visit>
void open_faces(const Aas& aas, int32_t area, Visit&& visit) {
  const AasArea& a = aas.areas[static_cast<size_t>(area)];
  for (int32_t i = 0; i < a.face_count; ++i) {
    const int32_t f =
        std::abs(aas.face_index[(static_cast<size_t>(a.first_face) + static_cast<size_t>(i))]);
    const AasFace& face = aas.faces[static_cast<size_t>(f)];
    if ((face.flags & kAasFaceSolid) != 0) continue;
    const int32_t beyond = face.front == area ? face.back : face.front;
    if (beyond > 0) visit(f, face, beyond);
  }
}

// One plane's side of a doorway: the faces on it and the areas beyond them.
struct Side {
  int32_t plane = -1;  // the plane's pair (either facing)
  std::vector<int32_t> faces, beyond;
};

// Whether `areas` (in number order, each once) hang together over open faces among themselves.
bool joined(const Aas& aas, const std::vector<int32_t>& areas) {
  if (areas.size() <= 1) return !areas.empty();
  std::vector<char> met(areas.size(), 0);
  std::vector<size_t> seen{0};
  met[0] = 1;
  for (size_t k = 0; k < seen.size(); ++k)
    open_faces(aas, areas[seen[k]], [&](int32_t, const AasFace&, int32_t beyond) {
      const auto it = std::lower_bound(areas.begin(), areas.end(), beyond);
      if (it == areas.end() || *it != beyond) return;
      const auto at = static_cast<size_t>(it - areas.begin());
      if (met[at] != 0) return;
      met[at] = 1;
      seen.push_back(at);
    });
  return seen.size() == areas.size();
}

// The edges a face is bounded by (unsigned).
void edges_of(const Aas& aas, int32_t face, std::vector<int32_t>& out) {
  const AasFace& f = aas.faces[static_cast<size_t>(face)];
  for (int32_t e = 0; e < f.edge_count; ++e)
    out.push_back(
        std::abs(aas.edge_index[(static_cast<size_t>(f.first_edge) + static_cast<size_t>(e))]));
}

// The areas a doorway at `area` is made of, or none when there is no doorway there. `tucked_by` has
// a number an area, 0 before the first call: the last call's area that took it in.
std::vector<int32_t> doorway_at(const Aas& aas, int32_t area, std::vector<int32_t>& tucked_by) {
  const AasAreaSettings& s = aas.settings[static_cast<size_t>(area)];
  if ((s.contents & kAasClusterPortal) != 0 || (s.flags & kAasGrounded) == 0) return {};
  // The slots tucked beside it: areas fitting fewer bodies, and the air stacked over it under the
  // lintel, and theirs in turn.
  std::vector<int32_t> tucked{area};
  const auto taken = [&](int32_t a) { return tucked_by[static_cast<size_t>(a)] == area; };
  tucked_by[static_cast<size_t>(area)] = area;
  for (size_t k = 0; k < tucked.size(); ++k) {
    const int32_t here = aas.settings[static_cast<size_t>(tucked[k])].presence;
    open_faces(aas, tucked[k], [&](int32_t, const AasFace& face, int32_t beyond) {
      const AasAreaSettings& b = aas.settings[static_cast<size_t>(beyond)];
      const int32_t there = b.presence;
      const bool fewer = (here & ~there) != 0 && (there & ~here) == 0;
      if (tucked.size() >= kMostTucked || taken(beyond) ||
          (!fewer && (b.flags & kAasGrounded) != 0))
        return;
      const bool over = std::abs(aas.planes[static_cast<size_t>(face.plane)].normal.z) > kLevel;
      if (!fewer && !over) return;
      tucked_by[static_cast<size_t>(beyond)] = area;
      tucked.push_back(beyond);
    });
  }
  std::array<Side, 2> sides;
  bool fits = true;
  for (const int32_t member : tucked) {
    std::array<int32_t, 2> on{};
    open_faces(aas, member, [&](int32_t f, const AasFace& face, int32_t beyond) {
      if (!fits || taken(beyond)) return;
      if (is_doorway(aas, beyond)) {
        fits = false;
        return;
      }
      const int32_t pair = face.plane & ~1;
      const auto side = std::find_if(sides.begin(), sides.end(),
                                     [&](const Side& d) { return d.plane < 0 || d.plane == pair; });
      if (side == sides.end()) {
        fits = false;
        return;
      }
      side->plane = pair;
      side->faces.push_back(f);
      side->beyond.push_back(beyond);
      ++on[static_cast<size_t>(side - sides.begin())];
    });
    if (!fits || on[0] == 0 || on[1] == 0) return {};
  }
  for (Side& d : sides) {
    std::sort(d.beyond.begin(), d.beyond.end());
    d.beyond.erase(std::unique(d.beyond.begin(), d.beyond.end()), d.beyond.end());
    if (!joined(aas, d.beyond)) return {};
  }
  std::vector<int32_t> front_edges, back_edges;
  for (const int32_t f : sides[0].faces) edges_of(aas, f, front_edges);
  for (const int32_t f : sides[1].faces) edges_of(aas, f, back_edges);
  std::sort(front_edges.begin(), front_edges.end());
  for (const int32_t e : back_edges)
    if (std::binary_search(front_edges.begin(), front_edges.end(), e)) return {};
  return tucked;
}

// The grounded areas whose loss splits the map's areas in two or more (a corridor's link, a gap
// in a wall too wide for the two-plane test): every one is tried as a doorway, and the fit below
// keeps one of each chain.
std::vector<int32_t> cut_areas(const Aas& aas, const Touches& t) {
  const auto n = static_cast<int32_t>(aas.areas.size());
  std::vector<std::vector<int32_t>> next(static_cast<size_t>(n));
  for (int32_t a = 1; a < n; ++a) {
    std::vector<int32_t>& list = next[static_cast<size_t>(a)];
    for (const auto* from : {&t.open[static_cast<size_t>(a)], &t.out[static_cast<size_t>(a)],
                             &t.in[static_cast<size_t>(a)]})
      list.insert(list.end(), from->begin(), from->end());
    std::sort(list.begin(), list.end());
    list.erase(std::unique(list.begin(), list.end()), list.end());
  }
  // Depth-first order and the lowest order reached back from below each area, kept on a stack of
  // (area, next neighbour to look at) so a long corridor does not run the call stack out.
  std::vector<int32_t> order(static_cast<size_t>(n), 0), low(static_cast<size_t>(n), 0);
  std::vector<int32_t> parent(static_cast<size_t>(n), 0);
  std::vector<bool> cut(static_cast<size_t>(n), false);
  int32_t clock = 0;
  for (int32_t start = 1; start < n; ++start) {
    if (order[static_cast<size_t>(start)] != 0) continue;
    std::vector<std::pair<int32_t, size_t>> stack{{start, 0}};
    order[static_cast<size_t>(start)] = low[static_cast<size_t>(start)] = ++clock;
    int32_t roots_children = 0;
    while (!stack.empty()) {
      auto& [a, k] = stack.back();
      const std::vector<int32_t>& list = next[static_cast<size_t>(a)];
      if (k < list.size()) {
        const int32_t b = list[k++];
        if (order[static_cast<size_t>(b)] == 0) {
          parent[static_cast<size_t>(b)] = a;
          order[static_cast<size_t>(b)] = low[static_cast<size_t>(b)] = ++clock;
          roots_children += a == start;
          stack.emplace_back(b, 0);
        } else if (b != parent[static_cast<size_t>(a)]) {
          low[static_cast<size_t>(a)] =
              std::min(low[static_cast<size_t>(a)], order[static_cast<size_t>(b)]);
        }
        continue;
      }
      const int32_t done = a;
      stack.pop_back();
      if (stack.empty()) break;
      const int32_t up = stack.back().first;
      low[static_cast<size_t>(up)] =
          std::min(low[static_cast<size_t>(up)], low[static_cast<size_t>(done)]);
      if (up != start && low[static_cast<size_t>(done)] >= order[static_cast<size_t>(up)])
        cut[static_cast<size_t>(up)] = true;
    }
    if (roots_children > 1) cut[static_cast<size_t>(start)] = true;
  }
  std::vector<int32_t> out;
  const AasMarks marks = aas_marks(aas.version);
  const int32_t marked =
      kAasTeleporter | kAasJumpPad | kAasDoNotEnter | marks.mover | marks.do_not_enter_large;
  for (int32_t a = 1; a < n; ++a) {
    const AasAreaSettings& s = aas.settings[static_cast<size_t>(a)];
    if (cut[static_cast<size_t>(a)] && (s.flags & kAasGrounded) != 0 &&
        (s.flags & kAasLiquid) == 0 && (s.contents & marked) == 0)
      out.push_back(a);
  }
  return out;
}

// The rooms: areas that are not doorways, joined over open faces and ways.
struct Rooms {
  std::vector<int32_t> up;  // each area's parent toward its set's root

  int32_t root(int32_t a) {
    while (up[static_cast<size_t>(a)] != a) {
      up[static_cast<size_t>(a)] = up[static_cast<size_t>(up[static_cast<size_t>(a)])];
      a = up[static_cast<size_t>(a)];
    }
    return a;
  }
  void join(int32_t a, int32_t b) {
    a = root(a);
    b = root(b);
    if (a != b) up[static_cast<size_t>(std::max(a, b))] = std::min(a, b);
  }
};

// Every area's cluster (1 up, by lowest area; 0 for a doorway) and the count.
int32_t number_rooms(const Aas& aas, const Touches& t, std::vector<int32_t>& cluster) {
  const auto n = static_cast<int32_t>(aas.areas.size());
  Rooms rooms;
  rooms.up.resize(static_cast<size_t>(n));
  for (int32_t a = 0; a < n; ++a) rooms.up[static_cast<size_t>(a)] = a;
  for (int32_t a = 1; a < n; ++a) {
    if (is_doorway(aas, a)) continue;
    for (const auto* list : {&t.open[static_cast<size_t>(a)], &t.out[static_cast<size_t>(a)]})
      for (const int32_t b : *list)
        if (!is_doorway(aas, b)) rooms.join(a, b);
  }
  cluster.assign(static_cast<size_t>(n), 0);
  int32_t count = 0;
  for (int32_t a = 1; a < n; ++a) {
    if (is_doorway(aas, a)) continue;
    const int32_t r = rooms.root(a);
    if (r == a)
      cluster[static_cast<size_t>(a)] = ++count;
    else
      cluster[static_cast<size_t>(a)] = cluster[static_cast<size_t>(r)];
  }
  return count;
}

// The clusters a doorway touches, lowest first (as many as it touches).
std::vector<int32_t> parted_by(const Touches& t, const std::vector<int32_t>& cluster, int32_t a) {
  std::vector<int32_t> parted;
  for (const auto* list : {&t.open[static_cast<size_t>(a)], &t.out[static_cast<size_t>(a)],
                           &t.in[static_cast<size_t>(a)]})
    for (const int32_t b : *list) {
      const int32_t c = cluster[static_cast<size_t>(b)];
      if (c > 0 && std::find(parted.begin(), parted.end(), c) == parted.end()) parted.push_back(c);
    }
  std::sort(parted.begin(), parted.end());
  return parted;
}

// The first doorway that does not part exactly two clusters, or touches one that parts another
// pair, a cut area's before a shaped doorway's (`shaped`); 0 when every one parts two.
int32_t first_misfit(const Aas& aas, const Touches& t, const std::vector<int32_t>& cluster,
                     const std::vector<bool>& shaped) {
  const auto n = static_cast<int32_t>(aas.areas.size());
  std::vector<std::vector<int32_t>> pair(static_cast<size_t>(n));
  std::array<int32_t, 2> misfit{};  // the first cut area's, the first shaped doorway's
  const auto note = [&](int32_t a) {
    int32_t& first = misfit[shaped[static_cast<size_t>(a)] ? 1 : 0];
    if (first == 0) first = a;
  };
  for (int32_t a = 1; a < n; ++a) {
    if (!is_doorway(aas, a)) continue;
    pair[static_cast<size_t>(a)] = parted_by(t, cluster, a);
    if (pair[static_cast<size_t>(a)].size() != 2) note(a);
  }
  for (int32_t a = 1; a < n; ++a) {
    if (!is_doorway(aas, a) || pair[static_cast<size_t>(a)].size() != 2) continue;
    for (const auto* list : {&t.open[static_cast<size_t>(a)], &t.out[static_cast<size_t>(a)],
                             &t.in[static_cast<size_t>(a)]})
      for (const int32_t b : *list)
        if (is_doorway(aas, b) && pair[static_cast<size_t>(b)] != pair[static_cast<size_t>(a)])
          note(a);
  }
  return misfit[0] != 0 ? misfit[0] : misfit[1];
}

// A doorway the routing gains nothing from, the one parting the two smallest clusters: joining
// the two clusters it parts (x and y rooms with ways out) adds 2xy entries to the tables, and
// dropping its portal saves one entry for every room with ways out (all of them). The smallest
// go first, so rooms grow back whole before a doorway between big ones is judged. 0 when every
// doorway gains.
int32_t least_gain(const Aas& aas, const Touches& t, const std::vector<int32_t>& cluster,
                   int32_t count) {
  std::vector<int64_t> rooms(static_cast<size_t>(count) + 1, 0);
  const auto n = static_cast<int32_t>(aas.areas.size());
  int64_t all = 0;
  for (int32_t a = 1; a < n; ++a)
    if (aas.settings[static_cast<size_t>(a)].way_count > 0) {
      ++all;
      const int32_t c = cluster[static_cast<size_t>(a)];
      if (c > 0) ++rooms[static_cast<size_t>(c)];
    }
  int32_t worst = 0;
  int64_t smallest = 0;
  for (int32_t a = 1; a < n; ++a) {
    if (!is_doorway(aas, a)) continue;
    const std::vector<int32_t> pair = parted_by(t, cluster, a);
    const int64_t x = rooms[static_cast<size_t>(pair[0])], y = rooms[static_cast<size_t>(pair[1])];
    if (2 * x * y >= all) continue;
    if (worst == 0 || x + y < smallest) {
      smallest = x + y;
      worst = a;
    }
  }
  return worst;
}

// The clusters, portals and numbers stored in `aas` from each area's cluster.
void store(Aas& aas, const Touches& t, const std::vector<int32_t>& cluster, int32_t count) {
  const auto n = static_cast<int32_t>(aas.areas.size());
  aas.portals.assign(1, AasPortal{});
  aas.clusters.assign(static_cast<size_t>(count) + 1, AasCluster{});
  for (int32_t a = 1; a < n; ++a) {
    AasAreaSettings& s = aas.settings[static_cast<size_t>(a)];
    if (!is_doorway(aas, a)) {
      s.cluster = cluster[static_cast<size_t>(a)];
      continue;
    }
    const std::vector<int32_t> parted = parted_by(t, cluster, a);
    AasPortal p;
    p.area = a;
    p.front = parted[0];
    p.back = parted[1];
    s.cluster = -static_cast<int32_t>(aas.portals.size());
    aas.portals.push_back(p);
  }
  aas.portal_index.clear();
  for (int32_t c = 1; c <= count; ++c) {
    AasCluster& k = aas.clusters[static_cast<size_t>(c)];
    k.first_portal = static_cast<int32_t>(aas.portal_index.size());
    for (size_t p = 1; p < aas.portals.size(); ++p)
      if (aas.portals[p].front == c || aas.portals[p].back == c)
        aas.portal_index.push_back(static_cast<int32_t>(p));
    k.portal_count = static_cast<int32_t>(aas.portal_index.size()) - k.first_portal;
  }
  // Inside each cluster: rooms with ways, doorways with ways, then the rest of each.
  const auto has_ways = [&](int32_t a) {
    return aas.settings[static_cast<size_t>(a)].way_count > 0;
  };
  for (const bool with_ways : {true, false}) {
    for (int32_t a = 1; a < n; ++a) {
      AasAreaSettings& s = aas.settings[static_cast<size_t>(a)];
      if (s.cluster <= 0 || has_ways(a) != with_ways) continue;
      s.cluster_area = aas.clusters[static_cast<size_t>(s.cluster)].area_count++;
    }
    for (int32_t c = 1; c <= count; ++c) {
      AasCluster& k = aas.clusters[static_cast<size_t>(c)];
      for (int32_t i = 0; i < k.portal_count; ++i) {
        AasPortal& p = aas.portals[static_cast<size_t>(
            aas.portal_index[(static_cast<size_t>(k.first_portal) + static_cast<size_t>(i))])];
        if (has_ways(p.area) != with_ways) continue;
        p.cluster_area[p.front == c ? 0 : 1] = k.area_count++;
      }
      if (with_ways) k.way_area_count = k.area_count;
    }
  }
}

}  // namespace

bool botmap_clusters(Aas& aas, BotClusters& out, const ge::brush::mapc::Onward& onward) {
  const auto n = static_cast<int32_t>(aas.areas.size());
  for (int32_t a = 1; a < n; ++a) aas.settings[static_cast<size_t>(a)].contents &= ~kDoorway;
  std::vector<bool> shaped(static_cast<size_t>(n), false);
  std::vector<int32_t> tucked_by(static_cast<size_t>(n), 0);
  for (int32_t a = 1; a < n; ++a)
    for (const int32_t member : doorway_at(aas, a, tucked_by)) {
      aas.settings[static_cast<size_t>(member)].contents |= kDoorway;
      shaped[static_cast<size_t>(member)] = true;
      ++out.doorways;
    }
  const Touches t = touches_of(aas);
  for (const int32_t a : cut_areas(aas, t)) {
    if (is_doorway(aas, a)) continue;
    aas.settings[static_cast<size_t>(a)].contents |= kDoorway;
    ++out.doorways;
  }
  std::vector<int32_t> cluster;
  int32_t count = number_rooms(aas, t, cluster);
  const int32_t made = std::max(out.doorways, 1);
  for (;;) {  // a doorway given back a round, at most all of them
    if (onward && !onward(static_cast<double>(out.given_back) / made)) return false;
    int32_t misfit = first_misfit(aas, t, cluster, shaped);
    if (misfit == 0) misfit = least_gain(aas, t, cluster, count);
    if (misfit == 0) break;
    aas.settings[static_cast<size_t>(misfit)].contents &= ~kDoorway;
    ++out.given_back;
    count = number_rooms(aas, t, cluster);
  }
  store(aas, t, cluster, count);
  out.clusters = count;
  out.portals = static_cast<int32_t>(aas.portals.size()) - 1;
  for (int32_t a = 1; a < n; ++a)
    out.way_areas += aas.settings[static_cast<size_t>(a)].way_count > 0;
  for (size_t c = 1; c < aas.clusters.size(); ++c)
    out.largest = std::max(out.largest, aas.clusters[c].way_area_count);
  out.cost = botmap_cluster_cost(aas);
  return true;
}

int64_t botmap_cluster_cost(const Aas& aas) {
  int64_t all = 0, squares = 0;
  for (size_t c = 1; c < aas.clusters.size(); ++c) {
    const int64_t k = aas.clusters[c].way_area_count;
    all += k;
    squares += k * k;
  }
  return squares + all * static_cast<int64_t>(aas.portals.size());
}

}  // namespace ge::gen3
