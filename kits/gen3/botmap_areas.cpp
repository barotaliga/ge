// ge:summary A bot map's areas from its space: leaves to areas, floor cuts, joins, the records
// ge:keywords bot-map aas-build botmap areas gravity-cut area-merge face-merge botmap_areas
// ge:skill gen3 bots brush
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "gen3/botmap_areas.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ge::gen3 {

using mapc::PlaneD;
using mapc::V3;
using mapc::Winding;

namespace {

bool on_ladder(const BotSpace& space, const Winding& w);

constexpr double kFloor = 0.7;        // a face whose normal rises this much is stood on
constexpr double kBulge = 0.3;        // a joined area may reach this far past a face's plane
constexpr double kCutOn = 0.2;        // a corner this near a cut stays whole on its side
constexpr double kCutCrosses = 0.4;   // a face reaching past this either side is split by a cut
constexpr double kCutSliver = 1.0;    // a face ending nearer a cut than this leaves a sliver
constexpr double kCornerShare = 0.1;  // corners nearer than this are one corner
constexpr int32_t kLiquids = kAasWater | kAasLava | kAasSlime;
constexpr V3 kUp = {0, 0, 1};
// A wall this close to upright, whose middle is within the standing box's reach of a ladder
// brush, is that ladder's face: the box stops its half width short of the brush (and a hair).
constexpr double kUpright = 0.1, kLadderReachSide = 17, kLadderReachDown = 33, kLadderReachUp = 25;
constexpr V3 kBelow = {kLadderReachSide, kLadderReachSide, kLadderReachDown};
constexpr V3 kAbove = {kLadderReachSide, kLadderReachSide, kLadderReachUp};

// A face while the areas are worked on: wound counter-clockwise seen from in front.
struct Pane {
  int plane = 0;           // oriented id; its front is `area[0]`
  int area[2] = {-1, -1};  // in front, behind (−1: solid)
  int32_t kind = 0;        // the bot map's face bits
  Winding w;
  bool gone = false;
};

struct Room {
  int32_t presence = 0, holds = 0;
  std::vector<int> panes;
  int into = -1;  // the room it was joined into
  bool gone = false;
};

// Below a fork, by the side of its plane: a fork (positive), a room (−1 − room), solid (0).
struct Fork {
  int plane = 0;  // oriented id; child[0] in front
  int child[2] = {0, 0};
  int over = -1, over_side = 0;  // the fork it hangs under and which child it is there
};
int room_code(int room) { return -1 - room; }
int code_room(int code) { return -1 - code; }

struct Work {
  mapc::Planes planes;
  std::vector<Pane> panes;
  std::vector<Room> rooms;
  std::vector<Fork> forks;  // forks[0].child[0] holds the top
  // Where each room hangs in the tree: its fork and which child.
  std::vector<std::pair<int, int>> hung;

