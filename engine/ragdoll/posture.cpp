// Each part is given the move that takes it from where the frame has it to where it is now: a turn
// and a size about its joint, which the part above has already carried somewhere. Both sides of a
// joint agree on where the joint is, so a vertex near one turns about it by a share of the other
// side's turn, as on a corpse (hide.cpp).
//
// ge:summary bend_body: the joints' turns down the skeleton, and the skin that follows
// ge:keywords posture bend_body bends joint_angles range size
// ge:skill assets
// ge:test tests/ragdoll_posture_test.cpp
#include "ragdoll/posture.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "ragdoll/turn.hpp"

namespace ge::ragdoll {
namespace {

using detail::add;
using detail::mul;
using detail::sub;

bool is_it(PartKind kind, int32_t side, const Bent& b) {
  return kind == b.part && (b.side == 0 || b.side == side);
}

// The way such a joint bends: where its range is wider, and a head down.
double way(double lo, double hi) { return hi >= -lo ? 1 : -1; }
double flexes(const Solid& s) {
  return s.kind == PartKind::neck || s.kind == PartKind::head ? -1 : way(s.lo[0], s.hi[0]);
}

Quat part_way(const Quat& a, const Quat& b, double share) {
  const double flip = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -share : share;
  const double keep = 1 - share;
  Quat r{a.x * keep + b.x * flip, a.y * keep + b.y * flip, a.z * keep + b.z * flip,
         a.w * keep + b.w * flip};
  return core::normalize(r);
}

struct Carried {  // x -> to + turn(q, x - from) * size
  Vec3 from, to;
  Quat q{0, 0, 0, 1};
  double size = 1;
  Vec3 at(const Vec3& x) const { return add(to, mul(turn_vec(q, sub(x, from)), size)); }
};

}  // namespace

bool bends(const Skeleton& s, const Bent& b) {
  for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i)
    if (is_it(s.part[i].kind, s.part[i].side, b)) return true;
  return false;
}

bool bend_body(const Hide& h, std::span<const Bent> bent, std::span<const Vec3> verts,
               std::span<Vec3> out, std::span<const Vec3> normals, std::span<Vec3> normals_out) {
  const auto n = static_cast<size_t>(h.physique.parts);
  std::array<Placed, kMostParts> was;
  std::array<Carried, kMostParts> move;
  std::array<bool, kMostParts> moves{};
  bool any = false;
  for (const Bent& b : bent)
    any |= (b.flex != 0 || b.away != 0 || b.twist != 0 || b.size != 1) && bends(h.skeleton, b);
  if (any) place_parts(h, verts, was);
  for (size_t i = 0; any && i < n; ++i) {
    const Solid& s = h.physique.part[i];
    const bool root = s.parent < 0;
    const auto up = static_cast<size_t>(std::max(0, s.parent));
    std::array<double, 3> more{};
    double size = 1;
    for (const Bent& b : bent) {
      if (!is_it(s.kind, s.side, b)) continue;
      more[0] += b.flex * flexes(s);
      more[1] += b.away * way(s.lo[1], s.hi[1]);
      more[2] += b.twist * way(s.lo[2], s.hi[2]);
      size *= b.size;
    }
    Carried& m = move[i];
    m.from = add(was[i].p, turn_vec(was[i].q, s.at_self));
    m.to = m.from;
    if (!root) m = {m.from, move[up].at(m.from), move[up].q, move[up].size};
    moves[i] = !root && moves[up];
    m.size *= size;
    if (size != 1) moves[i] = true;
    if (root || (more[0] == 0 && more[1] == 0 && more[2] == 0)) continue;
    const Quat in =
        core::multiply(inverse(s.neutral), core::multiply(inverse(was[up].q), was[i].q));
    std::array<double, 3> angle = joint_angles(in);
    for (size_t k = 0; k < 3; ++k)
      angle[k] =
          std::clamp(angle[k] + more[k], std::min(s.lo[k], angle[k]), std::max(s.hi[k], angle[k]));
    const Quat now = core::multiply(was[up].q, core::multiply(s.neutral, joint_turn(angle)));
    m.q = core::multiply(m.q, core::multiply(now, inverse(was[i].q)));
    core::normalize(m.q);
    moves[i] = true;
  }
  for (size_t v = 0; v < h.tie.size(); ++v) {
    const SkinTie& t = h.tie[v];
    const auto across = [&](size_t k) {
      const size_t j = t.joint[k];
      return j == t.part ? static_cast<size_t>(std::max(0, h.physique.part[j].parent)) : j;
    };
    bool carried = moves[t.part];
    for (size_t k = 0; k < 2 && t.joint[k] != kNoJoint; ++k) carried |= moves[across(k)];
    if (!carried) {
      out[v] = verts[v];
      if (!normals.empty()) normals_out[v] = normals[v];
      continue;
    }
    const Carried& own = move[t.part];
    const Vec3 mine = own.at(verts[v]);
    Vec3 at = mine;
    Quat turn = own.q;
    for (size_t k = 0; k < 2 && t.joint[k] != kNoJoint; ++k) {
      const Carried& other = move[across(k)];
      const Carried& joint = move[t.joint[k]];
      const double share = static_cast<double>(t.share[k]);
      const Carried both{joint.from, joint.to, part_way(own.q, other.q, share),
                         own.size + (other.size - own.size) * share};
      at = add(at, sub(both.at(verts[v]), mine));
      turn = part_way(turn, other.q, share);
    }
    out[v] = at;
    if (!normals.empty()) normals_out[v] = turn_vec(turn, normals[v]);
  }
  return any;
}

}  // namespace ge::ragdoll
