// A creature's own mesh cut apart (games/shooters_edge/app/gore_cut.hpp, r_gore): a tear takes the
// bone and everything beyond it as a piece with a ragged edge that differs by seed and repeats on
// the same one; a slice splits the mesh exactly on its plane; every piece comes out closed, its
// openings capped; the bone a round tears and the plane a beam slices are the ones it passed.
//
// ge:summary Tests r_gore's cut: tears at joints, ragged by seed, plane slices, closed pieces
// ge:keywords test r_gore gore gore_cut tear slice cap pieces watertight
// ge:skill shooter
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <tuple>
#include <vector>

#include "check.hpp"
#include "shooters_edge/app/gore_cut.hpp"

namespace {

namespace fx = shooters_edge::effects;
namespace rg = ge::ragdoll;
using V = ge::core::Vec3;

// An arm two metres long up the y axis: two bones (0..1 m, 1..2 m) and a closed tube round them,
// 12 sides, a ring every 0.1 m, its ends shut; the skin near the elbow blended across both bones.
struct Arm {
  rg::Shape shape;
  std::vector<V> joint{{0, 0, 0}, {0, 1, 0}, {0, 2, 0}};
  std::vector<V> verts;
  std::vector<uint32_t> tris;
  std::vector<rg::Bound> bound;

  Arm() {
    shape.name = "arm";
    shape.joints = 3;
    shape.bones = 2;
    shape.joint[0] = {"root", 0, 0, 0};
    shape.joint[1] = {"elbow", 0, 0.5, 0};
    shape.joint[2] = {"hand", 0, 1, 0};
    shape.bone[0] = {0, 1, 1};
    shape.bone[1] = {1, 2, 1};
    constexpr int kSides = 12, kRings = 21;
    for (int r = 0; r < kRings; ++r)
      for (int s = 0; s < kSides; ++s) {
        const double a = s * 6.283185307179586 / kSides;
        add(V{0.1 * std::cos(a), r * 0.1, 0.1 * std::sin(a)});
      }
    const uint32_t bottom = add(V{0, 0, 0}), top = add(V{0, 2, 0});
    for (uint32_t r = 0; r + 1 < kRings; ++r)
      for (uint32_t s = 0; s < kSides; ++s) {
        const uint32_t a = r * kSides + s, b = r * kSides + (s + 1) % kSides;
        tris.insert(tris.end(), {a, b + kSides, b, a, a + kSides, b + kSides});
      }
    for (uint32_t s = 0; s < kSides; ++s) {
      tris.insert(tris.end(), {bottom, s, (s + 1) % kSides});
      const uint32_t o = (kRings - 1) * kSides;
      tris.insert(tris.end(), {top, o + (s + 1) % kSides, o + s});
    }
  }

  uint32_t add(const V& p) {
    rg::Bound b;
    const double up = std::fmin(1.0, std::fmax(0.0, (p.y - 0.7) / 0.6));  // the share on bone 1
    b.count = up > 0 && up < 1 ? 2 : 1;
    b.bone[0] = up >= 0.5 ? 1 : 0;
    b.bone[1] = up >= 0.5 ? 0 : 1;
    b.weight[0] = up >= 0.5 ? up : 1 - up;
    b.weight[1] = 1 - b.weight[0];
    if (b.count == 1) b.weight[0] = 1;
    verts.push_back(p);
    bound.push_back(b);
    return static_cast<uint32_t>(verts.size() - 1);
  }

  fx::GoreBody body() const { return {&shape, joint}; }
  fx::GoreMesh mesh() const { return {verts, tris, bound}; }
};

// A piece closed: its skin (the mesh's triangles with a vertex of its own, at its places) and its
// caps meet every edge both ways, corners matched by place.
bool closed(const Arm& arm, const fx::GorePiece& p) {
  std::map<std::tuple<double, double, double>, uint32_t> place;
  const auto id = [&](const V& v) {
    return place.emplace(std::tuple{v.x, v.y, v.z}, static_cast<uint32_t>(place.size()))
        .first->second;
  };
  std::multiset<std::pair<uint32_t, uint32_t>> dir;
  std::vector<std::array<uint32_t, 3>> tris;
  for (size_t i = 0; i < arm.tris.size(); i += 3) {
    const uint32_t* t = &arm.tris[i];
    if (p.role[t[0]] != fx::GoreRole::own && p.role[t[1]] != fx::GoreRole::own &&
        p.role[t[2]] != fx::GoreRole::own)
      continue;
    tris.push_back({id(p.at[t[0]]), id(p.at[t[1]]), id(p.at[t[2]])});
  }
  for (size_t i = 0; i < p.cap_tris.size(); i += 3)
    tris.push_back({id(p.cap[p.cap_tris[i]].at), id(p.cap[p.cap_tris[i + 1]].at),
                    id(p.cap[p.cap_tris[i + 2]].at)});
  for (const auto& t : tris)
    for (int k = 0; k < 3; ++k)
      if (t[k] != t[(k + 1) % 3]) dir.insert({t[k], t[(k + 1) % 3]});
  for (const auto& t : tris)
    for (int k = 0; k < 3; ++k)
      if (t[k] != t[(k + 1) % 3] && !dir.count({t[(k + 1) % 3], t[k]})) return false;
  return true;
}

}  // namespace