  // The plane facing into `room` across pane `p`.
  PlaneD inward(int p, int room) const {
    const Pane& pane = panes[static_cast<size_t>(p)];
    return planes.oriented(pane.area[0] == room ? pane.plane : pane.plane ^ 1);
  }
  bool floor(int p) const { return (panes[static_cast<size_t>(p)].kind & kAasFaceGround) != 0; }
  // An opening below `room`: a pane into another room whose plane faces up into this one.
  bool drop(int p, int room) const {
    const Pane& pane = panes[static_cast<size_t>(p)];
    if (pane.kind & (kAasFaceGround | kAasFaceSolid)) return false;
    return mapc::dot(inward(p, room).n, kUp) > kFloor;
  }
  Room& room(int r) { return rooms[static_cast<size_t>(r)]; }
  Pane& pane(int p) { return panes[static_cast<size_t>(p)]; }
};

// `w` wound counter-clockwise seen from where `n` points.
Winding wound_round(Winding w, const V3& n) {
  V3 turn = {0, 0, 0};
  for (size_t i = 0; i < w.size(); ++i) {
    const V3& a = w[i];
    const V3& b = w[(i + 1) % w.size()];
    turn = mapc::add(turn, mapc::cross(a, b));
  }
  if (mapc::dot(turn, n) < 0) std::reverse(w.begin(), w.end());
  return w;
}

// THE ROOMS FROM THE LEAVES: each open leaf a room, each portal of one a pane; the tree's nodes
// become forks with the rooms hung where their leaves were.
void rooms_of_leaves(const BotSpace& space, Work& k) {
  const std::vector<mapc::Node>& nodes = space.tree.nodes;
  std::vector<int> room_of(nodes.size(), -1), fork_of(nodes.size(), 0);
  k.forks.emplace_back();
  for (size_t n = 0; n < nodes.size(); ++n) {
    if (nodes[n].plane >= 0) {
      fork_of[n] = static_cast<int>(k.forks.size());
      k.forks.push_back({nodes[n].plane * 2, {0, 0}, -1, 0});
    } else if (space.presence[n] != 0 && !nodes[n].outside) {
      room_of[n] = static_cast<int>(k.rooms.size());
      Room r;
      r.presence = space.presence[n];
      r.holds = space.holds[n];
      k.rooms.push_back(std::move(r));
    }
  }
  k.hung.assign(k.rooms.size(), {0, 0});
  // An open leaf too thin to have kept a face (two cuts a hair apart): what lies beside it at its
  // own fork stands for it, or a trace would meet a wall in the middle of a room.
  const auto lost = [&](int n) {
    const mapc::Node& leaf = nodes[static_cast<size_t>(n)];
    return leaf.plane < 0 && !leaf.outside && leaf.contents != mapc::kSolid && leaf.portals.empty();
  };
  const auto code_of = [&](int n, int fork, int side) {
    while (nodes[static_cast<size_t>(n)].plane >= 0) {
      const mapc::Node& cut = nodes[static_cast<size_t>(n)];
      if (lost(cut.child[0]) == lost(cut.child[1])) break;
      n = cut.child[lost(cut.child[0]) ? 1 : 0];
    }
    const auto at = static_cast<size_t>(n);
    if (nodes[at].plane >= 0) {
      Fork& f = k.forks[static_cast<size_t>(fork_of[at])];
      f.over = fork;
      f.over_side = side;
      return fork_of[at];
    }
    if (room_of[at] < 0) return 0;
    k.hung[static_cast<size_t>(room_of[at])] = {fork, side};
    return room_code(room_of[at]);
  };
  k.forks[0].child[0] = code_of(space.tree.head, 0, 0);
  for (size_t n = 0; n < nodes.size(); ++n) {
    if (nodes[n].plane < 0) continue;
    if (lost(nodes[n].child[0]) != lost(nodes[n].child[1])) continue;  // passed over
    for (int side = 0; side < 2; ++side) {
      Fork& f = k.forks[static_cast<size_t>(fork_of[n])];
      f.child[side] = code_of(nodes[n].child[side], fork_of[n], side);
    }
  }
  for (const mapc::Portal& portal : space.tree.portals) {
    if (portal.nodes[0] < 0 || portal.nodes[1] < 0) continue;
    const int a = room_of[static_cast<size_t>(portal.nodes[0])];
    const int b = room_of[static_cast<size_t>(portal.nodes[1])];
    if (a < 0 && b < 0) continue;
    Pane p;
    p.plane = a >= 0 ? portal.plane * 2 : portal.plane * 2 + 1;
    p.area[0] = a >= 0 ? a : b;
    p.area[1] = a >= 0 ? b : -1;
    p.w = wound_round(portal.w, k.planes.oriented(p.plane).n);
    const int32_t here = k.room(p.area[0]).holds & kLiquids;
    // Beyond the region's box is the void a map open to it keeps: air, never a wall or floor.
    const int beyond = portal.nodes[a >= 0 ? 1 : 0];
    const bool void_side = nodes[static_cast<size_t>(beyond)].outside;
    if (p.area[1] < 0 && void_side) {
      p.kind = 0;
    } else if (p.area[1] < 0) {
      p.kind = kAasFaceSolid;
      const V3 n = k.planes.oriented(p.plane).n;
      if (mapc::dot(n, kUp) > kFloor) p.kind |= kAasFaceGround;
      if (std::abs(n[2]) < kUpright && on_ladder(space, p.w)) p.kind |= kAasFaceLadder;
    } else if (here != 0) {
      p.kind = kAasFaceLiquid;
      if ((k.room(p.area[1]).holds & kLiquids) == 0) p.kind |= kAasFaceLiquidTop;
    }
    const int id = static_cast<int>(k.panes.size());
    k.panes.push_back(std::move(p));
    k.room(k.panes.back().area[0]).panes.push_back(id);
    if (k.panes.back().area[1] >= 0) k.room(k.panes.back().area[1]).panes.push_back(id);
  }
}

// THE FLOOR CUTS. The rooms' panes reached past a plane, either side, and how badly a cut there
// splits them.
struct CutCost {
  bool fits = false;
  int split = 0, split_floors = 0, slivers = 0;
  int score() const { return 100 - split - 2 * split_floors - 1000 * slivers; }
};

// The part of `plane` inside `room`, a room no join has made yet. Its panes bound it, and so do the
// forks it hangs under: a side too thin to be a pane is on one of their planes.
Winding inside(const Work& k, int room, const PlaneD& plane) {
  Winding w = mapc::base_winding(plane), spare;
  for (const int p : k.rooms[static_cast<size_t>(room)].panes)
    if (!mapc::clip_in_place(&w, mapc::flip(k.inward(p, room)), 0, &spare)) return w;
  int fork = k.hung[static_cast<size_t>(room)].first;
  int side = k.hung[static_cast<size_t>(room)].second;
  while (fork > 0) {  // forks[0] only holds the top
    const Fork& f = k.forks[static_cast<size_t>(fork)];
    // Facing out of the room: a hair's play, as its corners are already on the planes beside it.
    const PlaneD out = k.planes.oriented(side == 0 ? f.plane ^ 1 : f.plane);
    const double play = mapc::nearly_parallel(out.n, plane.n) ? 0 : mapc::kOnEps;
    if (!mapc::clip_in_place(&w, out, play, &spare)) return w;
    side = f.over_side;
    fork = f.over;
  }
  return w;
}

CutCost cost_of(const Work& k, int room, int plane) {
  CutCost c;
  const PlaneD cut = k.planes.oriented(plane);
  for (const int p : k.rooms[static_cast<size_t>(room)].panes)
    if ((k.panes[static_cast<size_t>(p)].plane >> 1) == (plane >> 1)) return c;
  if (mapc::tiny(inside(k, room, cut))) return c;
  for (const int p : k.rooms[static_cast<size_t>(room)].panes) {
    double most = 0, least = 0;
    for (const V3& x : k.panes[static_cast<size_t>(p)].w) {
      const double d = mapc::dist(cut, x);
      most = std::max(most, d);
      least = std::min(least, d);
    }
    if ((most > kCutOn && most < kCutSliver) || (least < -kCutOn && least > -kCutSliver))
      ++c.slivers;
    if (most > kCutCrosses && least < -kCutCrosses) {
      ++c.split;
      if (k.floor(p)) ++c.split_floors;
    }
  }
  c.fits = true;
  return c;
}

// Which side of `cut` the winding is on: 1 in front, −1 behind, 0 both or neither.
int side_of(const Winding& w, const PlaneD& cut) {
  bool front = false, back = false;
  for (const V3& x : w) {
    const double d = mapc::dist(cut, x);
    front = front || d > kCornerShare;
    back = back || d < -kCornerShare;
  }
  return front == back ? 0 : front ? 1 : -1;
}

// The best upright cut between a floor and a drop of `room`, as an oriented plane id; −1 none.
int best_cut(Work& k, int room) {
  std::vector<int> floors, drops;
  for (const int p : k.room(room).panes) {
    if (mapc::tiny(k.pane(p).w)) continue;
    if (k.floor(p)) floors.push_back(p);
    if (k.drop(p, room)) drops.push_back(p);
  }
  if (floors.empty() || drops.empty()) return -1;
  std::vector<int> tried;
  int best = -1, best_score = 0;
  const auto try_edges = [&](const Winding& w, const Winding& f, const Winding& d) {
    for (size_t i = 0; i < w.size(); ++i) {
      const V3 along = mapc::sub(w[(i + 1) % w.size()], w[i]);
      if (mapc::length(along) < kCornerShare) continue;
      const V3 n = mapc::normalized(mapc::cross(along, kUp));
      const PlaneD raw{n, mapc::dot(n, w[i])};
      const int s_floor = side_of(f, raw), s_drop = side_of(d, raw);
      if (s_floor == 0 || s_drop == 0 || s_floor == s_drop) continue;
      const int plane = k.planes.find(raw);
      if (std::find(tried.begin(), tried.end(), plane) != tried.end()) continue;
      tried.push_back(plane);
      const CutCost c = cost_of(k, room, plane);
      if (c.fits && (best < 0 || c.score() > best_score)) {
        best = plane;
        best_score = c.score();
      }
    }
  };
  for (const int f : floors)
    for (const int d : drops) {
      try_edges(k.pane(f).w, k.pane(f).w, k.pane(d).w);
      try_edges(k.pane(d).w, k.pane(f).w, k.pane(d).w);
    }
  return best;
}

void swap_pane(Room& r, int was, std::initializer_list<int> now) {
  r.panes.erase(std::remove(r.panes.begin(), r.panes.end(), was), r.panes.end());
  for (const int p : now)
    if (p >= 0) r.panes.push_back(p);
}

// `room` cut in two by `plane`: the halves take its place in the tree under a new fork.
void cut_room(Work& k, int room, int plane) {
  const PlaneD cut = k.planes.oriented(plane);
  const int halves[2] = {static_cast<int>(k.rooms.size()), static_cast<int>(k.rooms.size()) + 1};
  for (int h = 0; h < 2; ++h) {
    Room r;
    r.presence = k.room(room).presence;
    r.holds = k.room(room).holds;
    k.rooms.push_back(std::move(r));
  }
  Pane seam;
  seam.plane = plane;
  seam.area[0] = halves[0];
  seam.area[1] = halves[1];
  seam.w = wound_round(inside(k, room, cut), cut.n);
  const int seam_id = static_cast<int>(k.panes.size());
  k.panes.push_back(std::move(seam));
  k.room(halves[0]).panes.push_back(seam_id);
  k.room(halves[1]).panes.push_back(seam_id);
  const std::vector<int> old = k.room(room).panes;
  for (const int p : old) {
    Winding front, back;
    mapc::split_face(k.pane(p).w, k.inward(p, room), cut, kCutOn, &front, &back);
    if (mapc::tiny(front)) front.clear();
    if (mapc::tiny(back)) back.clear();
    const int at = k.pane(p).area[0] == room ? 0 : 1;
    const int other = k.pane(p).area[1 - at];
    if (back.empty() || front.empty()) {
      // Whole on one side: the pane moves to that half.
      const int half = halves[back.empty() ? 0 : 1];
      k.pane(p).area[at] = half;
      k.room(half).panes.push_back(p);
      continue;
    }
    int parts[2] = {-1, -1};
    for (int s = 0; s < 2; ++s) {
      Pane part = k.pane(p);
      part.w = s == 0 ? front : back;
      part.area[at] = halves[s];
      parts[s] = static_cast<int>(k.panes.size());
      k.panes.push_back(std::move(part));
      k.room(halves[s]).panes.push_back(parts[s]);
    }
    k.pane(p).gone = true;
    if (other >= 0) swap_pane(k.room(other), p, {parts[0], parts[1]});
  }
  k.room(room).gone = true;
  k.room(room).panes.clear();
  // The tree: the room's place becomes a fork between the halves.
  const int fork = k.hung[static_cast<size_t>(room)].first;
  const int side = k.hung[static_cast<size_t>(room)].second;
  const int fork_id = static_cast<int>(k.forks.size());
  k.forks.push_back({plane, {room_code(halves[0]), room_code(halves[1])}, fork, side});
  k.forks[static_cast<size_t>(fork)].child[side] = fork_id;
  k.hung.push_back({fork_id, 0});
  k.hung.push_back({fork_id, 1});
}

// The loops below answer how many they made, or -1 once `onward` gave them up.
int floor_cuts(Work& k, const mapc::Onward& onward) {
  int cuts = 0;
  for (size_t r = 0; r < k.rooms.size(); ++r) {  // the halves are appended and looked at in turn
    if (!mapc::going_on(onward, r, k.rooms.size())) return -1;
    if (k.rooms[r].gone) continue;
    const int plane = best_cut(k, static_cast<int>(r));
    if (plane < 0) continue;
    cut_room(k, static_cast<int>(r), plane);
    ++cuts;
  }
  return cuts;
}

// THE JOINS. Two rooms across pane `p` as one, if they may be.
bool may_join(const Work& k, int p) {
  const Pane& seam = k.panes[static_cast<size_t>(p)];
  const int a = seam.area[0], b = seam.area[1];
  if (a < 0 || b < 0 || a == b) return false;
  const Room& ra = k.rooms[static_cast<size_t>(a)];
  const Room& rb = k.rooms[static_cast<size_t>(b)];
  if (ra.presence != rb.presence || ra.holds != rb.holds) return false;
  const auto between = [&](int q) {
    const Pane& x = k.panes[static_cast<size_t>(q)];
    return (x.area[0] == a && x.area[1] == b) || (x.area[0] == b && x.area[1] == a);
  };
  // Floors beside drops are what the cuts took apart: never joined again.
  bool floors[2] = {false, false}, drops[2] = {false, false};
  for (int s = 0; s < 2; ++s) {
    const int room = s == 0 ? a : b;
    for (const int q : k.rooms[static_cast<size_t>(room)].panes) {
      if (between(q)) continue;
      floors[s] = floors[s] || k.floor(q);
      drops[s] = drops[s] || k.drop(q, room);
    }
  }
  if ((floors[0] && drops[1]) || (floors[1] && drops[0])) return false;
  // Convex: no corner of either room's panes behind a pane of the other.
  for (const int qa : ra.panes) {
    if (between(qa)) continue;
    const PlaneD pa = k.inward(qa, a);
    for (const int qb : rb.panes) {
      if (between(qb)) continue;
      const PlaneD pb = k.inward(qb, b);
      for (const V3& x : k.panes[static_cast<size_t>(qa)].w)
        if (mapc::dist(pb, x) < -kBulge) return false;
      for (const V3& x : k.panes[static_cast<size_t>(qb)].w)
        if (mapc::dist(pa, x) < -kBulge) return false;
    }
  }
  return true;
}

void join_across(Work& k, int p) {
  const int a = k.pane(p).area[0], b = k.pane(p).area[1];
  const int joined = static_cast<int>(k.rooms.size());
  Room r;
  r.presence = k.room(a).presence;
  r.holds = k.room(a).holds;
  k.rooms.push_back(std::move(r));
  for (const int from : {a, b}) {
    for (const int q : k.room(from).panes) {
      Pane& x = k.pane(q);
      const bool seam = (x.area[0] == a || x.area[0] == b) && (x.area[1] == a || x.area[1] == b);
      if (seam) {
        x.gone = true;
        continue;
      }
      x.area[x.area[0] == from ? 0 : 1] = joined;
      k.room(joined).panes.push_back(q);
    }
    k.room(from).gone = true;
    k.room(from).into = joined;
    k.room(from).panes.clear();
  }
}

bool grounded(const Work& k, int room) {
  const auto& panes = k.rooms[static_cast<size_t>(room)].panes;
  return std::any_of(panes.begin(), panes.end(), [&](int p) { return k.floor(p); });
}

int joins(Work& k, const mapc::Onward& onward) {
  int count = 0;
  bool floored_only = true;
  // Whether two rooms may join never changes while both stand (a room's panes are its own from its
  // making, and a joined room is a new one), so a room that joined nothing is next tried only with
  // rooms made since: by room, how many there were when it was.
  std::vector<int> tried;
  for (;;) {
    int this_round = 0;
    const size_t rooms = k.rooms.size();
    for (size_t r = 0; r < rooms; ++r) {
      if (!mapc::going_on(onward, floored_only ? r : r + rooms, 2 * rooms)) return -1;
      const int room = static_cast<int>(r);
      if (k.rooms[r].gone || (floored_only && !grounded(k, room))) continue;
      tried.resize(k.rooms.size(), 0);
      int last = -1;
      for (const int p : k.rooms[r].panes) {
        const Pane& x = k.pane(p);
        if (x.area[0] < 0 || x.area[1] < 0) continue;
        const int other = x.area[0] == room ? x.area[1] : x.area[0];
        if (other == last || other < tried[r] || room < tried[static_cast<size_t>(other)]) continue;
        last = other;
        if (floored_only && !grounded(k, other)) continue;
        if (!may_join(k, p)) continue;
        join_across(k, p);
        ++this_round;
        break;
      }
      if (!k.rooms[r].gone) tried[r] = static_cast<int>(k.rooms.size());
    }
    count += this_round;
    if (this_round > 0) continue;
    if (!floored_only) break;
    floored_only = false;
    tried.clear();
  }
  return count;
}

// Panes of one room on one plane, between the same rooms and of one kind, joined where convex: the
// first two in the room's order that join, over and over until none do.
int pane_joins(Work& k, const mapc::Onward& onward) {
  struct Kind {  // what two panes must share, read before their corners
    int plane, kind, front, back;
    bool operator==(const Kind&) const = default;
  };
  std::vector<Kind> kinds;
  int count = 0;
  for (size_t r = 0; r < k.rooms.size(); ++r) {
    if (!mapc::going_on(onward, r, k.rooms.size())) return -1;
    Room& room = k.rooms[r];
    if (room.gone) continue;
    kinds.clear();
    for (const int p : room.panes) {
      const Pane& x = k.pane(p);
      kinds.push_back({x.plane, static_cast<int>(x.kind), x.area[0], x.area[1]});
    }
    // The room's panes `i` and `j` as `i`, when they join.
    const auto join = [&](size_t i, size_t j) {
      if (kinds[i] != kinds[j]) return false;
      Pane& a = k.pane(room.panes[i]);
      Pane& b = k.pane(room.panes[j]);
      Winding m;
      if (!mapc::merge_convex(a.w, b.w, k.planes.oriented(a.plane).n, &m)) return false;
      a.w = std::move(m);
      b.gone = true;
      const int gone = room.panes[j];
      kinds.erase(kinds.begin() + static_cast<ptrdiff_t>(j));
      for (const int side : b.area)
        if (side >= 0) swap_pane(k.room(side), gone, {});
      ++count;
      return true;
    };
    for (size_t i = 0, j = 1; i < room.panes.size();) {
      if (j >= room.panes.size()) {
        ++i, j = i + 1;
      } else if (!join(i, j)) {
        ++j;
      } else {
        // The pane grew: of the pairs that did not join before, only those with it may now.
        for (size_t before = 0; before < i;) {
          if (join(before, i))
            i = before, before = 0;
          else
            ++before;
        }
        j = i + 1;
      }
    }
  }
  return count;
}

// THE RECORDS.
struct Corners {
  std::vector<sh::Vec3f>& list;
  std::unordered_map<int64_t, std::vector<int32_t>> cells;

