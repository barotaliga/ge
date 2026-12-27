// ge:summary A bot map's space from any map file: solids grown by each box, a tree, leaves judged
// ge:keywords bot-map aas-build botmap grown-brushes presence-box bevels botmap_space
// ge:skill gen3 bots brush
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "gen3/botmap_space.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <deque>
#include <span>
#include <string_view>

#include "brush/cells.hpp"
#include "brush/patch_solid.hpp"
#include "brush/trace.hpp"
#include "gen3/aas.hpp"
#include "gen3/bot_walls.hpp"
#include "gen3/contents.hpp"
#include "shooter/brush_contents.hpp"

namespace ge::gen3 {

namespace br = ge::brush;
namespace sh = ge::shooter;
using mapc::PlaneD;
using mapc::V3;
using mapc::Winding;

namespace {

// The standard body's box across, its floor and how high it reaches standing and ducked, as bot
// maps of this generation are built for when no body is named: the ducked box is `kDuckRoom`
// lower than the move's, so a bot crouches under a ledge with room to spare.
constexpr double kHalfWidth = 15, kBottom = -24, kTopStanding = 32, kTopDucked = 4;
constexpr double kDuckRoom = 12;
// The world's contents a bot map reads besides those the game's trace does.
constexpr int32_t kWindow = 0x2, kDoNotEnter = 0x200000, kMover = 0x800000;
constexpr int32_t kStops = kContentsSolid | kWindow | kContentsPlayerClip | kContentsBotClip;
// How a slanted edge's bevel is tried: an edge this close to an axis is that axis.
constexpr double kAxial = 0.99999, kBehind = 0.1, kSame = 0.01;
// A leaf thinner than this has no room inside.
constexpr double kFlat = 0.25;
constexpr double kSlideWall = 64;  // a door that slides away on its own stands this tall to a bot
// How far a seed is raised, a step at a time, to where a standing box fits.
constexpr int kSeedRise = 32, kSeedStep = 8;

// One solid before growing: its sides facing out, what it is, and the model a mover belongs to.
struct Solid {
  std::vector<PlaneD> sides;
  int32_t contents = 0;  // the world's bits, or a mark's below
  int32_t model = 0;
  bool bevelled = false;  // a patch's facet comes with its bevels
};

// The map's plane with a normal of one unit in doubles too. As stored in floats it is a hair off,
// which moves a face thousands of units from the origin off its own plane by more than two of a
// curve's facets may lie apart.
PlaneD unit_plane(const float n[3], float d) {
  const V3 raw = {n[0], n[1], n[2]};
  const double l = mapc::length(raw);
  return l > 0 ? PlaneD{mapc::mul(raw, 1 / l), d / l} : PlaneD{raw, d};
}
PlaneD plane_of_map(const br::Map& m, uint32_t index) {
  return unit_plane(m.planes[index].n, m.planes[index].d);
}

// A convex leaf's middle: the mean of its portals' corners.
V3 leaf_middle(const mapc::Tree& tree, const mapc::Node& leaf) {
  V3 sum = {0, 0, 0};
  double count = 0;
  for (const int pid : leaf.portals)
    for (const V3& c : tree.portals[static_cast<size_t>(pid)].w) {
      sum = mapc::add(sum, c);
      count += 1;
    }
  return count > 0 ? mapc::mul(sum, 1 / count) : mapc::mul(mapc::add(leaf.lo, leaf.hi), 0.5);
}

// A leaf with no room inside: every corner of its portals on one of their planes (two cuts the
// tree made a hair apart), that plane in `*flat_plane`. Its portals would join what lies either
// side of it.
bool flat_leaf(const mapc::Tree& tree, const mapc::Planes& planes, const mapc::Node& leaf,
               PlaneD* flat_plane) {
  for (const int pid : leaf.portals) {
    const PlaneD pl = planes.canonical(tree.portals[static_cast<size_t>(pid)].plane);
    bool flat = true;
    for (const int other : leaf.portals) {
      for (const V3& c : tree.portals[static_cast<size_t>(other)].w)
        flat = flat && std::abs(mapc::dist(pl, c)) < kFlat;
      if (!flat) break;
    }
    if (flat) {
      *flat_plane = pl;
      return true;
    }
  }
  return false;
}

// The boxes that fit beside a flat leaf on both of its broad sides: across a portal parallel to
// its plane, one leaf in front and one behind that both take the box.
int32_t fits_across(const mapc::Tree& tree, const mapc::Planes& planes, size_t leaf,
                    const PlaneD& flat_plane, const std::vector<int32_t>& fits) {
  constexpr double kParallel = 0.999;
  int32_t front = 0, back = 0;
  for (const int pid : tree.nodes[leaf].portals) {
    const mapc::Portal& portal = tree.portals[static_cast<size_t>(pid)];
    const double along = mapc::dot(planes.canonical(portal.plane).n, flat_plane.n);
    if (std::abs(along) < kParallel) continue;
    const bool leaf_in_front = portal.nodes[0] == static_cast<int>(leaf);
    const int other = portal.nodes[leaf_in_front ? 1 : 0];
    if (other < 0) continue;
    // The other leaf lies on the side of the portal's plane the flat leaf does not.
    const bool other_in_front = (along > 0) == !leaf_in_front;
    (other_in_front ? front : back) |= fits[static_cast<size_t>(other)];
  }
  return front & back;
}

// Whether `p` lies inside the brush, clear of its sides.
bool holds_point(const mapc::Brush& b, const std::array<V3, 2>& box, const V3& p) {
  for (size_t k = 0; k < 3; ++k)
    if (p[k] < box[0][k] || p[k] > box[1][k]) return false;
  return std::all_of(b.sides.begin(), b.sides.end(),
                     [&](const mapc::Side& s) { return mapc::dist(s.plane, p) < -mapc::kOnEps; });
}

// The brushes that stop a box by where they lie from above, so a point is tried against the few
// over it and under it.
class PointGrid {
 public:
  PointGrid(const std::vector<std::array<V3, 2>>& bounds, const std::vector<int32_t>& stops) {
    for (size_t b = 0; b < bounds.size(); ++b) {
      if (stops[b] == 0 || bounds[b][0][0] > bounds[b][1][0]) continue;
      for (size_t k = 0; k < 2; ++k) {
        lo_[k] = std::min(lo_[k], bounds[b][0][k]);
        hi_[k] = std::max(hi_[k], bounds[b][1][k]);
      }
    }
    if (lo_[0] > hi_[0]) return;
    for (size_t k = 0; k < 2; ++k) n_[k] = 1 + static_cast<size_t>((hi_[k] - lo_[k]) / kCell);
    cells_.resize(n_[0] * n_[1]);
    for (size_t b = 0; b < bounds.size(); ++b) {
      if (stops[b] == 0 || bounds[b][0][0] > bounds[b][1][0]) continue;
      for (size_t y = cell(1, bounds[b][0][1]); y <= cell(1, bounds[b][1][1]); ++y)
        for (size_t x = cell(0, bounds[b][0][0]); x <= cell(0, bounds[b][1][0]); ++x)
          cells_[y * n_[0] + x].push_back(static_cast<uint32_t>(b));
    }
  }
  // The brushes whose box may hold `p`, in order.
  std::span<const uint32_t> over(const V3& p) const {
    for (size_t k = 0; k < 2; ++k)
      if (p[k] < lo_[k] || p[k] > hi_[k]) return {};
    return cells_[cell(1, p[1]) * n_[0] + cell(0, p[0])];
  }

