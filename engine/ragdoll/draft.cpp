// ge:summary Reads a person out of the tree of parts a mesh's frames show, and marks its joints
// ge:keywords ragdoll draft human marks hands feet toes reach tree path pelvis spine limb
// ge:skill assets
// ge:test tests/ragdoll_marks_test.cpp
#include "ragdoll/draft.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/math.hpp"
#include "ragdoll/derive.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

using Skin3 = std::vector<Vec3>;

double reach_of(const Skin3& skin, const Vec3& from) {
  double far = 0;
  for (const Vec3& p : skin) far = std::max(far, length(sub(p, from)));
  return far;
}

// The middle of the skin that lies `share` of the way out from `from`.
Vec3 middle_at(const Skin3& skin, const Vec3& from, double share) {
  const double far = reach_of(skin, from);
  Vec3 sum{0, 0, 0};
  double n = 0;
  for (double band = 0.12; n < 3 && band < 1; band *= 1.6) {
    sum = {0, 0, 0}, n = 0;
    for (const Vec3& p : skin)
      if (std::fabs(length(sub(p, from)) / std::max(far, 1e-9) - share) < band)
        sum = add(sum, p), n += 1;
  }
  return n > 0 ? mul(sum, 1 / n) : from;
}

// Where two parts are nearest each other.
Vec3 nearest_between(const Skin3& a, const Skin3& b) {
  double best = 1e30;
  Vec3 at{0, 0, 0};
  for (const Vec3& p : a)
    for (const Vec3& q : b)
      if (const double d = length(sub(p, q)); d < best) best = d, at = mul(add(p, q), 0.5);
  return at;
}

struct Tree {
  int32_t parts = 0;
  std::array<Skin3, kMaxParts> skin;
  std::array<Vec3, kMaxParts> middle{};
  std::array<int32_t, kMaxParts> parent{};
  std::array<Vec3, kMaxParts> joint{};  // to the parent
  Skin3 whole;
  double low = 0, height = 0;

  int32_t depth(int32_t i) const {
    int32_t d = 0;
    while ((i = parent[static_cast<size_t>(i)]) >= 0) ++d;
    return d;
  }
  // The parts from `a` to `b`, both among them.
  std::vector<int32_t> path(int32_t a, int32_t b) const {
    std::vector<int32_t> up{a}, down{b};
    while (up.back() != down.back()) {
      std::vector<int32_t>& deep = depth(up.back()) >= depth(down.back()) ? up : down;
      deep.push_back(parent[static_cast<size_t>(deep.back())]);
    }
    up.insert(up.end(), down.rbegin() + 1, down.rend());
    return up;
  }
  Vec3 between(int32_t a, int32_t b) const {
    return joint[static_cast<size_t>(parent[static_cast<size_t>(a)] == b ? a : b)];
  }
  std::vector<int32_t> ends() const {
    std::vector<int32_t> out;
    for (int32_t i = 0; i < parts; ++i) {
      int32_t beside = parent[static_cast<size_t>(i)] >= 0 ? 1 : 0;
      for (int32_t k = 0; k < parts; ++k) beside += parent[static_cast<size_t>(k)] == i ? 1 : 0;
      if (beside == 1) out.push_back(i);
    }
    return out;
  }
};

// A limb: the joints on its way out, and the skin past each.
struct Limb {
  std::vector<Vec3> joint;
  Skin3 skin;  // all of it
  Vec3 root, bend, wrist, tip;
};

Limb limb_of(const Tree& t, const std::vector<int32_t>& way) {  // way[0] is the trunk's part
  Limb l;
  for (size_t i = 0; i + 1 < way.size(); ++i) {
    l.joint.push_back(t.between(way[i], way[i + 1]));
    const Skin3& s = t.skin[static_cast<size_t>(way[i + 1])];
    l.skin.insert(l.skin.end(), s.begin(), s.end());
  }
  l.root = l.joint.front();
  return l;
}

// The one of `l`'s joints that parts the way root..end nearest to `share`, or `else_at`.
Vec3 joint_near(const Limb& l, const Vec3& root, const Vec3& end, double share, double slack,
                const Vec3& else_at) {
  double best = slack;
  Vec3 at = else_at;
  for (size_t i = 1; i < l.joint.size(); ++i) {
    const double a = length(sub(l.joint[i], root)), b = length(sub(end, l.joint[i]));
    const double off = std::fabs(a / std::max(a + b, 1e-9) - share);
    if (off < best) best = off, at = l.joint[i];
  }
  return at;
}