  static int64_t cell(double x) { return static_cast<int64_t>(std::floor(x / kCornerShare)); }
  static int64_t key(int64_t x, int64_t y, int64_t z) {
    return (x & 0x1FFFFF) | (y & 0x1FFFFF) << 21 | (z & 0x1FFFFF) << 42;
  }
  int32_t at(V3 v) {
    for (double& c : v) {
      const double whole = std::nearbyint(c);
      if (std::fabs(c - whole) < 0.01) c = whole;
    }
    const int64_t cx = cell(v[0]), cy = cell(v[1]), cz = cell(v[2]);
    for (int64_t dx = -1; dx <= 1; ++dx)
      for (int64_t dy = -1; dy <= 1; ++dy)
        for (int64_t dz = -1; dz <= 1; ++dz) {
          const auto it = cells.find(key(cx + dx, cy + dy, cz + dz));
          if (it == cells.end()) continue;
          for (const int32_t c : it->second) {
            const sh::Vec3f& o = list[static_cast<size_t>(c)];
            if (std::fabs(o.x - v[0]) < kCornerShare && std::fabs(o.y - v[1]) < kCornerShare &&
                std::fabs(o.z - v[2]) < kCornerShare)
              return c;
          }
        }
    const auto id = static_cast<int32_t>(list.size());
    list.push_back({static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])});
    cells[key(cx, cy, cz)].push_back(id);
    return id;
  }
};

