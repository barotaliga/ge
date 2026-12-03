// The hull trace's recursion and the box hull's tables (hull.hpp states the rules).
//
// ge:summary The hull trace's recursion, point contents and the six-plane box hull
// ge:keywords trace_hull recursive-trace split impact box-hull point_contents
// ge:skill shooter
// ge:test tests/shooter_hull_test.cpp
#include "shooter/hull.hpp"

#include <cstddef>
#include <vector>

#include "core/parallel.hpp"

namespace ge::shooter {

namespace {

float distance_to(const Plane& pl, Vec3f p) {
  if (pl.type < 3) return p[pl.type] - pl.dist;
  return dot(pl.normal, p) - pl.dist;
}

// The contents a point falls into walking down from node `num`.
int contents_from(const Hull& hull, int32_t num, Vec3f p) {
  while (num >= 0) {
    const ClipNode& node = hull.nodes[num];
    num = node.children[distance_to(hull.planes[node.plane], p) < 0 ? 1 : 0];
  }
  return num;
}

// A stretch of the trace: its two ends, and how far along the whole trace each one is.
struct Span {
  Vec3f from, to;
  float from_f = 0, to_f = 1;
};

// A place on a span, `share` of the way along it.
struct Cut {
  Vec3f at;
  float f = 0;
};

Cut cut(const Span& s, float share) {
  return {{s.from.x + share * (s.to.x - s.from.x), s.from.y + share * (s.to.y - s.from.y),
           s.from.z + share * (s.to.z - s.from.z)},
          s.from_f + (s.to_f - s.from_f) * share};
}

// Where a span comes to rest in the tree: a leaf that holds all of it (`num` its contents), or
// the first node whose plane it crosses, with each end's distance from that plane.
struct Rest {
  int32_t num = 0;
  float from_d = 0, to_d = 0;