Tree tree_of(const Rig& rig) {
  Tree t;
  t.parts = rig.parts;
  t.whole = rig.rest;
  double hi = -1e30;
  t.low = 1e30;
  for (size_t v = 0; v < rig.rest.size(); ++v) {
    t.skin[rig.part[v]].push_back(rig.rest[v]);
    t.low = std::min(t.low, rig.rest[v].y);
    hi = std::max(hi, rig.rest[v].y);
  }
  t.height = hi - t.low;
  for (int32_t i = 0; i < t.parts; ++i) {
    const auto k = static_cast<size_t>(i);
    t.parent[k] = rig.parent[k] < 0 ? -1 : int32_t{static_cast<uint8_t>(rig.parent[k])};
    for (const Vec3& p : t.skin[k]) t.middle[k] = add(t.middle[k], p);
    if (!t.skin[k].empty())
      t.middle[k] = mul(t.middle[k], 1.0 / static_cast<double>(t.skin[k].size()));
    bool found = t.parent[k] < 0;
    for (size_t j = 0; j < static_cast<size_t>(rig.shape.joints); ++j) {
      if (rig.joint_parts[j] != 2) continue;
      const int32_t a = rig.joint_part[j][0], b = rig.joint_part[j][1];
      if ((a == i && b == t.parent[k]) || (b == i && a == t.parent[k]))
        found = true, t.joint[k] = rig.joint_rest[j];
    }
    if (!found) t.joint[k] = nearest_between(t.skin[k], t.skin[static_cast<size_t>(t.parent[k])]);
  }
  return t;
}

}  // namespace