void store(const Work& k, const std::vector<BotBox>& boxes, int32_t map_checksum, BotAreas& out) {
  Aas& a = out.aas;
  a = Aas{};
  a.map_checksum = map_checksum;
  for (const BotBox& b : boxes) {
    a.boxes.push_back({b.presence,
                       b.presence == kAasPresenceCrouch ? 1 : 0,
                       {static_cast<float>(b.mins[0]), static_cast<float>(b.mins[1]),
                        static_cast<float>(b.mins[2])},
                       {static_cast<float>(b.maxs[0]), static_cast<float>(b.maxs[1]),
                        static_cast<float>(b.maxs[2])}});
  }
  for (size_t i = 0; i < k.planes.size(); ++i) {
    for (int turned = 0; turned < 2; ++turned) {
      const PlaneD p = k.planes.oriented(static_cast<int>(i) * 2 + turned);
      a.planes.push_back(
          {{static_cast<float>(p.n[0]), static_cast<float>(p.n[1]), static_cast<float>(p.n[2])},
           static_cast<float>(p.d),
           k.planes.type(static_cast<int>(i))});
    }
  }
  // Rooms numbered from 1 as they stand; joined ones by the room they went into.
  std::vector<int32_t> number(k.rooms.size(), 0);
  int32_t areas = 0;
  for (size_t r = 0; r < k.rooms.size(); ++r)
    if (!k.rooms[r].gone) number[r] = ++areas;
  const auto final_room = [&](int r) {
    while (r >= 0 && k.rooms[static_cast<size_t>(r)].gone) r = k.rooms[static_cast<size_t>(r)].into;
    return r;
  };
  // Corners, edges and faces.
  a.corners.emplace_back();
  a.edges.emplace_back();
  a.faces.emplace_back();
  Corners corners{a.corners, {}};
  std::unordered_map<int64_t, int32_t> edges;
  std::vector<int32_t> face_of(k.panes.size(), 0);
  for (size_t p = 0; p < k.panes.size(); ++p) {
    const Pane& pane = k.panes[p];
    if (pane.gone) continue;
    std::vector<int32_t> ring;
    // The bot map winds a face clockwise seen from its front.
    for (auto it = pane.w.rbegin(); it != pane.w.rend(); ++it) {
      const int32_t c = corners.at(*it);
      if (ring.empty() || ring.back() != c) ring.push_back(c);
    }
    while (ring.size() > 1 && ring.front() == ring.back()) ring.pop_back();
    if (ring.size() < 3) {
      ++out.tiny;
      continue;
    }
    AasFace f;
    f.plane = pane.plane;
    f.flags = pane.kind;
    f.first_edge = static_cast<int32_t>(a.edge_index.size());
    f.edge_count = static_cast<int32_t>(ring.size());
    for (size_t i = 0; i < ring.size(); ++i) {
      const int32_t from = ring[i], to = ring[(i + 1) % ring.size()];
      const int32_t lo = std::min(from, to), hi = std::max(from, to);
      const int64_t key = int64_t{lo} << 32 | hi;
      auto it = edges.find(key);
      if (it == edges.end()) {
        it = edges.emplace(key, static_cast<int32_t>(a.edges.size())).first;
        a.edges.push_back({{lo, hi}});
      }
      a.edge_index.push_back(from == lo ? it->second : -it->second);
    }
    f.front = number[static_cast<size_t>(final_room(pane.area[0]))];
    f.back = pane.area[1] >= 0 ? number[static_cast<size_t>(final_room(pane.area[1]))] : 0;
    face_of[p] = static_cast<int32_t>(a.faces.size());
    a.faces.push_back(f);
    ++out.faces;
    if (f.flags & kAasFaceGround) ++out.floors;
  }
  // Areas and their settings.
  a.areas.emplace_back();
  a.settings.emplace_back();
  for (size_t r = 0; r < k.rooms.size(); ++r) {
    const Room& room = k.rooms[r];
    if (room.gone) continue;
    AasArea area;
    area.number = number[r];
    area.first_face = static_cast<int32_t>(a.face_index.size());
    AasAreaSettings s;
    s.contents = room.holds;
    s.presence = room.presence;
    sh::Vec3f lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f}, sum{0, 0, 0};
    int32_t seen = 0;
    for (const int p : room.panes) {
      const int32_t f = face_of[static_cast<size_t>(p)];
      if (f == 0) continue;
      const AasFace& face = a.faces[static_cast<size_t>(f)];
      a.face_index.push_back(face.front == area.number ? f : -f);
      ++area.face_count;
      if (face.flags & kAasFaceGround) s.flags |= kAasGrounded;
      if (face.flags & kAasFaceLadder) s.flags |= kAasLadder;
      for (int32_t e = 0; e < face.edge_count; ++e) {
        const int32_t signed_edge =
            a.edge_index[static_cast<size_t>(face.first_edge) + static_cast<size_t>(e)];
        const AasEdge& edge = a.edges[static_cast<size_t>(std::abs(signed_edge))];
        const sh::Vec3f& c = a.corners[static_cast<size_t>(edge.v[signed_edge < 0 ? 1 : 0])];
        lo = {std::min(lo.x, c.x), std::min(lo.y, c.y), std::min(lo.z, c.z)};
        hi = {std::max(hi.x, c.x), std::max(hi.y, c.y), std::max(hi.z, c.z)};
        sum = sum + c;
        ++seen;
      }
    }
    if (room.holds & kLiquids) s.flags |= kAasLiquid;
    area.mins = lo;
    area.maxs = hi;
    area.center = seen > 0 ? sum * (1.0f / static_cast<float>(seen)) : lo;
    a.areas.push_back(area);
    a.settings.push_back(s);
    ++out.areas;
    if (s.flags & kAasGrounded) ++out.grounded;
    if (s.presence == kAasPresenceCrouch) ++out.ducked_only;
    if (s.flags & kAasLadder) ++out.ladders;
  }
  // The tree, each fork that leads one way folded into where it leads.
  const auto resolved = [&](int code) {
    return code < 0 ? room_code(final_room(code_room(code))) : code;
  };
  std::vector<int> folded(k.forks.size(), 0);
  std::vector<std::pair<int, bool>> stack = {{k.forks[0].child[0], false}};
  while (!stack.empty()) {
    auto [f, children_done] = stack.back();
    stack.pop_back();
    if (f <= 0) continue;
    const Fork& fork = k.forks[static_cast<size_t>(f)];
    if (!children_done) {
      stack.push_back({f, true});
      for (const int c : fork.child) stack.push_back({c, false});
      continue;
    }
    int kids[2];
    for (int s = 0; s < 2; ++s) {
      const int c = fork.child[s];
      kids[s] = c > 0 ? folded[static_cast<size_t>(c)] : resolved(c);
    }
    folded[static_cast<size_t>(f)] = kids[0] == kids[1] ? kids[0] : f;
  }
  const auto as_child = [&](int code, std::vector<int>& emit) -> int32_t {
    if (code > 0) {
      emit.push_back(code);
      return 0;  // filled when the fork is written
    }
    if (code == 0) return 0;
    return -number[static_cast<size_t>(code_room(code))];
  };
  a.nodes.emplace_back();
  const int top = k.forks[0].child[0] > 0 ? folded[static_cast<size_t>(k.forks[0].child[0])]
                                          : resolved(k.forks[0].child[0]);
  if (top <= 0) {
    const int32_t only = top == 0 ? 0 : -number[static_cast<size_t>(code_room(top))];
    a.nodes.push_back({0, {only, only}});
  } else {
    // Forks written top first; each child fork's node number filled in as it is written.
    std::vector<std::pair<int, std::pair<size_t, int>>> queue = {{top, {0, -1}}};
    for (size_t q = 0; q < queue.size(); ++q) {
      const auto [f, parent] = queue[q];
      const auto node = static_cast<int32_t>(a.nodes.size());
      if (parent.second >= 0) a.nodes[parent.first].child[parent.second] = node;
      const Fork& fork = k.forks[static_cast<size_t>(f)];
      AasNode n;
      n.plane = fork.plane;
      a.nodes.push_back(n);
      for (int s = 0; s < 2; ++s) {
        const int c = fork.child[s];
        const int kid = c > 0 ? folded[static_cast<size_t>(c)] : resolved(c);
        std::vector<int> emit;
        a.nodes.back().child[s] = as_child(kid, emit);
        if (!emit.empty()) queue.push_back({emit[0], {static_cast<size_t>(node), s}});
      }
    }
  }
  a.portals.emplace_back();
  a.clusters.emplace_back();
}

}  // namespace