 private:
  static constexpr double kCell = 128;
  size_t cell(size_t k, double v) const { return static_cast<size_t>((v - lo_[k]) / kCell); }
  std::array<double, 2> lo_ = {mapc::kHuge, mapc::kHuge}, hi_ = {-mapc::kHuge, -mapc::kHuge};
  std::array<size_t, 2> n_ = {0, 0};
  std::vector<std::vector<uint32_t>> cells_;
};

// Where a player is put or an item lies: the flood starts there.
bool seeds_flood(const br::Entity& e) {
  const std::string& cls = e.get("classname");
  for (const std::string_view start :
       {"info_player_", "team_CTF_", "item_", "weapon_", "ammo_", "holdable_"})
    if (cls.compare(0, start.size(), start) == 0) return true;
  return false;
}

// The corners of a convex solid: every side's polygon cut by the others.
std::vector<Winding> polygons(const std::vector<PlaneD>& sides) {
  std::vector<Winding> out(sides.size());
  for (size_t i = 0; i < sides.size(); ++i) {
    Winding w = mapc::base_winding(sides[i]);
    for (size_t j = 0; j < sides.size() && !w.empty(); ++j)
      if (j != i) w = mapc::clip_behind(w, sides[j]);
    out[i] = std::move(w);
  }
  return out;
}

// Whether a side already stands where `p` would, the two compared at `at` on `p`.
bool has_plane(const std::vector<PlaneD>& sides, const PlaneD& p, const V3& at) {
  return std::any_of(sides.begin(), sides.end(), [&](const PlaneD& s) {
    return mapc::dot(s.n, p.n) > kAxial && std::abs(mapc::dist(s, at)) < kSame;
  });
}

// The slanted planes of the world, each kept once: a curve's facets and the slopes laid side by
// side in a ground land a hair apart, and two near-parallel cuts a hair apart leave a sliver no
// trace crosses cleanly. A plane that lies along one already kept all over its own face is taken
// as that one: the two are compared at the face's corners, since a hair in the normal is units of
// distance at the origin a map's length away.
class SlopePlanes {
 public:
  PlaneD take(const PlaneD& pl, const Winding& face) {
    for (const PlaneD& kept : kept_) {
      if (mapc::dot(kept.n, pl.n) <= kNear) continue;
      const bool along = face.empty() ? std::abs(kept.d - pl.d) < kNearDist
                                      : std::all_of(face.begin(), face.end(), [&](const V3& c) {
                                          return std::abs(mapc::dist(kept, c)) < kNearDist;
                                        });
      if (along) return kept;
    }
    kept_.push_back(pl);
    return pl;
  }
  // Every slanted side of a solid by the planes kept so far; its axial sides are left alone.
  void take_all(std::vector<PlaneD>& sides) {
    if (std::all_of(sides.begin(), sides.end(), [](const PlaneD& s) { return axial(s) >= 0; }))
      return;
    const std::vector<Winding> faces = polygons(sides);
    for (size_t i = 0; i < sides.size(); ++i)
      if (axial(sides[i]) < 0) sides[i] = take(sides[i], faces[i]);
  }
  // The axis a plane stands across, or -1.
  static int axial(const PlaneD& pl) {
    for (size_t k = 0; k < 3; ++k)
      if (std::abs(pl.n[k]) >= kAxial) return static_cast<int>(k);
    return -1;
  }

