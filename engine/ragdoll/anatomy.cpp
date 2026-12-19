// The human skeleton template and its fit over a model: the model's frame (up, facing, sides),
// landmarks found along the skin by shortest paths over the mesh's edges, the spine at its depth in
// the trunk's cross-sections, then the vertices and the joints refined by the frames' rigid
// motions, and the rig built from the template's tree, masses and a body's ranges.
//
// ge:summary The human skeleton template fitted over a model's mesh and refined by its frames
// ge:keywords ragdoll anatomy anatomical skeleton template landmarks geodesic dijkstra spine depth
// ge:keywords cross-section feet crotch hips shoulders hands refine motion
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#include "ragdoll/anatomy.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <queue>
#include <utility>

#include "detail/vec.hpp"
#include "ragdoll/derive_parts.hpp"

namespace ge::ragdoll {

namespace {

// Every coordinate a number: no NaN and no infinity (x - x is 0 only for finite x).
bool finite(const Vec3& v) { return v.x - v.x == 0 && v.y - v.y == 0 && v.z - v.z == 0; }

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

// The template's joints.
enum Joint : uint8_t {
  kPelvis,
  kWaist,
  kChest,  // the base of the neck
  kNeck,   // the skull's pivot
  kHead,   // the skull's far end
  kHipR,
  kKneeR,
  kFootR,
  kHipL,
  kKneeL,
  kFootL,
  kShoulderR,
  kElbowR,
  kHandR,
  kShoulderL,
  kElbowL,
  kHandL,
  kJoints
};

// The template's parts: the trunk in two (a pelvis and a chest that bend at the waist), the head,
// and two of each limb.
enum Part : uint8_t {
  kPelvisPart,
  kChestPart,
  kHeadPart,
  kThighR,
  kShinR,
  kThighL,
  kShinL,
  kUpperR,
  kForeR,
  kUpperL,
  kForeL,
  kParts
};

bool leg_part(int32_t p) { return p == kThighR || p == kShinR || p == kThighL || p == kShinL; }

struct BoneRow {
  uint8_t a, b, part;
  double mass;   // share of the body
  double girth;  // the capsule a vertex is first given by, share of the height
};

// The bones, the root's first; masses from the body's segment shares (the trunk about half, a
// thigh a tenth, a shank and foot six hundredths, an upper arm three, a forearm and hand two).
constexpr BoneRow kBones[] = {
    {kPelvis, kWaist, kPelvisPart, 0.12, 0.10},     // lumbar spine
    {kPelvis, kHipR, kPelvisPart, 0.05, 0.05},      // hip bone
    {kPelvis, kHipL, kPelvisPart, 0.05, 0.05},      //
    {kWaist, kChest, kChestPart, 0.16, 0.11},       // thoracic spine
    {kChest, kShoulderR, kChestPart, 0.045, 0.04},  // collarbone
    {kChest, kShoulderL, kChestPart, 0.045, 0.04},  //
    {kChest, kNeck, kHeadPart, 0.03, 0.04},         // neck
    {kNeck, kHead, kHeadPart, 0.05, 0.06},          // skull
    {kHipR, kKneeR, kThighR, 0.10, 0.06},           // thigh
    {kKneeR, kFootR, kShinR, 0.06, 0.045},          // shank and foot
    {kHipL, kKneeL, kThighL, 0.10, 0.06},           //
    {kKneeL, kFootL, kShinL, 0.06, 0.045},          //
    {kShoulderR, kElbowR, kUpperR, 0.028, 0.035},   // upper arm
    {kElbowR, kHandR, kForeR, 0.022, 0.03},         // forearm and hand
    {kShoulderL, kElbowL, kUpperL, 0.028, 0.035},   //
    {kElbowL, kHandL, kForeL, 0.022, 0.03},         //
};
constexpr int32_t kBoneCount = static_cast<int32_t>(sizeof(kBones) / sizeof(kBones[0]));

// Each part's parent and the joint it hangs from.
constexpr int32_t kPartParent[kParts] = {-1,      kPelvisPart, kChestPart, kPelvisPart,
                                         kThighR, kPelvisPart, kThighL,    kChestPart,
                                         kUpperR, kChestPart,  kUpperL};
constexpr uint8_t kPartJoint[kParts] = {kPelvis, kWaist,     kChest,  kHipR,      kKneeR, kHipL,
                                        kKneeL,  kShoulderR, kElbowR, kShoulderL, kElbowL};

// A body's ranges, the angle between the two bones' far ends at their joint (180 straight), and
// which joints only fold one way; widened to every angle the frames reach.
struct RangeRow {
  double min_deg, max_deg, twist_deg, lean_deg;
  uint8_t parent, child;  // bones
  bool hinge;
};
constexpr RangeRow kRanges[] = {
    // the waist: the spine bends forward a little, and leans across hardly at all
    {130, 180, 0, 7, 0, 3, false},
    {110, 180, 90, 0, 3, 6, false},  // the neck: a quarter turn each way
    {60, 140, 0, 0, 1, 8, false},    // a hip: the thigh out to the side 45 degrees, in 30
    {35, 180, 0, 0, 8, 9, true},     // a knee
    {60, 140, 0, 0, 2, 10, false},   //
    {35, 180, 0, 0, 10, 11, true},   //
    {30, 175, 0, 0, 4, 12, false},   // a shoulder
    {25, 180, 0, 0, 12, 13, true},   // an elbow
    {30, 175, 0, 0, 5, 14, false},   //
    {25, 180, 0, 0, 14, 15, true},   //
};

// A joint is the point the frames turn its two parts about (`shared_point`, the landmark pulling
// lightly where they barely turn), kept near its landmark: a vertex animation's parts turn about
// loose pivots, the body's joints stay about where the anatomy puts them. The most the frames move
// a joint off its landmark, of the height: a limb's, the spine's (where a trunk bends is
// anatomy's).
constexpr double kPivotPull = 1e-3;
constexpr double kJointSlack = 0.06;
constexpr double kSpineSlack = 0.04;
constexpr double kLeastWidth = 0.5;  // the hips' and shoulders' least width, of the skeleton's
// How hard each joint keeps the skeleton's place against the point the frames turn its parts
// about (0: that point alone, within the slack; 1: the skeleton's). The spine holds hardest, the
// hips and shoulders a little: a vertex animation's trunk folds where no spine bends, its limbs
// turn about loose points, and the skeleton knows better where a body's joints are.
constexpr double kHold[kJoints] = {0, 0.35, 0.35, 0.35, 0, 0.25, 0, 0, 0.25,
                                   0, 0,    0.25, 0,    0, 0.25, 0, 0};

// Passes of the refinement by the frames' motions.
constexpr int32_t kRefinePasses = 4;
constexpr int32_t kLeastPart = 4;  // the fewest vertices a part's motion is worked out from
// A vertex may change to a part whose capsule holds it at most this many times as far as the
// nearest one's does.
constexpr double kRefineReach = 2.0;
constexpr double kLegTop = 0.02;  // a leg's skin reaches this far above the hips, of the height
constexpr double kHeadBelowNeck = 0.05;  // the head's skin starts this far below the neck joint
constexpr int32_t kSeamPasses = 8;       // passes that move skin off seams the tree does not join

// Shares of the height (`H`) the landmarks are found by.
constexpr double kCoreHeight = 0.62;  // the trunk's middle, where the paths start
constexpr double kFootBand = 0.08;    // a foot: within this of the lowest point
constexpr double kFootAhead =
    0.5;  // a foot: at most this far ahead or behind the middle (a stride)
constexpr double kHipBelowCrotch = 0.04;
constexpr double kHipAboveCrotch = 0.03;    // the hip joints, above the crotch
constexpr double kThighBelowCrotch = 0.05;  // the thighs' cross-section the hips sit over
constexpr double kShoulderBelowCrown = 0.18;
constexpr double kHandsAbove = 0.25;  // a hand reaches above this
constexpr double kElbowAlong = 0.45;  // of the path from shoulder to hand
constexpr double kWristAlong = 0.85;
constexpr double kArmBend = 1.6;  // an arm's way along the skin, at most this of the straight line
constexpr double kLegWidth = 0.12;  // a leg's skin, this far beyond its hip from the middle
constexpr double kArmSide = 0.03;   // an arm's skin keeps this far to its side of the middle
// An arm modelled as a piece of its own (no edge to the trunk): at least this share of the nodes,
// its top this near the shoulders' height or above and this tall, of the height (not a gun).
constexpr double kArmPieceShare = 0.12;
constexpr double kArmPieceTop = 0.06;
constexpr double kArmPieceTall = 0.3;
// Depths in the trunk's cross-section, from the back (0) to the front (1).
constexpr double kPelvisDepth = 0.30, kWaistDepth = 0.22, kChestDepth = 0.28, kNeckDepth = 0.42;

// The node graph: welded rest places and their edges.
struct Graph {
  std::vector<int32_t> node;                                // each vertex's node
  std::vector<Vec3> at;                                     // each node's place
  std::vector<std::vector<std::pair<int32_t, double>>> nb;  // neighbours, lengths
  std::vector<std::pair<int32_t, int32_t>> bridges;         // edges joining pieces, not the mesh's
};

// The nodes reached from `from` over the mesh's own edges (no bridges) without leaving `allow`.
std::vector<bool> flood(const Graph& g, int32_t from, const std::vector<bool>& allow) {
  std::vector<bool> in(g.at.size(), false);
  std::vector<int32_t> stack{from};
  in[from] = true;
  while (!stack.empty()) {
    const int32_t a = stack.back();
    stack.pop_back();
    for (const auto& [b, l] : g.nb[a]) {
      if (in[b] || !allow[b]) continue;
      bool bridge = false;
      for (const auto& [x, y] : g.bridges)
        bridge = bridge || (x == a && y == b) || (x == b && y == a);
      if (bridge) continue;
      in[b] = true;
      stack.push_back(b);
    }
  }
  return in;
}

Graph graph_of(const Animation& anim, std::span<const Vec3> rest) {
  Graph g;
  const int32_t nv = static_cast<int32_t>(rest.size());
  std::vector<int32_t> order(nv);
  for (int32_t v = 0; v < nv; ++v) order[v] = v;
  auto less = [&](int32_t i, int32_t j) {
    const Vec3 a = rest[i], b = rest[j];
    if (a.x != b.x) return a.x < b.x;
    if (a.y != b.y) return a.y < b.y;
    return a.z < b.z;
  };
  std::stable_sort(order.begin(), order.end(), less);
  g.node.assign(nv, 0);
  for (int32_t i = 0; i < nv; ++i) {
    if (i == 0 || less(order[i - 1], order[i])) g.at.push_back(rest[order[i]]);
    g.node[order[i]] = static_cast<int32_t>(g.at.size()) - 1;
  }
  const int32_t nn = static_cast<int32_t>(g.at.size());
  g.nb.resize(nn);
  for (size_t t = 0; t + 2 < anim.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = anim.triangles[t + e], j = anim.triangles[t + (e + 1) % 3];
      if (i >= static_cast<uint32_t>(nv) || j >= static_cast<uint32_t>(nv)) continue;
      const int32_t a = g.node[i], b = g.node[j];
      if (a == b) continue;
      const double l = length(sub(g.at[a], g.at[b]));
      g.nb[a].push_back({b, l});
      g.nb[b].push_back({a, l});
    }
  for (auto& l : g.nb) {
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end()), l.end());
  }
  // Pieces the mesh does not join (a gun, an eye) joined to the rest at their nearest nodes.
  std::vector<int32_t> piece(nn, -1);
  int32_t pieces = 0;
  for (int32_t s = 0; s < nn; ++s) {
    if (piece[s] >= 0) continue;
    std::vector<int32_t> stack{s};
    piece[s] = pieces;
    while (!stack.empty()) {
      const int32_t a = stack.back();
      stack.pop_back();
      for (const auto& [b, l] : g.nb[a])
        if (piece[b] < 0) piece[b] = pieces, stack.push_back(b);
    }
    ++pieces;
  }
  for (int32_t p = 1; p < pieces; ++p) {
    double best = std::numeric_limits<double>::max();
    int32_t ba = -1, bb = -1;
    for (int32_t a = 0; a < nn; ++a) {
      if (piece[a] != p) continue;
      for (int32_t b = 0; b < nn; ++b) {
        if (piece[b] >= p) continue;
        const double l = length(sub(g.at[a], g.at[b]));
        if (l < best) best = l, ba = a, bb = b;
      }
    }
    if (ba < 0) continue;
    g.nb[ba].push_back({bb, best});
    g.nb[bb].push_back({ba, best});
    g.bridges.push_back({ba, bb});
    for (int32_t a = 0; a < nn; ++a)
      if (piece[a] == p) piece[a] = 0;
  }
  return g;
}