TEST(no_cut_leaves_the_mesh_one_piece_as_it_is) {
  const Arm arm;
  fx::GoreCut c;
  fx::gore_cut(arm.body(), arm.mesh(), {}, 1, c);
  CHECK((c.pieces) == (1));
  CHECK((c.caps) == (0));
  for (const auto r : c.piece[0].role) CHECK(r == fx::GoreRole::own);
  CHECK(closed(arm, c.piece[0]));
}

TEST(a_round_tears_the_bone_whose_joint_it_hit_nearest) {
  const Arm arm;
  CHECK((fx::tear_bone(arm.body(), V{0.1, 1.05, 0})) == (1));
  CHECK((fx::tear_bone(arm.body(), V{0.1, 0.1, 0})) == (0));
}

TEST(a_tear_takes_the_bone_beyond_as_a_capped_piece_with_a_ragged_edge) {
  const Arm arm;
  const uint8_t torn[] = {1};
  fx::GoreCuts cuts;
  cuts.torn = torn;
  fx::GoreCut c;
  fx::gore_cut(arm.body(), arm.mesh(), cuts, 7, c);
  CHECK((c.pieces) == (2));
  CHECK((int{c.bone_piece[0]}) == (0));
  CHECK((int{c.bone_piece[1]}) == (1));
  CHECK(c.torn_tris > 0);
  CHECK(c.piece[0].caps >= 1 && c.piece[1].caps >= 1);
  CHECK((int{c.vert_piece[0]}) == (0));            // the root's ring
  CHECK((int{c.vert_piece[20 * 12 + 3]}) == (1));  // the hand's
  CHECK(closed(arm, c.piece[0]));
  CHECK(closed(arm, c.piece[1]));
  // Ragged: some vertex of the blended band goes either way by the seed.
  fx::GoreCut again, other;
  fx::gore_cut(arm.body(), arm.mesh(), cuts, 7, again);
  fx::gore_cut(arm.body(), arm.mesh(), cuts, 8, other);
  bool same = true, differs = false;
  for (size_t v = 0; v < arm.verts.size(); ++v) {
    same = same && again.vert_piece[v] == c.vert_piece[v];
    differs = differs || other.vert_piece[v] != c.vert_piece[v];
  }
  CHECK(same);
  CHECK(differs);
}

TEST(a_beam_slices_across_the_bone_it_passed_exactly_on_its_plane) {
  const Arm arm;
  fx::GoreCuts cuts;
  fx::slice_plane(arm.body(), V{-1, 1.55, 0}, V{1, 0, 0}, cuts);
  CHECK(cuts.slice);
  CHECK(std::fabs(std::fabs(cuts.normal.y) - 1) < 1e-9);
  fx::GoreCut c;
  fx::gore_cut(arm.body(), arm.mesh(), cuts, 3, c);
  CHECK((c.pieces) == (2));
  CHECK(c.torn_tris > 0);
  CHECK((c.caps) == (2));
  const int far = c.vert_piece[size_t(20) * 12];  // the hand's ring
  CHECK(far != c.vert_piece[0]);
  for (int p = 0; p < 2; ++p) {
    const auto& piece = c.piece[p];
    CHECK(closed(arm, piece));
    // Its skin ends exactly on the plane, and its cap's middle stands out of it, away from the
    // piece.
    for (size_t v = 0; v < arm.verts.size(); ++v) {
      if (piece.role[v] == fx::GoreRole::rim) CHECK(std::fabs(piece.at[v].y - 1.55) < 1e-9);
      if (piece.role[v] == fx::GoreRole::own) CHECK((piece.at[v].y > 1.55) == (p == far));
    }
    int marrow = 0;
    for (const auto& v : piece.cap)
      if (v.layer == fx::GoreLayer::marrow) ++marrow, CHECK((v.at.y < 1.55) == (p == far));
    CHECK((marrow) == (1));
  }
}