 private:
  static constexpr double kNear = 0.9999, kNearDist = 0.1;
  std::vector<PlaneD> kept_;
};

// The sides a solid lacks for a box to stop at its edges as at its faces: the six axial ones at
// its bounds, then along each slanted edge a side across it that keeps every corner behind.
int32_t add_bevels(std::vector<PlaneD>& sides, SlopePlanes& kept) {
  const std::vector<Winding> faces = polygons(sides);
  V3 lo = {mapc::kHuge, mapc::kHuge, mapc::kHuge}, hi = {-mapc::kHuge, -mapc::kHuge, -mapc::kHuge};
  for (const Winding& w : faces) mapc::bounds_add(w, &lo, &hi);
  if (lo[0] > hi[0]) return 0;
  int32_t added = 0;
  for (size_t k = 0; k < 3; ++k) {
    for (const double way : {1.0, -1.0}) {
      PlaneD p;
      p.n = {0, 0, 0};
      p.n[k] = way;
      p.d = way > 0 ? hi[k] : -lo[k];
      const bool present = std::any_of(sides.begin(), sides.end(),
                                       [&](const PlaneD& s) { return s.n[k] * way > kAxial; });
      if (!present) {
        sides.push_back(p);
        ++added;
      }
    }
  }
  std::vector<V3> corners;
  for (const Winding& w : faces) corners.insert(corners.end(), w.begin(), w.end());
  for (const Winding& w : faces) {
    for (size_t j = 0; j < w.size(); ++j) {
      V3 edge = mapc::sub(w[(j + 1) % w.size()], w[j]);
      const double len = mapc::length(edge);
      if (len < 0.5) continue;
      edge = mapc::mul(edge, 1 / len);
      if (std::abs(edge[0]) > kAxial || std::abs(edge[1]) > kAxial || std::abs(edge[2]) > kAxial)
        continue;
      for (size_t k = 0; k < 3; ++k) {
        for (const double way : {1.0, -1.0}) {
          V3 axis = {0, 0, 0};
          axis[k] = way;
          V3 n = mapc::cross(edge, axis);
          const double nl = mapc::length(n);
          if (nl < 0.5) continue;
          n = mapc::mul(n, 1 / nl);
          const PlaneD p{n, mapc::dot(n, w[j])};
          if (has_plane(sides, p, w[j])) continue;
          const auto keeps = [&](const PlaneD& pl) {
            return std::all_of(corners.begin(), corners.end(),
                               [&](const V3& c) { return mapc::dist(pl, c) < kBehind; });
          };
          if (!keeps(p)) continue;
          const PlaneD known = kept.take(p, {w[j], w[(j + 1) % w.size()]});
          sides.push_back(keeps(known) ? known : p);
          ++added;
        }
      }
    }
  }
  return added;
}

// Each side moved out by the box's corner furthest against it.
mapc::Brush grown(const Solid& s, const BotBox& box, uint32_t contents) {
  mapc::Brush b;
  b.contents = contents;
  for (const PlaneD& p : s.sides) {
    double reach = 0;
    for (size_t k = 0; k < 3; ++k) reach -= p.n[k] * (p.n[k] > 0 ? box.mins[k] : box.maxs[k]);
    mapc::Side side;
    side.plane = {p.n, p.d + reach};
    b.sides.push_back(side);
  }
  return b;
}

V3 origin_of(const br::Entity& e) {
  V3 o = {0, 0, 0};
  const std::string& text = e.get("origin");
  const char* at = text.c_str();
  for (size_t k = 0; k < 3 && *at != 0; ++k) {
    char* next = nullptr;
    o[k] = std::strtod(at, &next);
    if (next == at) break;
    at = next;
  }
  return o;
}

// What a brush entity is to a bot: a wall (`kContentsSolid`), a mark (a pusher, a teleporter, a
// hurt, a door) or nothing (0).
int32_t entity_kind(const br::Map& m, const br::Entity& e) {
  const std::string& cls = e.get("classname");
  if (cls == "func_wall" || cls == "func_static") return kContentsSolid;
  if (cls == "func_door" || cls == "func_door_rotating") return kMover;
  if (cls == "trigger_push") return kContentsJumpPad;
  if (cls == "trigger_teleport") return kContentsTeleporter;
  if (cls == "trigger_hurt") return kContentsLava;
  if (cls == "trigger_multiple") {
    const std::string& target = e.get("target");
    if (target.empty()) return 0;
    for (const br::Entity& t : m.entities)
      if (t.get("targetname") == target && t.get("classname") == "target_teleporter")
        return kContentsTeleporter;
  }
  return 0;
}

// Whether an entity stands in a deathmatch: Quake's and Quake II's maps leave out those whose
// spawn flags say "not in deathmatch" (bots play deathmatch).
bool in_deathmatch(const br::Map& m, const br::Entity& e) {
  constexpr int32_t kNotInDeathmatch = 2048;
  if (m.family == br::Family::v46) return true;
  return (std::atoi(e.get("spawnflags").c_str()) & kNotInDeathmatch) == 0;
}

// Whether the first thing under a model's middle is lava or slime.
bool over_harm(const br::BrushTracer& tracer, const br::Model& md) {
  const float x = (md.mins[0] + md.maxs[0]) * 0.5f, y = (md.mins[1] + md.maxs[1]) * 0.5f;
  for (int32_t step = 0; step < 128; ++step) {
    const float p[3] = {x, y, md.mins[2] - 4 - static_cast<float>(step) * 8};
    const int32_t c = tracer.contents(p);
    if (c & (kContentsLava | kContentsSlime)) return true;
    if (c & kContentsSolid) return false;
  }
  return false;
}

// A solid's top lifted by `by` (a slab turned into a wall).
void raise_top(Solid& s, double by) {
  for (auto& side : s.sides)
    if (side.n[2] > kAxial) side.d += by;
}

// An upright box as a solid, `lo` to `hi` about `at`.
Solid box_solid(const V3& at, const V3& lo, const V3& hi, int32_t contents) {
  Solid s;
  for (size_t k = 0; k < 3; ++k) {
    V3 n = {0, 0, 0};
    n[k] = 1;
    s.sides.push_back({n, at[k] + hi[k]});
    n[k] = -1;
    s.sides.push_back({n, -(at[k] + lo[k])});
  }
  s.contents = contents;
  return s;
}

// The solids a point entity stands in the world: a teleporter's box that sends whoever stands
// in it, and (where a map of the 38 family stands them) the pads under a teleporter and its
// destination.
void point_solids(const br::Map& m, const br::Entity& e, std::vector<Solid>& out) {
  const std::string& cls = e.get("classname");
  const bool sender = cls == "misc_teleporter" && !e.get("target").empty();
  if (!sender && cls != "misc_teleporter_dest") return;
  const V3 at = origin_of(e);
  if (sender) out.push_back(box_solid(at, {-8, -8, 8}, {8, 8, 24}, kContentsTeleporter));
  if (m.family == br::Family::v38)
    out.push_back(box_solid(at, {-32, -32, -24}, {32, 32, -16}, kContentsSolid));
}

// A model's brushes: its own run (46) or every brush its tree's leaves hold.
std::vector<uint32_t> model_brushes(const br::Map& m, uint32_t model) {
  const br::Model& md = m.models[model];
  std::vector<uint32_t> out;
  if (md.brush_count > 0) {
    for (uint32_t b = 0; b < md.brush_count; ++b) out.push_back(md.first_brush + b);
    return out;
  }
  std::vector<int32_t> stack = {md.head_node};
  while (!stack.empty()) {
    const int32_t n = stack.back();
    stack.pop_back();
    if (n < 0) {
      const auto leaf = static_cast<size_t>(-1 - n);
      if (leaf >= m.leaves.size()) continue;
      const br::Leaf& l = m.leaves[leaf];
      for (uint32_t k = 0; k < l.brushes; ++k) out.push_back(m.leaf_brushes[l.first_brush + k]);
      continue;
    }
    if (static_cast<size_t>(n) >= m.nodes.size()) continue;
    stack.push_back(m.nodes[static_cast<size_t>(n)].child[1]);
    stack.push_back(m.nodes[static_cast<size_t>(n)].child[0]);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

Solid solid_of(const br::Map& m, uint32_t brush, const V3& at) {
  Solid s;
  const br::Brush& b = m.brushes[brush];
  for (uint32_t k = 0; k < b.sides; ++k) {
    PlaneD p = plane_of_map(m, m.brush_sides[b.first_side + k].plane);
    p.d += mapc::dot(p.n, at);
    s.sides.push_back(p);
  }
  s.contents = b.contents;
  return s;
}

// A brush's box from its axial sides (a side off the axes leaves that bound open, kept huge).
std::array<V3, 2> box_of(const Solid& s) {
  std::array<V3, 2> b = {V3{-1e9, -1e9, -1e9}, V3{1e9, 1e9, 1e9}};
  for (const PlaneD& p : s.sides)
    for (int a = 0; a < 3; ++a) {
      const auto i = static_cast<size_t>(a);
      if (p.n[i] > kAxial) b[1][i] = std::min(b[1][i], p.d);
      if (p.n[i] < -kAxial) b[0][i] = std::max(b[0][i], -p.d);
    }
  return b;
}

// A curve's facet plane all but axial, made axial at a whole quarter unit.
PlaneD squared(PlaneD pl) {
  const int k = SlopePlanes::axial(pl);
  if (k < 0) return pl;
  const auto at = static_cast<size_t>(k);
  const double sign = pl.n[at] < 0 ? -1 : 1;
  pl.n = {0, 0, 0};
  pl.n[at] = sign;
  pl.d = std::round(pl.d * 4) / 4;
  return pl;
}

// Every patch of the world a player stands on, one slab a facet.
void patch_slabs(const br::Map& m, SlopePlanes& kept, std::vector<Solid>& out) {
  const br::Model& world = m.models[0];
  for (size_t g = 0; g < m.patch_grids.size() && g < m.patch_solids.size(); ++g) {
    const uint32_t surface = m.patch_grids[g].surface;
    if (surface < world.first_surface || surface >= world.first_surface + world.surface_count)
      continue;
    const int32_t contents = m.textures[m.surfaces[surface].texture].contents;
    if ((contents & kStops) == 0) continue;
    const br::PatchSolid& ps = m.patch_solids[g];
    const auto plane = [&](int32_t index, bool turn) {
      const br::PatchPlane& p = ps.planes[static_cast<size_t>(index)];
      const PlaneD pl = squared(unit_plane(p.n, p.d));
      return turn ? mapc::flip(pl) : pl;
    };
    for (const br::PatchFacet& f : ps.facets) {
      Solid s;
      s.contents = kContentsSolid;
      s.bevelled = true;
      s.sides.push_back(plane(f.plane, false));
      for (int32_t k = 0; k < f.borders; ++k) s.sides.push_back(plane(f.border[k], f.inward[k]));
      kept.take_all(s.sides);
      out.push_back(std::move(s));
    }
  }
}

// The area contents a mark or a liquid gives a leaf it is inside.
int32_t holds_of(int32_t contents, int32_t model) {
  int32_t h = 0;
  if (contents & kContentsWater) h |= kAasWater;
  if (contents & kContentsLava) h |= kAasLava;
  if (contents & kContentsSlime) h |= kAasSlime;
  if (contents & kContentsTeleporter) h |= kAasTeleporter;
  if (contents & kContentsJumpPad) h |= kAasJumpPad;
  if (contents & kDoNotEnter) h |= kAasDoNotEnter;
  if (contents & kMover) h |= kAasMover | (model << kAasModelShift);
  return h;
}

uint32_t compiler_contents(int32_t holds) {
  if (holds & kAasLava) return mapc::kLava;
  if (holds & kAasSlime) return mapc::kSlime;
  if (holds & kAasWater) return mapc::kWater;
  return mapc::kEmpty;
}

// Marks every open leaf reached from the seeds through the portals between open leaves (the
// leaf's `reached`: the seed's entity). The leaf beyond the region's box is met, never crossed:
// true when it was met, the map being open to the void round the space a seed is in.
bool flood(BotSpace& s, const std::vector<mapc::Seed>& seeds) {
  std::deque<int> queue;
  for (const mapc::Seed& seed : seeds) {
    const int l = mapc::leaf_at(s.tree, s.planes, seed.at);
    mapc::Node& leaf = s.tree.nodes[static_cast<size_t>(l)];
    if (leaf.reached >= 0) continue;
    leaf.reached = seed.entity;
    queue.push_back(l);
  }
  bool met_void = false;
  while (!queue.empty()) {
    const int l = queue.front();
    queue.pop_front();
    for (const int pid : s.tree.nodes[static_cast<size_t>(l)].portals) {
      const mapc::Portal& p = s.tree.portals[static_cast<size_t>(pid)];
      const int o = p.nodes[0] == l ? p.nodes[1] : p.nodes[0];
      if (o < 0) continue;
      mapc::Node& other = s.tree.nodes[static_cast<size_t>(o)];
      if (other.outside) {
        if (!met_void) {
          s.void_seed = s.tree.nodes[static_cast<size_t>(l)].reached;
          int at = l;
          s.void_path.push_back(mapc::centre(p.w));
          while (s.tree.nodes[static_cast<size_t>(at)].via >= 0) {
            const mapc::Portal& q =
                s.tree.portals[static_cast<size_t>(s.tree.nodes[static_cast<size_t>(at)].via)];
            s.void_path.push_back(mapc::centre(q.w));
            at = q.nodes[0] == at ? q.nodes[1] : q.nodes[0];
          }
        }
        met_void = true;
        continue;
      }
      if (s.presence[static_cast<size_t>(o)] == 0 || other.reached >= 0) continue;
      other.reached = s.tree.nodes[static_cast<size_t>(l)].reached;
      other.via = pid;
      queue.push_back(o);
    }
  }
  return met_void;
}

}  // namespace

std::vector<BotBox> bot_boxes(const ge::shooter::BodyBoxes* body) {
  // The standard body, or the one named with its ducked box `kDuckRoom` under its move's.
  const double half = body != nullptr ? body->half : kHalfWidth;
  const double bottom = body != nullptr ? body->bottom : kBottom;
  const double standing = body != nullptr ? body->stand_top : kTopStanding;
  const double ducked = body == nullptr  ? kTopDucked
                        : body->crouches ? body->crouch_top - kDuckRoom
                                         : standing;
  const auto box = [&](int32_t presence, double top) {
    BotBox b;
    b.presence = presence;
    for (size_t k = 0; k < 2; ++k) {
      b.mins[k] = -half;
      b.maxs[k] = half;
    }
    b.mins[2] = bottom;
    b.maxs[2] = top;
    return b;
  };
  return {box(kAasPresenceStand, standing), box(kAasPresenceCrouch, ducked)};
}

// Where the tree and its portals end, of the space's whole time; its leaves judged are the rest.
constexpr double kTreeEnd = 0.74, kPortalsEnd = 0.96;

bool botmap_space(const br::Map& source, BotSpace& out, std::string& error,
                  const ge::shooter::BodyBoxes* body, const core::Leg& leg,
                  const core::SideThreads& how, const BotWallRule* walls) {
  out = {};
  out.boxes = bot_boxes(body);
  if (source.models.empty()) {
    error = "the map has no world";
    return false;
  }
  // A family that keeps no brushes is given its tree's cells as brushes.
  br::Map celled;
  const br::Map* mp = &source;
  if (source.brushes.empty()) {
    celled = source;
    br::cells_as_brushes(celled);
    mp = &celled;
  }
  const br::Map& m = *mp;

  // The solids: the world's, then the brush entities' a bot meets, then the patches.
  std::vector<Solid> solids;
  const br::BrushTracer tracer(m);
  for (const uint32_t b : model_brushes(m, 0)) solids.push_back(solid_of(m, b, {0, 0, 0}));
  if (m.family == br::Family::v38)
    for (const Solid& s : solids)
      if (s.contents & sh::kSqLadder) out.ladders.push_back(box_of(s));
  for (const br::Entity& e : m.entities) {
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    if (!in_deathmatch(m, e)) continue;
    int32_t kind = entity_kind(m, e);
    const int index = std::atoi(model.c_str() + 1);
    if (walls != nullptr && walls->goes != nullptr && walls->goes(m, e)) kind = kMover;
    if (kind == 0 || index <= 0 || static_cast<size_t>(index) >= m.models.size()) continue;
    // A door lying flat over lava or slime is a floor while it is shut, when something else
    // opens it (a button, a trigger, a shot: a trap sprung under whoever crosses it): a bot walks
    // on it as a player does, and keeps off it while it is open. One that opens on its own when
    // someone comes near slides away under whoever steps on it, carrying off whoever stands at its
    // edge: a wall a bot keeps clear of. Over a floor it is a hatch.
    const br::Model& md = m.models[static_cast<size_t>(index)];
    const bool sprung = !e.get("targetname").empty() || std::atoi(e.get("health").c_str()) > 0;
    const bool trap = kind == kMover && md.maxs[2] - md.mins[2] <= 16 &&
                      md.maxs[0] - md.mins[0] >= 32 && md.maxs[1] - md.mins[1] >= 32 &&
                      over_harm(tracer, md);
    if (trap) kind = kContentsSolid;
    const V3 at = origin_of(e);
    for (const uint32_t b : model_brushes(m, static_cast<uint32_t>(index))) {
      Solid s = solid_of(m, b, at);
      if (kind != kContentsSolid) s.contents = kind;
      if (trap && !sprung) raise_top(s, kSlideWall);
      s.model = index;
      solids.push_back(std::move(s));
    }
  }
  for (const br::Entity& e : m.entities)
    if (in_deathmatch(m, e)) point_solids(m, e, solids);
  const size_t brushes = solids.size();
  SlopePlanes kept;
  for (Solid& s : solids) kept.take_all(s.sides);
  patch_slabs(m, kept, solids);
  out.patches = static_cast<int32_t>(solids.size() - brushes);

  // Grown: what stops a player once a box, what a bot only notes once by the standing box.
  const std::vector<BotBox>& boxes = out.boxes;
  std::vector<mapc::Brush> grown_brushes;
  std::vector<int32_t> stops, holds;  // by grown brush: the box it stops (0 none), what it holds
  for (Solid& s : solids) {
    const bool stops_box = (s.contents & kStops) != 0;
    const int32_t h = holds_of(s.contents, s.model);
    if (!stops_box && h == 0) continue;
    if (stops_box) {
      ++out.solids;
    } else {
      ++out.marks;
    }
    if (!s.bevelled) out.bevels += add_bevels(s.sides, kept);
    if (stops_box) {
      for (const BotBox& box : boxes) {
        grown_brushes.push_back(grown(s, box, mapc::kSolid));
        stops.push_back(box.presence);
        holds.push_back(0);
      }
    } else {
      grown_brushes.push_back(grown(s, boxes[0], mapc::kTrigger));
      stops.push_back(0);
      holds.push_back(h);
    }
  }

  std::vector<std::vector<int>> texinfos(grown_brushes.size());
  for (size_t b = 0; b < grown_brushes.size(); ++b)
    texinfos[b].assign(grown_brushes[b].sides.size(), 0);
  std::vector<mapc::BrushSides> sides;
  std::vector<mapc::Piece> pieces =
      mapc::make_pieces(grown_brushes, texinfos, &out.planes, &sides, &out.warnings);
  out.grown = static_cast<int32_t>(pieces.size());
  if (pieces.empty()) {
    error = "the map has nothing a player stands on";
    return false;
  }
  // One pass over the pieces: each grown brush's bounds (for the mending below) and the region
  // round them all, 16 units wider every way.
  using Box = std::array<V3, 2>;
  constexpr Box kEmpty{V3{mapc::kHuge, mapc::kHuge, mapc::kHuge},
                       V3{-mapc::kHuge, -mapc::kHuge, -mapc::kHuge}};
  const auto take_in = [](Box& box, const mapc::Piece& p) {
    box[0] = {std::min(box[0][0], p.lo[0]), std::min(box[0][1], p.lo[1]),
              std::min(box[0][2], p.lo[2])};
    box[1] = {std::max(box[1][0], p.hi[0]), std::max(box[1][1], p.hi[1]),
              std::max(box[1][2], p.hi[2])};
  };
  std::vector<Box> bounds(grown_brushes.size(), kEmpty);
  Box region = kEmpty;
  for (const mapc::Piece& p : pieces) {
    take_in(bounds[static_cast<size_t>(p.brush)], p);
    take_in(region, p);
  }
  const V3 lo{region[0][0] - 16, region[0][1] - 16, region[0][2] - 16};
  const V3 hi{region[1][0] + 16, region[1][1] + 16, region[1][2] + 16};
  if (!mapc::build_tree(std::move(pieces), lo, hi, &out.planes, &out.tree, leg.part(0, kTreeEnd),
                        how)) {
    error = kBotMapGivenUp;
    return false;
  }
  // What blocks a leaf by the brushes it kept a piece of. One that takes no box is looked out of
  // by nobody, and most are: no portal is made between two of them.
  const size_t leaves = out.tree.nodes.size();
  int32_t every = 0;
  for (const BotBox& box : boxes) every |= box.presence;
  std::vector<int32_t> blocks(leaves, 0), held_by(leaves, 0);
  std::vector<char> shut(leaves, 0);
  for (size_t n = 0; n < leaves; ++n) {
    std::vector<int>& in = out.tree.nodes[n].brushes;
    for (const int b : in) {
      blocks[n] |= stops[static_cast<size_t>(b)];
      held_by[n] |= holds[static_cast<size_t>(b)];
    }
    shut[n] = (every & ~blocks[n]) == 0 ? 1 : 0;
    std::vector<int>().swap(in);
  }
  mapc::shut_leaves(shut, &out.tree);
  if (!mapc::make_portals(&out.planes, &out.tree, leg.part(kTreeEnd, kPortalsEnd))) {
    error = kBotMapGivenUp;
    return false;
  }

  // Each leaf judged by the grown brushes it is inside.
  const core::Leg judged = leg.part(kPortalsEnd, 1);
  const PointGrid stopping(bounds, stops);
  out.presence.assign(out.tree.nodes.size(), 0);
  out.holds.assign(out.tree.nodes.size(), 0);
  for (size_t n = 0; n < out.tree.nodes.size(); ++n) {
    mapc::Node& node = out.tree.nodes[n];
    if (!mapc::going_on(judged, n, out.tree.nodes.size())) {
      error = kBotMapGivenUp;
      return false;
    }
    if (node.plane >= 0 || node.outside) continue;
    int32_t blocked = blocks[n];
    const int32_t held = held_by[n];
    // A sliver the tree's cuts lost its piece in: an open leaf whose middle a grown brush holds
    // is that brush's, the same as one it kept a piece of.
    if ((every & ~blocked) != 0) {
      const V3 mid = leaf_middle(out.tree, node);
      for (const uint32_t b : stopping.over(mid)) {
        if ((blocked & stops[b]) != 0 || !holds_point(grown_brushes[b], bounds[b], mid)) continue;
        blocked |= stops[b];
        out.mended += 1;
      }
    }
    const int32_t fits = every & ~blocked;
    node.contents = fits == 0 ? mapc::kSolid : compiler_contents(held);
    out.presence[n] = fits;
    out.holds[n] = fits == 0 ? 0 : held;
  }
  // A flat leaf is filled until the flood has run (a hair inside a wall would join the rooms at
  // its ends, or a room to the void); after it, one between two open places is opened again.
  struct Flat {
    size_t leaf;
    PlaneD plane;
    int32_t fits, held;
  };
  std::vector<Flat> flats;
  for (size_t n = 0; n < out.tree.nodes.size(); ++n) {
    mapc::Node& node = out.tree.nodes[n];
    if (node.plane >= 0 || node.outside || out.presence[n] == 0) continue;
    PlaneD flat_plane;
    if (!flat_leaf(out.tree, out.planes, node, &flat_plane)) continue;
    flats.push_back({n, flat_plane, out.presence[n], out.holds[n]});
    node.contents = mapc::kSolid;
    out.presence[n] = 0;
    out.holds[n] = 0;
    out.flat += 1;
  }

  // The flood from where players are put and items lie (a spot a mapper marked anywhere else, a
  // light or a place name, may be in a hollow open to the void): what it never reaches is filled.
  // An item lies lower than a standing box's middle, so a seed is raised until a box fits.
  std::vector<mapc::Seed> seeds;
  for (size_t e = 1; e < m.entities.size(); ++e) {
    const br::Entity& ent = m.entities[e];
    if (!ent.get("model").empty() || ent.get("origin").empty() || !seeds_flood(ent)) continue;
    V3 at = origin_of(ent);
    ++out.seeds;
    bool fits = false;
    for (int rise = 0; rise <= kSeedRise && !fits; rise += kSeedStep) {
      if (rise > 0) at[2] += kSeedStep;
      const int leaf = mapc::leaf_at(out.tree, out.planes, at);
      fits = out.presence[static_cast<size_t>(leaf)] != 0;
    }
    if (!fits) {
      ++out.buried_seeds;
      continue;
    }
    seeds.push_back({at, static_cast<int>(e)});
  }
  if (seeds.empty()) {
    error = "no point entity of the map stands where a player fits";
    return false;
  }
  out.open_to_void = flood(out, seeds);
  std::vector<int32_t> reached_fits(out.tree.nodes.size(), 0);
  for (size_t n = 0; n < out.tree.nodes.size(); ++n)
    if (out.tree.nodes[n].reached >= 0) reached_fits[n] = out.presence[n];
  // Flat leaves may lie stacked: one looks through another to what lies beyond, so a stack
  // between two rooms opens and one against a wall or the void stays shut.
  for (const Flat& f : flats) reached_fits[f.leaf] = f.fits;
  for (const Flat& f : flats) {
    const int32_t fits = f.fits & fits_across(out.tree, out.planes, f.leaf, f.plane, reached_fits);
    if (fits == 0) continue;
    mapc::Node& node = out.tree.nodes[f.leaf];
    for (const int pid : node.portals) {
      const mapc::Portal& portal = out.tree.portals[static_cast<size_t>(pid)];
      const int other = portal.nodes[portal.nodes[0] == static_cast<int>(f.leaf) ? 1 : 0];
      if (other >= 0 && out.tree.nodes[static_cast<size_t>(other)].reached >= 0) {
        node.reached = out.tree.nodes[static_cast<size_t>(other)].reached;
        break;
      }
    }
    node.contents = compiler_contents(f.held);
    out.presence[f.leaf] = fits;
    out.holds[f.leaf] = f.held;
    out.flat -= 1;
    out.reopened += 1;
  }
  for (size_t n = 0; n < out.tree.nodes.size(); ++n) {
    const mapc::Node& node = out.tree.nodes[n];
    if (node.plane >= 0 || node.outside) continue;
    if (node.reached < 0) {
      out.presence[n] = 0;
      out.holds[n] = 0;
      continue;
    }
    if (out.presence[n] == 0) continue;
    ++out.open;
    if (out.presence[n] & kAasPresenceStand) {
      ++out.standing;
    } else {
      ++out.ducked_only;
    }
  }
  if (leg.go_on(1)) return true;
  error = kBotMapGivenUp;
  return false;
}

int32_t botmap_leaf_at(const BotSpace& space, const double point[3]) {
  return mapc::leaf_at(space.tree, space.planes, {point[0], point[1], point[2]});
}

}  // namespace ge::gen3