// Shortest paths along the edges from `from`: each node's distance and the node before it.
struct Paths {
  std::vector<double> dist;
  std::vector<int32_t> prev;
};

Paths paths_from(const Graph& g, int32_t from, const std::vector<bool>* allow = nullptr) {
  const int32_t nn = static_cast<int32_t>(g.at.size());
  Paths p;
  p.dist.assign(nn, std::numeric_limits<double>::max());
  p.prev.assign(nn, -1);
  using Item = std::pair<double, int32_t>;
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
  p.dist[from] = 0;
  q.push({0, from});
  while (!q.empty()) {
    const auto [d, a] = q.top();
    q.pop();
    if (d > p.dist[a]) continue;
    for (const auto& [b, l] : g.nb[a])
      if ((!allow || (*allow)[b]) && d + l < p.dist[b])
        p.dist[b] = d + l, p.prev[b] = a, q.push({d + l, b});
  }
  return p;
}

// The path from node `to` back to the paths' start.
std::vector<int32_t> path_to(const Paths& p, int32_t to) {
  std::vector<int32_t> out;
  for (int32_t a = to; a >= 0; a = p.prev[a]) out.push_back(a);
  return out;
}

// The place `share` of the way along `path` by length.
Vec3 along(const Graph& g, const std::vector<int32_t>& path, double share) {
  if (path.size() < 2) return path.empty() ? Vec3{0, 0, 0} : g.at[path[0]];
  double total = 0;
  for (size_t i = 1; i < path.size(); ++i) total += length(sub(g.at[path[i]], g.at[path[i - 1]]));
  const double want = share * total;
  double run = 0;
  for (size_t i = 1; i < path.size(); ++i) {
    const double l = length(sub(g.at[path[i]], g.at[path[i - 1]]));
    if (run + l >= want && l > 0) {
      const double w = (want - run) / l;
      return mad(g.at[path[i - 1]], sub(g.at[path[i]], g.at[path[i - 1]]), w);
    }
    run += l;
  }
  return g.at[path.back()];
}