  bool leaf() const { return num < 0; }
  // The share of the span at the plane, moved `back_off` units of distance toward the start.
  // (A share that is not a number stays so: neither bound takes it.)
  float share(float back_off) const {
    const float v = back_off / (from_d - to_d);
    if (v < 0) return 0;
    return v > 1 ? 1.0f : v;
  }
};

Rest rest_of(const Hull& hull, int32_t num, const Span& s) {
  Rest r{num};
  while (r.num >= 0) {
    const ClipNode& node = hull.nodes[r.num];
    const Plane& pl = hull.planes[node.plane];
    r.from_d = distance_to(pl, s.from);
    r.to_d = distance_to(pl, s.to);
    const bool before = r.from_d >= 0 && r.to_d >= 0;
    const bool behind = r.from_d < 0 && r.to_d < 0;
    if (!before && !behind) break;
    r.num = node.children[behind ? 1 : 0];
  }
  return r;
}

// A leaf that is not solid, noted on the trace.
void note_open(HullTrace& tr, int32_t contents) {
  tr.allsolid = false;
  (contents == kContentsEmpty ? tr.inopen : tr.inwater) = true;
}

// The node's plane as the trace reports it: facing the side the span came from.
Plane facing(const Hull& hull, int32_t num, bool from_behind) {
  Plane pl = hull.planes[hull.nodes[num].plane];
  if (from_behind) {
    pl.normal = -pl.normal;
    pl.dist = -pl.dist;
  }
  return pl;
}

// THE ORIGINAL WALK over one span: true "go on", false "stop". A crossing is cut 1/32 short of
// the plane on the start's side, and the far part starts at that cut.
bool walk_original(const Hull& hull, int32_t num, const Span& s, HullTrace& tr) {
  const Rest r = rest_of(hull, num, s);
  if (r.leaf()) {
    if (r.num == kContentsSolid)
      tr.startsolid = true;
    else
      note_open(tr, r.num);
    return true;
  }
  const bool from_behind = r.from_d < 0;
  float share = r.share(from_behind ? r.from_d + kDistEpsilon : r.from_d - kDistEpsilon);
  Cut stop = cut(s, share);
  const int32_t* next = hull.nodes[r.num].children;
  const int32_t near = next[from_behind ? 1 : 0];
  const int32_t far = next[from_behind ? 0 : 1];

  if (!walk_original(hull, near, {s.from, stop.at, s.from_f, stop.f}, tr)) return false;
  if (contents_from(hull, far, stop.at) != kContentsSolid)
    return walk_original(hull, far, {stop.at, s.to, stop.f, s.to_f}, tr);
  if (tr.allsolid) return false;  // never out of the solid: no impact

  // THE IMPACT: the end stands at the cut, taken back a tenth of the span at a time while the
  // whole tree calls it solid.
  tr.plane = facing(hull, r.num, from_behind);
  while (contents_from(hull, hull.first_node, stop.at) == kContentsSolid) {
    share -= 0.1f;
    if (share < 0) break;
    tr.backups++;
    stop = cut(s, share);
  }
  tr.fraction = stop.f;
  tr.endpos = stop.at;
  return false;
}

// THE NETWORKED WALK: the split on the plane itself, the 1/32 applied only at the impact and
// clamped within that split's span (so at a slant-and-wall corner the end can stand on the
// plane: tests/golden/shooter_recording.txt's steep_climb holds it).
// What one span did: stayed out of solid all the way, was (or ended) in solid with no impact
// recorded, or recorded an impact.
enum class Leg : uint8_t { empty, solid, blocked };

Leg walk_networked(const Hull& hull, int32_t num, const Span& s, HullTrace& tr) {
  const Rest r = rest_of(hull, num, s);
  if (r.leaf()) {
    if (r.num != kContentsSolid) {
      note_open(tr, r.num);
      return Leg::empty;
    }
    if (tr.allsolid) tr.startsolid = true;  // no open leaf yet: this is where it started
    return Leg::solid;
  }
  const bool rising = r.from_d < r.to_d;  // the start is the end behind the plane
  const Cut split = cut(s, r.share(r.from_d));
  const int32_t* next = hull.nodes[r.num].children;

  const Leg near =
      walk_networked(hull, next[rising ? 1 : 0], {s.from, split.at, s.from_f, split.f}, tr);
  if (near == Leg::blocked) return near;
  if (near == Leg::solid && !tr.allsolid) return near;  // in solid after the open: it stands

  const Leg far = walk_networked(hull, next[rising ? 0 : 1], {split.at, s.to, split.f, s.to_f}, tr);
  if (far != Leg::solid) return far;  // open (a start in solid left it) or an impact deeper
  if (near != Leg::empty) return Leg::solid;

  // THE IMPACT: open on the near side, solid on the far side of this plane.
  const Cut stop = cut(s, r.share(rising ? r.from_d + kDistEpsilon : r.from_d - kDistEpsilon));
  tr.plane = facing(hull, r.num, rising);
  tr.fraction = stop.f;
  tr.endpos = stop.at;
  return Leg::blocked;
}

}  // namespace

uint8_t plane_type(Vec3f n) {
  if (n.x == 1 && n.y == 0 && n.z == 0) return 0;
  if (n.x == 0 && n.y == 1 && n.z == 0) return 1;
  if (n.x == 0 && n.y == 0 && n.z == 1) return 2;
  return 3;
}

int point_contents(const Hull& hull, Vec3f p) {
  if (hull.cells) {
    const int c = hull.cells->contents(p);
    if (c != 0) return c;
  }
  int32_t num = hull.first_node;
  while (num >= 0) {
    const ClipNode& node = hull.nodes[num];
    num = node.children[distance_to(hull.planes[node.plane], p) < 0 ? 1 : 0];
  }
  return num;
}

HullTrace trace_hull(const Hull& hull, Vec3f p1, Vec3f p2) {
  HullTrace tr;
  tr.endpos = p2;
  walk_networked(hull, hull.first_node, {p1, p2, 0, 1}, tr);
  if (tr.allsolid) {
    tr.startsolid = true;
    tr.fraction = 1;
    tr.endpos = p1;
  }
  return tr;
}

HullTrace trace_hull_original(const Hull& hull, Vec3f p1, Vec3f p2) {
  HullTrace tr;
  tr.endpos = p2;
  walk_original(hull, hull.first_node, {p1, p2, 0, 1}, tr);
  return tr;
}

BoxHull make_box_hull(Vec3f mins, Vec3f maxs) {
  BoxHull b;
  for (int i = 0; i < 6; i++) {
    const int axis = i >> 1;
    Plane& pl = b.planes[i];
    pl.normal = {};
    pl.normal[axis] = 1;
    pl.type = static_cast<uint8_t>(axis);
    pl.dist = (i & 1) == 0 ? maxs[axis] : mins[axis];
    ClipNode& n = b.nodes[i];
    n.plane = i;
    const int32_t next = i == 5 ? kContentsSolid : i + 1;
    if ((i & 1) == 0) {
      n.children[0] = kContentsEmpty;
      n.children[1] = next;
    } else {
      n.children[0] = next;
      n.children[1] = kContentsEmpty;
    }
  }
  return b;
}

int ContentsCells::contents(Vec3f p) const {
  int32_t i[3];
  for (int a = 0; a < 3; a++) {
    const float f = (p[a] - lo[a]) / cell;
    if (!(f >= 0) || f >= float(n[a])) return 0;  // off the grid (or NaN)
    i[a] = int32_t(f);
  }
  return at[(size_t(i[2]) * size_t(n[1]) + size_t(i[1])) * size_t(n[0]) + size_t(i[0])];
}

namespace {

// A cube's box is grown by a unit a side, far more than the float rounding of a plane's distance
// or of the cube's index: a point the walk at run time sends into a leaf lies in a box this walk
// sent into that leaf too.
constexpr double kGrow = 1.0;

// The grid's cubes over `mins`..`maxs`, all 0: at most about four million of them.
ContentsCells empty_grid(Vec3f mins, Vec3f maxs, float cell) {
  ContentsCells g;
  for (;;) {
    double count = 1;
    for (int a = 0; a < 3; a++) count *= double(maxs[a] - mins[a]) / cell + 3;
    if (count <= 4e6) break;
    cell *= 2;
  }
  g.cell = cell;
  for (int a = 0; a < 3; a++) {
    g.lo[a] = mins[a] - cell;
    g.n[a] = int32_t((maxs[a] - mins[a]) / cell) + 3;
  }
  g.at.assign(size_t(g.n[0]) * size_t(g.n[1]) * size_t(g.n[2]), 0);
  return g;
}

// Cubes [b0, b1) along each axis, as a grown box in doubles. A smaller range's box lies inside a
// larger one's to the bit, since each bound is the same expression of a cube's index.
struct Range {
  int32_t b0[3], b1[3];
};
void range_box(const ContentsCells& g, const Range& r, double lo[3], double hi[3]) {
  for (int a = 0; a < 3; a++) {
    lo[a] = double(g.lo[a]) + double(g.cell) * r.b0[a] - kGrow;
    hi[a] = double(g.lo[a]) + double(g.cell) * r.b1[a] + kGrow;
  }
}

// The side of `pl` a box is on: 0 wholly in front, 1 wholly behind, 2 across. The sums only grow
// (or shrink) with the box, so a box inside another is never across a plane the outer one is not.
int box_side(const Plane& pl, const double lo[3], const double hi[3]) {
  double near = -double(pl.dist), far = -double(pl.dist);
  for (int a = 0; a < 3; a++) {
    const double k = pl.type < 3 ? (a == pl.type ? 1.0 : 0.0) : double(pl.normal[a]);
    near += k * (k >= 0 ? lo[a] : hi[a]);
    far += k * (k >= 0 ? hi[a] : lo[a]);
  }
  return near >= 0 ? 0 : far < 0 ? 1 : 2;
}

// One cube walked down from the head on its own: its one contents, or 0.
int8_t cube_walk(const Hull& hull, const ContentsCells& g, const Range& cube,
                 std::vector<int32_t>& stack) {
  double lo[3], hi[3];
  range_box(g, cube, lo, hi);
  int32_t one = 0;  // the contents met so far; 0 none, 1 more than one
  stack.clear();
  stack.push_back(hull.first_node);
  // A damaged tree may loop: a cube that visits more nodes than the tree holds, four times over,
  // is left to the walk.
  int64_t visits = 0;
  const int64_t most = 4 * (int64_t(hull.last_node) + 1) + 16;
  while (!stack.empty() && one != 1) {
    if (++visits > most) {
      one = 1;
      break;
    }
    const int32_t num = stack.back();
    stack.pop_back();
    if (num < 0) {
      one = one == 0 || one == num ? num : 1;
      continue;
    }
    const ClipNode& node = hull.nodes[num];
    const int side = box_side(hull.planes[node.plane], lo, hi);
    if (side != 1) stack.push_back(node.children[0]);
    if (side != 0) stack.push_back(node.children[1]);
  }
  return int8_t(one < 0 ? one : 0);
}

int8_t& cell_at(ContentsCells& g, int32_t x, int32_t y, int32_t z) {
  return g.at[(size_t(z) * size_t(g.n[1]) + size_t(y)) * size_t(g.n[0]) + size_t(x)];
}

// A band's lists, reused down its ranges so a range allocates nothing: `heads` holds each range's
// heads one after another, a range's own at [from, to).
struct Scratch {
  std::vector<int32_t> heads, stack, under;
};

// A range of cubes from its heads (where a larger range around it met a plane across it, or a
// leaf): every leaf the range's box reaches is found; one contents fills the range, else it is
// halved along its longest side and each half goes on from the nodes this range met across it. A
// cube's walk from the head passes the same way down to those nodes, so its answer is the one it
// would have on its own.
void fill_range(const Hull& hull, ContentsCells& g, const Range& r, Scratch& w, size_t from,
                size_t to) {
  double lo[3], hi[3];
  range_box(g, r, lo, hi);
  const size_t mine = w.heads.size();  // this range's nodes across it, and leaves, from here
  w.stack.assign(w.heads.rbegin() + std::ptrdiff_t(w.heads.size() - to),
                 w.heads.rbegin() + std::ptrdiff_t(w.heads.size() - from));
  int32_t one = 0;
  while (!w.stack.empty()) {  // down to the first node across, or a leaf
    const int32_t num = w.stack.back();
    w.stack.pop_back();
    if (num < 0) {
      one = one == 0 || one == num ? num : 1;
      w.heads.push_back(num);
      continue;
    }
    const ClipNode& node = hull.nodes[num];
    const int side = box_side(hull.planes[node.plane], lo, hi);
    if (side != 2) {
      w.stack.push_back(node.children[side]);
      continue;
    }
    w.heads.push_back(num);
    if (one == 1) continue;
    w.under.assign(1, num);  // the leaves under it, for the range's one contents
    while (!w.under.empty() && one != 1) {
      const int32_t m = w.under.back();
      w.under.pop_back();
      if (m < 0) {
        one = one == 0 || one == m ? m : 1;
        continue;
      }
      const ClipNode& n = hull.nodes[m];
      const int sd = box_side(hull.planes[n.plane], lo, hi);
      if (sd != 1) w.under.push_back(n.children[0]);
      if (sd != 0) w.under.push_back(n.children[1]);
    }
  }
  int32_t widest = 0;
  for (int a = 1; a < 3; a++)
    if (r.b1[a] - r.b0[a] > r.b1[widest] - r.b0[widest]) widest = a;
  if (one != 1 || r.b1[widest] - r.b0[widest] == 1) {
    const int8_t v = int8_t(one < 0 ? one : 0);
    for (int32_t z = r.b0[2]; z < r.b1[2]; z++)
      for (int32_t y = r.b0[1]; y < r.b1[1]; y++)
        for (int32_t x = r.b0[0]; x < r.b1[0]; x++) cell_at(g, x, y, z) = v;
  } else {
    const size_t end = w.heads.size();
    Range half = r;
    const int32_t mid = r.b0[widest] + (r.b1[widest] - r.b0[widest]) / 2;
    half.b1[widest] = mid;
    fill_range(hull, g, half, w, mine, end);
    half = r;
    half.b0[widest] = mid;
    fill_range(hull, g, half, w, mine, end);
  }
  w.heads.resize(mine);
}

// Whether every walk down the tree visits each node at most once: no node is reached twice
// from the head, so no walk can loop or pass the budget a cube's walk is held to.
bool plain_tree(const Hull& hull) {
  if (hull.last_node < 0) return true;
  std::vector<uint8_t> seen(size_t(hull.last_node) + 1, 0);
  std::vector<int32_t> stack{hull.first_node};
  while (!stack.empty()) {
    const int32_t num = stack.back();
    stack.pop_back();
    if (num < 0) continue;
    if (num > hull.last_node || seen[size_t(num)] != 0) return false;
    seen[size_t(num)] = 1;
    stack.push_back(hull.nodes[num].children[0]);
    stack.push_back(hull.nodes[num].children[1]);
  }
  return true;
}

}  // namespace

ContentsCells contents_cells_by_cube(const Hull& hull, Vec3f mins, Vec3f maxs, float cell) {
  ContentsCells g = empty_grid(mins, maxs, cell);
  // Each cube on its own: the slabs of z in bands over the workers, the same grid on any count.
  core::parallel_bands(size_t(g.n[2]), [&](size_t z_lo, size_t z_hi) {
    std::vector<int32_t> stack;
    for (int32_t z = int32_t(z_lo); z < int32_t(z_hi); z++)
      for (int32_t y = 0; y < g.n[1]; y++)
        for (int32_t x = 0; x < g.n[0]; x++)
          cell_at(g, x, y, z) = cube_walk(hull, g, {{x, y, z}, {x + 1, y + 1, z + 1}}, stack);
  });
  return g;
}

ContentsCells contents_cells(const Hull& hull, Vec3f mins, Vec3f maxs, float cell) {
  // A tree that reaches a node twice (damaged, or shared) keeps each cube's own walk and budget.
  if (!plain_tree(hull)) return contents_cells_by_cube(hull, mins, maxs, cell);
  ContentsCells g = empty_grid(mins, maxs, cell);
  // The slabs of z in bands over the workers, each band halved down from the head: the same grid
  // on any count, and the same as each cube walked alone.
  core::parallel_bands(size_t(g.n[2]), [&](size_t z_lo, size_t z_hi) {
    Scratch w;
    w.heads.push_back(hull.first_node);
    fill_range(hull, g, {{0, 0, int32_t(z_lo)}, {g.n[0], g.n[1], int32_t(z_hi)}}, w, 0, 1);
  });
  return g;
}

}  // namespace ge::shooter