// Where the cuts and the joins end, of the areas' whole time.
constexpr double kCutsEnd = 0.5, kJoinsEnd = 0.9;

bool botmap_areas(const BotSpace& space, int32_t map_checksum, BotAreas& out, std::string& error,
                  const mapc::Onward& onward) {
  out = BotAreas{};
  Work k;
  k.planes = space.planes;
  rooms_of_leaves(space, k);
  out.leaves = static_cast<int32_t>(k.rooms.size());
  if (k.rooms.empty()) {
    error = "the space has no open leaf to make areas of";
    return false;
  }
  error = kBotMapGivenUp;  // unless all three get to their end
  out.cuts = floor_cuts(k, mapc::stretch(onward, 0, kCutsEnd));
  if (out.cuts < 0) return false;
  out.joins = joins(k, mapc::stretch(onward, kCutsEnd, kJoinsEnd));
  if (out.joins < 0) return false;
  out.face_joins = pane_joins(k, mapc::stretch(onward, kJoinsEnd, 1));
  if (out.face_joins < 0) return false;
  error.clear();
  store(k, space.boxes, map_checksum, out);
  return true;
}

namespace {

// Whether a wall's middle is within reach of a ladder brush (the standing box's half width on the
// level, its feet under and its head over): no farther below, beside or above any of them.
bool on_ladder(const BotSpace& space, const Winding& w) {
  if (w.empty()) return false;
  const V3 at = mapc::centre(w);
  return std::any_of(space.ladders.begin(), space.ladders.end(), [&](const auto& brush) {
    bool near = true;
    for (size_t axis = 0; axis < 3 && near; ++axis)
      near = at[axis] + kBelow[axis] >= brush[0][axis] && at[axis] - kAbove[axis] <= brush[1][axis];
    return near;
  });
}

}  // namespace

}  // namespace ge::gen3