// The share `q` (0 to 1) of `values` in order (the nearest rank).
double quantile(std::vector<double> values, double q) {
  if (values.empty()) return 0;
  const double at = q * static_cast<double>(values.size() - 1);
  size_t k = static_cast<size_t>(at);
  if (at - static_cast<double>(k) >= 0.5) ++k;
  std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(k), values.end());
  return values[k];
}

// The model's frame: up, facing and the right-hand side, and where it stands.
struct Stance {
  Vec3 up{0, 1, 0}, fwd{1, 0, 0}, right{0, 0, 1};
  double base = 0, height = 1;  // the lowest point along up, the height
  double mid_side = 0, mid_fwd = 0;
  double h(const Vec3& p) const { return (dot(p, up) - base) / height; }
  double side(const Vec3& p) const { return dot(p, right) - mid_side; }
  double ahead(const Vec3& p) const { return dot(p, fwd); }
  Vec3 place(double side_off, double h_share, double ahead_at) const {
    return add(add(mul(right, mid_side + side_off), mul(up, base + h_share * height)),
               mul(fwd, ahead_at));
  }
};

}  // namespace

const Shape& anatomy_shape() {
  static const Shape s = [] {
    Shape out;
    out.name = "anatomy";
    const JointDef joints[kJoints] = {
        {"pelvis", 0, 0.56, -0.04},     {"waist", 0, 0.66, -0.05},
        {"chest", 0, 0.81, -0.04},      {"neck", 0, 0.87, -0.01},
        {"head", 0, 0.95, 0.01},        {"hip_r", 0.085, 0.52, 0},
        {"knee_r", 0.09, 0.285, 0.01},  {"foot_r", 0.09, 0.04, -0.01},
        {"hip_l", -0.085, 0.52, 0},     {"knee_l", -0.09, 0.285, 0.01},
        {"foot_l", -0.09, 0.04, -0.01}, {"shoulder_r", 0.12, 0.80, 0},
        {"elbow_r", 0.15, 0.63, 0},     {"hand_r", 0.16, 0.43, 0.02},
        {"shoulder_l", -0.12, 0.80, 0}, {"elbow_l", -0.15, 0.63, 0},
        {"hand_l", -0.16, 0.43, 0.02}};
    out.joints = kJoints;
    for (int32_t j = 0; j < kJoints; ++j) out.joint[j] = joints[j];
    out.bones = kBoneCount;
    for (int32_t b = 0; b < kBoneCount; ++b)
      out.bone[b] = {kBones[b].a, kBones[b].b, kBones[b].mass};
    // A part's other bones held to its first.
    const uint8_t held[][2] = {{0, 1}, {0, 2}, {3, 4}, {3, 5}, {6, 7}};
    for (const auto& h : held) out.limit[out.limits++] = {-1, -1, h[0], h[1], 0};
    for (const RangeRow& r : kRanges) {
      LimitDef l{r.min_deg, r.max_deg, r.parent, r.child, 0};
      l.twist_deg = r.twist_deg;
      l.lean_deg = r.lean_deg;
      out.limit[out.limits++] = l;
    }
    return out;
  }();
  return s;
}