bool draft_human(const MeshFrames& mesh, const Vec3& forward, Skeleton& out,
                 const DraftKnown& known) {
  const auto n = static_cast<size_t>(mesh.verts);
  const auto marked = mesh.at.subspan(static_cast<size_t>(mesh.marked) * n, n);
  // The rig is laid out in its first frame: the marked one goes before the rest.
  std::vector<Vec3> at(marked.begin(), marked.end());
  at.insert(at.end(), mesh.at.begin(), mesh.at.end());
  Animation anim;
  anim.frames = at;
  anim.verts = mesh.verts;
  anim.triangles = mesh.tris;
  Derive how;
  how.anatomy = false;
  how.rigid_share = 0.006;
  how.least_part = 0.01;
  how.max_frames = 60;
  const Rig rig = derive_rig(anim, how);
  if (!rig.derived || rig.parts < 7) return false;
  const Tree t = tree_of(rig);
  const double h = t.height;

  // The legs: the two ends that reach the ground, the ones farthest apart along the tree.
  const std::vector<int32_t> ends = t.ends();
  std::vector<int32_t> feet;
  for (const int32_t e : ends) {
    double lo = 1e30;
    for (const Vec3& p : t.skin[static_cast<size_t>(e)]) lo = std::min(lo, p.y);
    if (lo < t.low + 0.12 * h && t.middle[static_cast<size_t>(e)].y < t.low + 0.4 * h)
      feet.push_back(e);
  }
  if (feet.size() < 2) return false;
  std::array<int32_t, 2> leg{feet[0], feet[1]};
  size_t longest = 0;
  for (const int32_t a : feet)
    for (const int32_t b : feet)
      if (a < b && t.path(a, b).size() > longest) longest = t.path(a, b).size(), leg = {a, b};
  // The head: the end highest up, the big one of those near the top.
  int32_t head = -1;
  double best = 0;
  for (const int32_t e : ends) {
    const auto k = static_cast<size_t>(e);
    const double up = (t.middle[k].y - t.low) / h;
    double crest = t.low;
    for (const Vec3& p : t.skin[k]) crest = std::max(crest, p.y);
    if (crest < t.low + 0.88 * h) continue;
    const double score = (up - 0.6) * std::sqrt(static_cast<double>(t.skin[k].size()));
    if (up > 0.7 && score > best) best = score, head = e;
  }
  // A head the frames never turn on the trunk is one part with it: the top one.
  const bool nods = head >= 0;
  if (!nods) {
    double top = -1e30;
    for (int32_t i = 0; i < t.parts; ++i)
      for (const Vec3& p : t.skin[static_cast<size_t>(i)])
        if (p.y > top) top = p.y, head = i;
  }
  // The pelvis: where the ways between the three meet.
  const auto legs = t.path(leg[0], leg[1]);
  const auto spine_of = t.path(head, leg[0]);
  int32_t pelvis = -1;
  size_t trunk = 0;  // the head's way down to it
  for (; trunk < spine_of.size() && pelvis < 0; ++trunk)
    for (const int32_t k : legs)
      if (k == spine_of[trunk]) pelvis = k;
  if (pelvis < 0 || trunk < (nods ? 2U : 1U)) return false;
  const std::vector<int32_t> spine(spine_of.begin(),
                                   spine_of.begin() + static_cast<std::ptrdiff_t>(trunk));
  // The arms: the two longest of the ways off the spine that are neither head nor leg.
  struct Way {
    double far = 0;
    std::vector<int32_t> way;
  };
  std::vector<Way> arms;
  for (const int32_t e : ends) {
    if (e == head || e == leg[0] || e == leg[1]) continue;
    std::vector<int32_t> way = t.path(e, pelvis);
    size_t k = 0;
    while (k < way.size() && std::find(spine.begin(), spine.end(), way[k]) == spine.end()) ++k;
    if (k == 0 || k >= way.size() || (nods && way[k] == head)) continue;
    way.resize(k + 1);
    std::reverse(way.begin(), way.end());
    if (std::find(legs.begin(), legs.end(), way[1]) != legs.end()) continue;
    const Limb l = limb_of(t, way);
    if (l.root.y < t.low + 0.5 * h) continue;
    arms.push_back({reach_of(l.skin, l.root), way});
  }
  std::sort(arms.begin(), arms.end(), [](const Way& a, const Way& b) { return a.far > b.far; });
  // Two ends near each other are one arm and its thumb. Two that begin on one way and end far
  // apart are both arms, on a chest the way up to the head goes past.
  for (size_t i = 1; i < arms.size();) {
    std::vector<int32_t>&a = arms[0].way, &b = arms[i].way;
    if (a[1] == b[1]) {
      const Vec3 gap =
          sub(t.middle[static_cast<size_t>(a.back())], t.middle[static_cast<size_t>(b.back())]);
      size_t same = 1;
      while (same < a.size() && same < b.size() && a[same] == b[same]) ++same;
      if (length(gap) < 0.17 * h || same >= a.size() || same >= b.size()) {
        arms.erase(arms.begin() + static_cast<std::ptrdiff_t>(i));
        continue;
      }
      const auto cut = static_cast<std::ptrdiff_t>(same) - 1;
      a.erase(a.begin(), a.begin() + cut);
      b.erase(b.begin(), b.begin() + cut);
    }
    ++i;
  }
  if (arms.size() < 2 || arms[1].far < 0.15 * h) return false;

  // Its right and left: the pairs of limbs by which hip and shoulder is on which side.
  const Vec3 ahead = normalized(Vec3{forward.x, 0, forward.z});
  const Vec3 right = normalized(cross(ahead, {0, 1, 0}));
  std::array<Limb, 2> arm{limb_of(t, arms[0].way), limb_of(t, arms[1].way)};
  if (dot(sub(arm[0].root, arm[1].root), right) < 0) std::swap(arm[0], arm[1]);
  std::array<Limb, 2> low;
  for (size_t i = 0; i < 2; ++i) low[i] = limb_of(t, t.path(pelvis, leg[i]));
  if (dot(sub(low[0].root, low[1].root), right) < 0) std::swap(low[0], low[1]);

  for (Limb& l : arm) {
    const double far = reach_of(l.skin, l.root);
    if (far < 0.12 * h) return false;
    // The tip: the farthest the arm goes from its elbow, which is half of the way there.
    const Vec3 half = middle_at(l.skin, l.root, 0.55);
    l.tip = middle_at(l.skin, l.root, 0.97);
    l.bend = joint_near(l, l.root, l.tip, 0.44, 0.17, half);
    Skin3 past;
    for (const Vec3& p : l.skin)
      if (length(sub(p, l.bend)) < 1.2 * length(sub(l.tip, l.bend)) &&
          length(sub(p, l.root)) > 0.8 * length(sub(l.bend, l.root)))
        past.push_back(p);
    if (past.size() > 4) l.tip = middle_at(past, l.bend, 0.95);
    l.wrist = joint_near(l, l.bend, l.tip, 0.68, 0.15, mad(l.bend, sub(l.tip, l.bend), 0.68));
  }
  // A hip the frames never bend is one part with the pelvis, and the leg's first joint its knee:
  // the hip is across from the other one.
  for (size_t i = 0; i < 2; ++i) {
    Limb &l = low[i], &o = low[1 - i];
    if (l.root.y > o.root.y - 0.09 * h) continue;
    const Vec3 mid = t.middle[static_cast<size_t>(pelvis)];
    const Vec3 across = mad(sub(mid, o.root), {0, 1, 0}, -(mid.y - o.root.y));
    l.joint.insert(l.joint.begin(),
                   mad(o.root, across, std::min(2.0, 0.22 * h / std::max(length(across), 1e-9))));
    l.root = l.joint.front();
    for (const Vec3& p : t.skin[static_cast<size_t>(pelvis)])
      if (p.y < l.root.y && length(sub(p, l.root)) < length(sub(p, o.root))) l.skin.push_back(p);
  }
  for (Limb& l : low) {
    // The ankle a person's height over the ground, in the middle of the leg there.
    Vec3 ankle{0, 0, 0};
    double m = 0;
    for (double band = 0.03; m < 4 && band < 0.12; band *= 1.5) {
      ankle = {0, 0, 0}, m = 0;
      for (const Vec3& p : l.skin)
        if (std::fabs(p.y - t.low - 0.085 * h) < band * h) ankle = add(ankle, p), m += 1;
    }
    if (m < 1) return false;
    l.wrist = mul(ankle, 1 / m);
    for (size_t i = 1; i < l.joint.size(); ++i)
      if (std::fabs(l.joint[i].y - t.low - 0.08 * h) < 0.06 * h &&
          length(sub(l.joint[i], l.wrist)) < 0.12 * h)
        l.wrist = l.joint[i];
    l.bend = joint_near(l, l.root, l.wrist, 0.5, 0.14, middle_at(l.skin, l.root, 0.5));
    // The toes: the farthest skin low on the ground, forward of the ankle.
    l.tip = mad(l.wrist, ahead, 0.1 * h);
    double far = 0.03 * h;
    for (const Vec3& p : l.skin) {
      const Vec3 d = sub(p, l.wrist);
      const double flat = core::hypot(d.x, d.z);
      if (p.y > t.low + 0.07 * h || flat > 0.22 * h || flat <= far) continue;
      far = flat, l.tip = p;
    }
    l.tip.y = t.low + 0.02 * h;
  }

  Vec3 nape = nods ? t.between(spine[0], spine[1]) : Vec3{0, 0, 0};
  if (nods) {
    // A head turns at its foot; frames that never turn it on the trunk say nothing of where.
    double under = 1e30, over = -1e30;
    const Skin3& skull_skin = t.skin[static_cast<size_t>(head)];
    for (const Vec3& p : skull_skin) under = std::min(under, p.y), over = std::max(over, p.y);
    const double up = (nape.y - under) / std::max(over - under, 1e-9);
    if (up < -0.35 || up > 0.6) {
      Vec3 sum{0, 0, 0};
      double m = 0;
      for (const Vec3& p : skull_skin)
        if (p.y < under + 0.3 * (over - under)) sum = add(sum, p), m += 1;
      nape = mul(sum, 1 / m);
    }
  } else {
    // Between the shoulders, a neck's height over them.
    nape = add(mul(add(arm[0].root, arm[1].root), 0.5), {0, 0.05 * h, 0});
  }
  if (known.nape != nullptr) nape = *known.nape;
  const Vec3 hips = mul(add(low[0].root, low[1].root), 0.5);
  Vec3 waist = spine.size() > (nods ? 2U : 1U) ? t.between(spine[spine.size() - 2], pelvis) : hips;
  if (length(sub(waist, hips)) < 0.03 * h || waist.y < hips.y)
    waist = mad(hips, sub(nape, hips), 0.22);
  if (known.waist != nullptr) waist = *known.waist;
  const Vec3 trunk_way = sub(nape, waist);
  const Vec3 ribs = mad(waist, trunk_way, 0.4), collar = mad(waist, trunk_way, 0.92);
  Vec3 crown{0, 0, 0};
  double m = 0, top = nape.y;
  for (const Vec3& p : t.skin[static_cast<size_t>(head)])
    if (p.y > nape.y + 0.02 * h && core::hypot(p.x - nape.x, p.z - nape.z) < 0.12 * h)
      crown = add(crown, p), m += 1, top = std::max(top, p.y);
  if (m < 1) return false;
  crown = {crown.x / m, top, crown.z / m};
  const Vec3 skull = mad(nape, sub(crown, nape), 0.18);

  Skeleton s;
  s.height = h;
  s.forward = ahead;
  const int32_t root = s.add("pelvis", -1, PartKind::pelvis, 0, hips, waist);
  const int32_t belly = s.add("belly", root, PartKind::belly, 0, waist, ribs);
  const int32_t chest = s.add("chest", belly, PartKind::chest, 0, ribs, collar);
  const int32_t neck = s.add("neck", chest, PartKind::neck, 0, collar, skull);
  s.add("head", neck, PartKind::head, 0, skull, crown);
  for (size_t i = 0; i < 2; ++i) {
    const std::string end = i == 0 ? ".r" : ".l";
    const int32_t side = i == 0 ? -1 : 1;
    const Limb &a = arm[i], &b = low[i];
    const int32_t upper = s.add("arm" + end, chest, PartKind::upper_arm, side, a.root, a.bend);
    const int32_t fore = s.add("fore" + end, upper, PartKind::forearm, side, a.bend, a.wrist);
    s.add("hand" + end, fore, PartKind::hand, side, a.wrist, a.tip);
    const int32_t thigh = s.add("thigh" + end, root, PartKind::thigh, side, b.root, b.bend);
    const int32_t shin = s.add("shin" + end, thigh, PartKind::shin, side, b.bend, b.wrist);
    s.add("foot" + end, shin, PartKind::foot, side, b.wrist, b.tip);
  }
  out = std::move(s);
  return true;
}

}  // namespace ge::ragdoll
