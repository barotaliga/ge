// A creature's own mesh cut apart (games/shooters_edge/app/gore_cut.hpp, r_gore): a tear takes the
// bone and everything beyond it as a piece with a ragged edge that differs by seed and repeats on
// the same one; a slice splits the mesh exactly on its plane; every piece comes out closed, its
// openings capped; the bone a round tears and the plane a beam slices are the ones it passed.
//
// ge:summary Tests r_gore's cut: tears at joints, ragged by seed, plane slices, closed pieces
// ge:keywords test r_gore gore gore_cut tear slice cap pieces watertight
// ge:skill shooter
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

// Every piece closed: each of its triangles' edges met the other way by another of its triangles
// (a cap's rim is a copy of the skin's edge in the same place, so corners are matched by place).
bool closed(const fx::GoreCut& c) {
  std::map<std::tuple<double, double, double, int>, uint32_t> place;
  std::vector<uint32_t> id(c.verts.size());
  for (size_t v = 0; v < c.verts.size(); ++v) {
    const auto& g = c.verts[v];
    id[v] =
        place.emplace(std::tuple{g.at.x, g.at.y, g.at.z, int{g.piece}}, place.size()).first->second;
  }
  std::multiset<std::pair<uint32_t, uint32_t>> dir;
  for (size_t i = 0; i < c.tris.size(); i += 3)
    for (int k = 0; k < 3; ++k) dir.insert({id[c.tris[i + k]], id[c.tris[i + (k + 1) % 3]]});
  for (size_t i = 0; i < c.tris.size(); i += 3)
    for (int k = 0; k < 3; ++k)
      if (!dir.count({id[c.tris[i + (k + 1) % 3]], id[c.tris[i + k]]})) return false;
  return true;
}

}  // namespace

TEST(no_cut_leaves_the_mesh_one_piece_as_it_is) {
  const Arm arm;
  fx::GoreCut c;
  fx::gore_cut(arm.body(), arm.mesh(), {}, 1, c);
  CHECK((c.pieces) == (1));
  CHECK((c.tris.size()) == (arm.tris.size()));
  CHECK((c.caps) == (0));
  CHECK(closed(c));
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
  CHECK(c.caps >= 2);
  CHECK((int{c.verts[0].piece}) == (0));            // the root's ring
  CHECK((int{c.verts[20 * 12 + 3].piece}) == (1));  // the hand's
  CHECK(closed(c));
  // Ragged: some vertex of the blended band goes either way by the seed.
  fx::GoreCut again, other;
  fx::gore_cut(arm.body(), arm.mesh(), cuts, 7, again);
  fx::gore_cut(arm.body(), arm.mesh(), cuts, 8, other);
  bool same = again.verts.size() == c.verts.size(), differs = false;
  for (size_t v = 0; v < arm.verts.size(); ++v) {
    same = same && again.verts[v].piece == c.verts[v].piece;
    differs = differs || other.verts[v].piece != c.verts[v].piece;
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
  CHECK((c.torn_tris) == (0));
  CHECK((c.caps) == (2));
  CHECK(closed(c));
  const int far = c.verts[20 * 12].piece;  // the hand's ring
  CHECK(far != c.verts[0].piece);
  for (const auto& v : c.verts)
    if (v.layer == fx::GoreLayer::skin && v.piece == far) CHECK(v.at.y >= 1.55 - 1e-9);
  // The cap's middle is the marrow, on the plane.
  int marrow = 0;
  for (const auto& v : c.verts)
    if (v.layer == fx::GoreLayer::marrow) ++marrow, CHECK(std::fabs(v.at.y - 1.55) < 1e-9);
  CHECK((marrow) == (2));
}