bool anatomical_rig(const Animation& anim, const Derive& d, Rig& rig) {
  const int32_t nv = anim.verts;
  if (nv <= 0 || anim.frames.size() % static_cast<size_t>(nv) != 0) return false;
  const int32_t nf = static_cast<int32_t>(anim.frames.size() / nv);
  if (nf < 2 || anim.triangles.empty()) return false;
  const int32_t kf = nf < d.max_frames ? nf : (d.max_frames > 2 ? d.max_frames : 2);
  std::vector<int32_t> fidx(kf);
  for (int32_t k = 0; k < kf; ++k)
    fidx[k] = static_cast<int32_t>(static_cast<int64_t>(k) * (nf - 1) / (kf - 1));
  auto at = [&](int32_t k, int32_t v) {
    return anim.frames[static_cast<size_t>(fidx[k]) * nv + v];
  };
  const std::vector<Vec3> rest(anim.frames.begin(), anim.frames.begin() + nv);

  // The model's frame.
  Stance body;
  body.up = {0, 1, 0};
  const Vec3 level = sub(anim.forward, mul(body.up, dot(anim.forward, body.up)));
  if (!(dot(level, level) > 1e-12)) return false;  // which way it faces is the game's to say
  body.fwd = normalized(level);
  body.right = normalized(cross(body.fwd, body.up));
  double lo = std::numeric_limits<double>::max(), hi = -lo;
  std::vector<double> sides, aheads;
  for (const Vec3& p : rest) {
    lo = std::min(lo, dot(p, body.up));
    hi = std::max(hi, dot(p, body.up));
    sides.push_back(dot(p, body.right));
    aheads.push_back(dot(p, body.fwd));
  }
  body.base = lo;
  body.height = hi - lo;
  if (!(body.height > 0)) return false;
  body.mid_side = quantile(sides, 0.5);
  body.mid_fwd = quantile(aheads, 0.5);
  const double H = body.height;

  // Landmarks along the skin.
  const Graph g = graph_of(anim, rest);
  const int32_t nn = static_cast<int32_t>(g.at.size());
  // The mesh's pieces (joined by its own edges, not the graph's bridges): a head, an arm or a gun
  // may be one of its own, and the trunk is the biggest.
  std::vector<int32_t> piece_of(nn, -1);
  std::vector<int32_t> piece_n;
  {
    const std::vector<bool> all(nn, true);
    for (int32_t a = 0; a < nn; ++a) {
      if (piece_of[a] >= 0) continue;
      const std::vector<bool> in = flood(g, a, all);
      const int32_t id = static_cast<int32_t>(piece_n.size());
      piece_n.push_back(0);
      for (int32_t b = 0; b < nn; ++b)
        if (in[b]) piece_of[b] = id, ++piece_n[id];
    }
  }
  const int32_t trunk_piece =
      static_cast<int32_t>(std::max_element(piece_n.begin(), piece_n.end()) - piece_n.begin());
  // The core on the trunk's piece: an arm hanging in front of the belly is no trunk.
  const Vec3 core_at = body.place(0, kCoreHeight, body.mid_fwd);
  int32_t core = -1;
  for (int32_t a = 0; a < nn; ++a)
    if (piece_of[a] == trunk_piece &&
        (core < 0 || length(sub(g.at[a], core_at)) < length(sub(g.at[core], core_at))))
      core = a;
  const Paths from_core = paths_from(g, core);
  // The middle of a limb near a point on its skin: the mean of the limb's nodes within `r`.
  auto inward = [&](const Vec3& p, const std::vector<int32_t>& limb, double r) {
    Vec3 sum{0, 0, 0};
    int32_t n = 0;
    for (const int32_t a : limb)
      if (length(sub(g.at[a], p)) < r) sum = add(sum, g.at[a]), ++n;
    return n >= 2 ? mul(sum, 1.0 / n) : p;
  };
  std::array<Vec3, kJoints> lm{};
  int32_t foot_node[2] = {-1, -1};
  for (int32_t s = 0; s < 2; ++s) {
    const double sg = s == 0 ? 1 : -1;
    for (int32_t a = 0; a < nn; ++a) {
      const Vec3 p = g.at[a];
      if (body.h(p) >= kFootBand || body.side(p) * sg <= 0 || std::abs(body.side(p)) > 0.3 * H ||
          std::abs(body.ahead(p) - body.mid_fwd) > kFootAhead * H || from_core.dist[a] > 1e300)
        continue;
      if (foot_node[s] < 0 || from_core.dist[a] > from_core.dist[foot_node[s]]) foot_node[s] = a;
    }
    if (foot_node[s] < 0) return false;
  }
  const std::vector<int32_t> foot_path[2] = {path_to(from_core, foot_node[0]),
                                             path_to(from_core, foot_node[1])};
  // The crotch: the first node the two paths up from the feet share.
  int32_t crotch = -1;
  {
    std::vector<bool> on_other(nn, false);
    for (const int32_t a : foot_path[1]) on_other[a] = true;
    for (const int32_t a : foot_path[0])
      if (on_other[a]) {
        crotch = a;
        break;
      }
  }
  if (crotch < 0) return false;
  double hip_h = 0, hip_side = 0, hip_mid = 0;
  for (int32_t s = 0; s < 2; ++s) {
    const double sg = s == 0 ? 1 : -1;
    const std::vector<int32_t>& fp = foot_path[s];
    const double want = from_core.dist[crotch] + kHipBelowCrotch * H;
    size_t hip_i = 0;
    double best = std::numeric_limits<double>::max();
    for (size_t i = 0; i < fp.size(); ++i) {
      if (fp[i] == crotch) break;
      const double e = std::abs(from_core.dist[fp[i]] - want);
      if (e < best) best = e, hip_i = i;
    }
    // The leg: the skin reached from the foot over the mesh's own edges, below the crotch and on
    // this side of it (a hanging forearm beside the thigh is another piece, or above).
    const double crotch_h = body.h(g.at[crotch]), crotch_side = body.side(g.at[crotch]);
    std::vector<bool> below(nn, false);
    for (int32_t a = 0; a < nn; ++a)
      below[a] = body.h(g.at[a]) < crotch_h && (body.side(g.at[a]) - crotch_side) * sg > 0;
    const std::vector<bool> leg_skin = flood(g, foot_node[s], below);
    std::vector<int32_t> leg;
    for (int32_t a = 0; a < nn; ++a)
      if (leg_skin[a]) leg.push_back(a);
    const std::vector<int32_t> leg_path(fp.begin(),
                                        fp.begin() + static_cast<std::ptrdiff_t>(hip_i) + 1);
    const Joint hip = s == 0 ? kHipR : kHipL, knee = s == 0 ? kKneeR : kKneeL,
                foot = s == 0 ? kFootR : kFootL;
    // The hip over the middle of the thigh's cross-section just below the crotch, on this side
    // of it, a little above the crotch.
    {
      std::vector<double> side, ahead;
      for (double band : {0.03, 0.05, 0.08}) {
        side.clear();
        ahead.clear();
        for (const int32_t a : leg) {
          const Vec3 p = g.at[a];
          if (std::abs(body.h(p) - (crotch_h - kThighBelowCrotch)) < band)
            side.push_back(body.side(p)), ahead.push_back(body.ahead(p));
        }
        if (side.size() >= 3) break;
      }
      lm[hip] = side.empty() ? g.at[fp[hip_i]]
                             : body.place(quantile(side, 0.5), crotch_h + kHipAboveCrotch,
                                          quantile(ahead, 0.5));
    }
    // The knee where the leg is halfway down from the hip to the foot (a path along the skin
    // can wander round a thigh; the height cannot).
    Vec3 knee_at = along(g, leg_path, 0.5);
    {
      const double want_h = (body.h(g.at[fp[hip_i]]) + body.h(g.at[foot_node[s]])) / 2;
      double near = std::numeric_limits<double>::max();
      for (size_t i = 1; i < leg_path.size(); ++i) {
        const Vec3 p0 = g.at[leg_path[i - 1]], p1 = g.at[leg_path[i]];
        const double h0 = body.h(p0), h1 = body.h(p1);
        if ((h0 - want_h) * (h1 - want_h) <= 0 && h0 != h1) {
          knee_at = mad(p0, sub(p1, p0), (want_h - h0) / (h1 - h0));
          break;
        }
        const double e = std::abs(h1 - want_h);
        if (e < near) near = e, knee_at = p1;
      }
    }
    lm[knee] = inward(knee_at, leg, 0.06 * H);
    lm[foot] = inward(mad(g.at[foot_node[s]], body.up, 0.04 * H), leg, 0.07 * H);
    hip_h += body.h(lm[hip]) / 2;
    hip_side += sg * body.side(lm[hip]) / 2;
    hip_mid += body.side(lm[hip]) / 2;
  }
  // The hips level and mirrored about the middle.
  hip_side = std::max(hip_side, 0.05 * H);
  lm[kHipR] = body.place(hip_mid + hip_side, hip_h, body.ahead(lm[kHipR]));
  lm[kHipL] = body.place(hip_mid - hip_side, hip_h, body.ahead(lm[kHipL]));
  // The arms.
  int32_t crown = 0;
  for (int32_t a = 1; a < nn; ++a)
    if (dot(g.at[a], body.up) > dot(g.at[crown], body.up)) crown = a;
  const double shoulder_h = body.h(g.at[crown]) - kShoulderBelowCrown;
  // A head of its own piece is no arm's: a head tilted onto a shoulder took its arm's hand.
  const int32_t head_piece = piece_of[crown] == trunk_piece ? -1 : piece_of[crown];
  // An arm of its own piece on each side: the biggest that reaches up to the shoulders.
  int32_t arm_piece[2] = {-1, -1};
  for (int32_t q = 0; q < static_cast<int32_t>(piece_n.size()); ++q) {
    if (q == trunk_piece || q == head_piece || piece_n[q] < kArmPieceShare * nn) continue;
    double top = -1e300, bottom = 1e300, side = 0;
    for (int32_t a = 0; a < nn; ++a)
      if (piece_of[a] == q) {
        top = std::max(top, body.h(g.at[a]));
        bottom = std::min(bottom, body.h(g.at[a]));
        side += body.side(g.at[a]);
      }
    if (top < shoulder_h - kArmPieceTop || top - bottom < kArmPieceTall) continue;
    const int32_t s = side > 0 ? 0 : 1;
    if (arm_piece[s] < 0 || piece_n[q] > piece_n[arm_piece[s]]) arm_piece[s] = q;
  }
  const double leg_band = hip_side + kLegWidth * H;
  double sh_h = 0, sh_side = 0, sh_mid = 0;
  std::vector<bool> on_leg(nn, false);
  for (const auto& fp : foot_path)
    for (const int32_t a : fp) on_leg[a] = true;
  for (int32_t s = 0; s < 2; ++s) {
    const double sg = s == 0 ? 1 : -1;
    double edge = 0;
    for (int32_t a = 0; a < nn; ++a) {
      const Vec3 p = g.at[a];
      if (std::abs(body.h(p) - shoulder_h) < 0.04 && body.side(p) * sg > 0 &&
          std::abs(body.ahead(p) - body.mid_fwd) < 0.2 * H)
        edge = std::max(edge, std::abs(body.side(p)));
    }
    if (edge == 0) edge = 0.15 * H;
    const Vec3 sh_at =
        body.place(sg * std::max(edge - 0.05 * H, 0.06 * H), shoulder_h, body.mid_fwd);
    // The shoulder: the node nearest its place, on the arm's own piece where it has one, never
    // on a head's.
    int32_t sh = -1;
    for (int32_t a = 0; a < nn; ++a) {
      if (arm_piece[s] >= 0 ? piece_of[a] != arm_piece[s] : piece_of[a] == head_piece) continue;
      if (sh < 0 || length(sub(g.at[a], sh_at)) < length(sub(g.at[sh], sh_at))) sh = a;
    }
    if (sh < 0) return false;
    // The hand: on the arm's own side of the body, never among the legs (below the crotch, within
    // a leg's reach of the middle), the node farthest from the shoulder in a straight line whose
    // way along the skin is not much longer (an arm, not a way round the trunk).
    std::vector<bool> own(nn, false);
    for (int32_t a = 0; a < nn; ++a) {
      const Vec3 p = g.at[a];
      const bool leg = body.h(p) < body.h(g.at[crotch]) && std::abs(body.side(p)) < leg_band;
      if (arm_piece[s] >= 0) {
        own[a] = piece_of[a] == arm_piece[s];
        continue;
      }
      own[a] = a == sh || (piece_of[a] != head_piece && body.h(p) > kHandsAbove &&
                           body.side(p) * sg > kArmSide * H && !leg && !on_leg[a]);
    }
    const Paths from_sh = paths_from(g, sh, &own);
    int32_t hand = -1;
    double reach_best = 0;
    for (int32_t a = 0; a < nn; ++a) {
      if (!own[a] || from_sh.dist[a] > 1e300) continue;
      const double e = length(sub(g.at[a], g.at[sh]));
      if (from_sh.dist[a] > kArmBend * e + 0.05 * H) continue;
      if (e > reach_best) reach_best = e, hand = a;
    }
    if (hand < 0 || hand == sh) return false;
    std::vector<int32_t> arm_path = path_to(from_sh, hand);
    std::reverse(arm_path.begin(), arm_path.end());
    std::vector<int32_t> arm;
    for (int32_t a = 0; a < nn; ++a)
      if (body.side(g.at[a]) * sg > 0 && body.h(g.at[a]) > kHandsAbove &&
          from_core.dist[a] >= from_core.dist[sh] - 0.02 * H)
        arm.push_back(a);
    const Joint shoulder = s == 0 ? kShoulderR : kShoulderL, elbow = s == 0 ? kElbowR : kElbowL,
                hand_j = s == 0 ? kHandR : kHandL;
    lm[shoulder] = inward(g.at[sh], arm, 0.07 * H);
    lm[elbow] = inward(along(g, arm_path, kElbowAlong), arm, 0.06 * H);
    lm[hand_j] = inward(along(g, arm_path, kWristAlong), arm, 0.06 * H);
    sh_h += body.h(lm[shoulder]) / 2;
    sh_side += sg * body.side(lm[shoulder]) / 2;
    sh_mid += body.side(lm[shoulder]) / 2;
  }
  sh_side = std::max(sh_side, 0.06 * H);
  lm[kShoulderR] = body.place(sh_mid + sh_side, sh_h, body.ahead(lm[kShoulderR]));
  lm[kShoulderL] = body.place(sh_mid - sh_side, sh_h, body.ahead(lm[kShoulderL]));
  // The spine at its depth in the trunk's cross-section (the trunk: nodes within the hips' and
  // shoulders' sides of the middle), the head above the neck.
  const double trunk_side = std::max(0.11 * H, 0.8 * std::min(hip_side, sh_side));
  auto section = [&](double h_share, double depth, double mid) {
    std::vector<double> ahead, side;
    for (double band : {0.04, 0.07, 0.1, 0.15}) {
      ahead.clear();
      side.clear();
      for (int32_t a = 0; a < nn; ++a) {
        const Vec3 p = g.at[a];
        if (std::abs(body.side(p) - mid) < trunk_side && std::abs(body.h(p) - h_share) < band)
          ahead.push_back(body.ahead(p)), side.push_back(body.side(p));
      }
      if (ahead.size() >= 3) break;
    }
    const double back = quantile(ahead, 0.08), front = quantile(ahead, 0.92);
    return body.place(mid, h_share, back + depth * (front - back));
  };
  lm[kPelvis] = section(hip_h + kHipBelowCrotch, kPelvisDepth, hip_mid);
  lm[kChest] = section(sh_h + 0.02, kChestDepth, sh_mid);
  lm[kWaist] =
      section((body.h(lm[kPelvis]) + body.h(lm[kChest])) / 2, kWaistDepth, (hip_mid + sh_mid) / 2);
  lm[kNeck] = section(sh_h + 0.06, kNeckDepth, sh_mid);
  {
    std::vector<double> ahead, side;
    for (int32_t a = 0; a < nn; ++a)
      if (dot(g.at[a], body.up) > dot(lm[kNeck], body.up))
        ahead.push_back(body.ahead(g.at[a])), side.push_back(body.side(g.at[a]));
    if (ahead.empty()) return false;
    lm[kHead] =
        body.place(quantile(side, 0.5), (body.h(lm[kNeck]) + body.h(g.at[crown])) / 2 + 0.02,
                   quantile(ahead, 0.5));
  }

  // Each vertex's part: first the capsule it lies deepest in, then the part whose motion over the
  // frames carries it best among those near it.
  std::vector<std::array<double, kParts>> reach(nv);
  std::vector<uint8_t> part(nv, 0);
  for (int32_t v = 0; v < nv; ++v) {
    reach[v].fill(std::numeric_limits<double>::max());
    for (int32_t b = 0; b < kBoneCount; ++b) {
      const Vec3 a = lm[kBones[b].a], e = lm[kBones[b].b];
      const Vec3 ae = sub(e, a);
      const double l2 = dot(ae, ae);
      double t = l2 > 0 ? dot(sub(rest[v], a), ae) / l2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      const double dd = length(sub(rest[v], mad(a, ae, t))) / (kBones[b].girth * H);
      double& r = reach[v][kBones[b].part];
      r = dd < r ? dd : r;
    }
    int32_t best = 0;
    for (int32_t p = 1; p < kParts; ++p)
      if (reach[v][p] < reach[v][best]) best = p;
    part[v] = static_cast<uint8_t>(best);
  }
  // Skin above the hips is never a leg's, and skin well below the neck never the head's, however
  // the frames move it (a head sunk between broad shoulders would take the shoulders' tops).
  auto may_take = [&](int32_t p, int32_t v) {
    if (leg_part(p)) return body.h(rest[v]) <= hip_h + kLegTop;
    if (p == kHeadPart) return body.h(rest[v]) >= body.h(lm[kNeck]) - kHeadBelowNeck;
    return true;
  };
  std::vector<std::vector<Motion>> motion(kParts, std::vector<Motion>(kf));
  auto motions = [&] {
    for (int32_t p = 0; p < kParts; ++p) {
      std::vector<Vec3> from, to;
      for (int32_t v = 0; v < nv; ++v)
        if (part[v] == p) from.push_back(rest[v]);
      for (int32_t k = 0; k < kf; ++k) {
        to.clear();
        for (int32_t v = 0; v < nv; ++v)
          if (part[v] == p) to.push_back(at(k, v));
        motion[p][k] = best_motion(from, to);
      }
    }
  };
  std::array<int32_t, kParts> count{};
  auto counts = [&] {
    count.fill(0);
    for (int32_t v = 0; v < nv; ++v) ++count[part[v]];
  };
  counts();
  // A part the capsules left (nearly) bare takes the vertices nearest its own capsule from parts
  // that can spare them.
  for (int32_t p = 0; p < kParts; ++p) {
    std::vector<std::pair<double, int32_t>> near;
    for (int32_t v = 0; v < nv; ++v)
      if (part[v] != p) near.emplace_back(reach[v][p], v);
    std::sort(near.begin(), near.end());
    for (const auto& [r, v] : near) {
      if (count[p] >= kLeastPart) break;
      if (count[part[v]] <= 2 * kLeastPart) continue;
      --count[part[v]];
      ++count[p];
      part[v] = static_cast<uint8_t>(p);
    }
    if (count[p] < kLeastPart) return false;
  }
  for (int32_t pass = 0; pass < kRefinePasses; ++pass) {
    motions();
    bool changed = false;
    for (int32_t v = 0; v < nv; ++v) {
      double nearest = std::numeric_limits<double>::max();
      for (int32_t p = 0; p < kParts; ++p) nearest = std::min(nearest, reach[v][p]);
      int32_t best = part[v];
      double best_e = std::numeric_limits<double>::max();
      for (int32_t p = 0; p < kParts; ++p) {
        if (reach[v][p] > kRefineReach * nearest && p != part[v]) continue;
        if (p != part[v] && !may_take(p, v)) continue;
        double e = 0;
        for (int32_t k = 0; k < kf; ++k) {
          const Vec3 dd = sub(apply(motion[p][k], rest[v]), at(k, v));
          e += dot(dd, dd);
        }
        if (e < best_e) best_e = e, best = p;
      }
      if (best != part[v] && count[part[v]] > kLeastPart) {
        --count[part[v]];
        ++count[best];
        part[v] = static_cast<uint8_t>(best);
        changed = true;
      }
    }
    if (!changed) break;
  }
  // Seams: skin joining two parts the tree does not join (a shin to the pelvis, the head to the
  // pelvis) tears at two joints at once, so a vertex on one moves to the neighbour's part that
  // leaves it the fewest such neighbours, the frames' best among equals.
  {
    std::vector<std::vector<int32_t>> next(nv);  // each vertex's neighbours along the skin
    for (size_t t = 0; t + 2 < anim.triangles.size(); t += 3)
      for (int e = 0; e < 3; ++e) {
        const uint32_t i = anim.triangles[t + e], j = anim.triangles[t + (e + 1) % 3];
        if (i >= static_cast<uint32_t>(nv) || j >= static_cast<uint32_t>(nv) || i == j) continue;
        next[i].push_back(static_cast<int32_t>(j));
        next[j].push_back(static_cast<int32_t>(i));
      }
    {
      // The copies of one place (a seam in the skin's texture) are neighbours too.
      std::vector<int32_t> order(nv);
      for (int32_t v = 0; v < nv; ++v) order[v] = v;
      std::stable_sort(order.begin(), order.end(),
                       [&](int32_t i, int32_t j) { return g.node[i] < g.node[j]; });
      for (int32_t i = 0; i < nv;) {
        int32_t k = i;
        while (k < nv && g.node[order[k]] == g.node[order[i]]) ++k;
        for (int32_t a = i; a < k; ++a)
          for (int32_t b = i; b < k; ++b)
            if (a != b) next[order[a]].push_back(order[b]);
        i = k;
      }
    }
    auto joined = [](int32_t p, int32_t q) {
      return p == q || kPartParent[p] == q || kPartParent[q] == p;
    };
    for (int32_t pass = 0; pass < kSeamPasses; ++pass) {
      motions();
      bool changed = false;
      for (int32_t v = 0; v < nv; ++v) {
        auto torn = [&](int32_t c) {
          int32_t n = 0;
          for (int32_t w : next[v]) n += joined(c, part[w]) ? 0 : 1;
          return n;
        };
        const int32_t now = torn(part[v]);
        if (now == 0) continue;
        int32_t best = part[v], best_torn = now;
        double best_e = std::numeric_limits<double>::max();
        for (int32_t w : next[v]) {
          const int32_t c = part[w];
          if (c == part[v] || !may_take(c, v)) continue;
          const int32_t n = torn(c);
          if (n > best_torn) continue;
          double e = 0;
          for (int32_t k = 0; k < kf; ++k) {
            const Vec3 dd = sub(apply(motion[c][k], rest[v]), at(k, v));
            e += dot(dd, dd);
          }
          if (n < best_torn || e < best_e) best = c, best_torn = n, best_e = e;
        }
        if (best != part[v] && best_torn < now && count[part[v]] > kLeastPart) {
          --count[part[v]];
          ++count[best];
          part[v] = static_cast<uint8_t>(best);
          changed = true;
        }
      }
      if (!changed) break;
    }
  }
  motions();

  // The joints the frames bend: the point both parts carry alike, held to the landmark where they
  // barely bend it.
  std::array<Vec3, kJoints> jt = lm;
  for (int32_t p = 1; p < kParts; ++p) {
    const int32_t j = kPartJoint[p];
    const bool spine = p == kChestPart || p == kHeadPart;
    const Vec3 pivot = shared_point(motion[kPartParent[p]], motion[p], lm[j], kPivotPull).at;
    const Vec3 off = mul(sub(pivot, lm[j]), 1 - kHold[j]);
    const double moved = length(off), most = (spine ? kSpineSlack : kJointSlack) * H;
    jt[j] = moved > most ? mad(lm[j], off, most / moved) : pivot;
    // The hips and shoulders keep at least half the skeleton's width: a limb the frames swing
    // about the trunk's middle would pull its pivot in past the trunk's own.
    if (j == kHipR || j == kHipL || j == kShoulderR || j == kShoulderL) {
      const double mid = j == kHipR || j == kHipL ? hip_mid : sh_mid;
      const double want = body.side(lm[j]) - mid, have = body.side(jt[j]) - mid;
      if (have * want < kLeastWidth * want * want)
        jt[j] = body.place(mid + kLeastWidth * want, body.h(jt[j]), body.ahead(jt[j]));
    }
  }
  // The pelvis between the hips at its depth, as the landmarks put it, moved with them.
  {
    const Vec3 shift = mul(add(sub(jt[kHipR], lm[kHipR]), sub(jt[kHipL], lm[kHipL])), 0.5);
    jt[kPelvis] = add(lm[kPelvis], shift);
  }
  // Seen from in front, the spine is one straight line from the pelvis to the neck and the
  // shoulders sit square on it: a skeleton's spine curves only fore and aft, and its collars
  // leave the top of it alike to each side. The line may lean and the shoulders may tilt.
  {
    const Vec3 a = jt[kPelvis], ae = sub(jt[kNeck], a);
    const double rise = dot(ae, body.up);
    if (rise > 0)
      for (const int32_t j : {kWaist, kChest}) {
        const double t = dot(sub(jt[j], a), body.up) / rise;  // how far up the line, by height
        jt[j] = mad(jt[j], body.right, dot(sub(mad(a, ae, t), jt[j]), body.right));
      }
    const Vec3 mid = mul(add(jt[kShoulderR], jt[kShoulderL]), 0.5);
    const Vec3 square = mul(body.right, dot(sub(jt[kChest], mid), body.right));
    jt[kShoulderR] = add(jt[kShoulderR], square);
    jt[kShoulderL] = add(jt[kShoulderL], square);
  }

  // The rig.
  Rig out;
  out.shape = anatomy_shape();
  Shape& s = out.shape;
  out.rest = rest;
  {
    Vec3 blo = rest[0], bhi = rest[0];
    for (const Vec3& p : rest) {
      blo = {std::min(blo.x, p.x), std::min(blo.y, p.y), std::min(blo.z, p.z)};
      bhi = {std::max(bhi.x, p.x), std::max(bhi.y, p.y), std::max(bhi.z, p.z)};
    }
    out.size = length(sub(bhi, blo));
  }
  out.frames_read = kf;
  out.parts = kParts;
  out.part = part;
  for (int32_t p = 0; p < kMaxParts; ++p)
    out.parent[p] = static_cast<int8_t>(p < kParts ? kPartParent[p] : -1);
  for (int32_t b = 0; b < kBoneCount; ++b) out.part_of[b] = kBones[b].part;
  // A joint's parts: the part a bone of it belongs to, two where it joins a part to its parent.
  for (int32_t j = 0; j < kJoints; ++j) {
    out.joint_rest[j] = jt[j];
    int32_t pa = -1, pb = -1;
    for (int32_t b = 0; b < kBoneCount; ++b) {
      if (kBones[b].a != j && kBones[b].b != j) continue;
      const int32_t p = kBones[b].part;
      if (pa < 0)
        pa = p;
      else if (p != pa && pb < 0)
        pb = p;
    }
    out.joint_parts[j] = static_cast<uint8_t>(pb < 0 ? 1 : 2);
    out.joint_part[j] = {static_cast<uint8_t>(pa), static_cast<uint8_t>(pb < 0 ? pa : pb)};
  }
  // Ranges: the body's, widened to every angle the frames reach; one-way joints fold the side the
  // frames fold them, or a body's way (knees back, elbows forward) where the frames do not say.
  auto joint_in = [&](int32_t j, int32_t k) {
    const Vec3 r = out.joint_rest[j];
    Vec3 w = apply(motion[out.joint_part[j][0]][k], r);
    if (out.joint_parts[j] == 2) w = mul(add(w, apply(motion[out.joint_part[j][1]][k], r)), 0.5);
    return w;
  };
  for (int32_t i = 0; i < s.limits; ++i) {
    LimitDef& l = s.limit[i];
    if (l.min_deg < 0) continue;
    const BoneRow& pb = kBones[l.parent];
    const BoneRow& cb = kBones[l.child];
    const int32_t j = cb.a;
    const int32_t pf = pb.a == j ? pb.b : pb.a;
    const int32_t cf = cb.b;
    const Bend bend =
        bend_of(kf, joint_in, motion[pb.part], out.joint_rest[j], out.joint_rest[pf], j, pf, cf);
    if (bend.fewest_deg <= bend.most_deg) {
      l.min_deg = std::max(0.0, std::min(l.min_deg, bend.fewest_deg - d.widen_deg));
      l.max_deg = std::min(180.0, std::max(l.max_deg, bend.most_deg + d.widen_deg));
    }
    bool hinge = false;
    for (const RangeRow& r : kRanges)
      if (r.parent == l.parent && r.child == l.child) hinge = r.hinge;
    if (!hinge) continue;
    Vec3 fold = bend.one_side ? bend.fold : Vec3{0, 0, 0};
    if (dot(fold, fold) == 0) {
      const bool knee = l.child == 9 || l.child == 11;
      const Vec3 line = normalized(sub(out.joint_rest[j], out.joint_rest[pf]));
      const Vec3 way = knee ? mul(body.fwd, -1) : body.fwd;
      fold = mad(way, line, -dot(way, line));
    }
    if (dot(fold, fold) > 1e-12) {
      l.hinge = 1;
      l.fold = normalized(fold);
    }
  }
  // Masses: the body's shares (the shape's), scaled to the model's size like the derived rig's
  // volumes (a share only matters against the others).
  // Ties across parts the tree does not join.
  std::vector<int32_t> parent(kParts);
  for (int32_t p = 0; p < kParts; ++p) parent[p] = kPartParent[p];
  out.ties = rig_ties(anim, fidx, out.part, out.rest, parent);
  out.mismatch = 0;
  for (int32_t p = 0; p < kParts; ++p) {
    double e = 0;
    int32_t n = 0;
    for (int32_t v = 0; v < nv; ++v) {
      if (part[v] != p) continue;
      for (int32_t k = 0; k < kf; ++k) {
        const Vec3 dd = sub(apply(motion[p][k], rest[v]), at(k, v));
        e += dot(dd, dd);
        ++n;
      }
    }
    const double mm = n > 0 ? std::sqrt(e / n) / out.size : 0;
    out.mismatch = mm > out.mismatch ? mm : out.mismatch;
  }
  for (int32_t j = 0; j < kJoints; ++j)
    if (!finite(jt[j])) return false;
  out.derived = true;
  out.anatomical = true;
  out.why = "";
  rig = std::move(out);
  return true;
}

}  // namespace ge::ragdoll
