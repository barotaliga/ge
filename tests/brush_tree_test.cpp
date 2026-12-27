// Tests: the map compiler's tree over many brushes (kits/brush/compile/tree_split.cpp). A field of
// overlapping boxes and wedges, enough of them that the tree is built in parts: the tree is the
// same node for node on one thread and on eight, a point inside a brush lies in a leaf that names
// the brush, and a build told to stop answers so. With the solid leaves shut, every open leaf has
// the portals it had, in the order it had them, and none joins two shut leaves.
//
// ge:summary Test: the brush tree is the same on any number of threads; shut leaves lose portals
// ge:keywords test brush tree build_tree parts threads shut_leaves make_portals portals side-job
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "brush/compile/geom.hpp"
#include "brush/compile/source.hpp"
#include "brush/compile/tree.hpp"
#include "check.hpp"
#include "core/prng.hpp"
#include "core/side_work.hpp"

namespace {

namespace mc = ge::brush::mapc;

// Boxes strewn over a plain, every third with a corner cut off on a slant.
std::vector<mc::Brush> field() {
  ge::core::Rng rng = ge::core::make_rng(77);
  std::vector<mc::Brush> out;
  for (int i = 0; i < 700; ++i) {
    mc::V3 lo, hi;
    for (size_t k = 0; k < 3; ++k) {
      lo[k] = std::floor(ge::core::next(rng) * (k == 2 ? 300 : 1800));
      hi[k] = lo[k] + 16 + std::floor(ge::core::next(rng) * 120);
    }
    mc::Brush b = mc::box_brush(lo, hi, "wall");
    b.contents = i % 7 == 0 ? mc::kWater : mc::kSolid;
    if (i % 3 == 0) {
      const mc::V3 n = {0.6, 0.0, 0.8};
      mc::Side s = b.sides.front();
      s.plane = {n, mc::dot(n, mc::mul(mc::add(lo, hi), 0.5)) + 12};
      b.sides.push_back(s);
    }
    out.push_back(b);
  }
  return out;
}

struct Built {
  mc::Planes planes;
  mc::Tree tree;
  bool whole = false;
};

Built built(const std::vector<mc::Brush>& brushes, size_t threads, const ge::core::Leg& leg = {}) {
  Built b;
  std::vector<std::vector<int>> texinfos;
  texinfos.reserve(brushes.size());
  for (const mc::Brush& br : brushes) texinfos.emplace_back(br.sides.size(), 0);
  std::vector<mc::BrushSides> sides;
  std::vector<std::string> warnings;
  std::vector<mc::Piece> pieces = mc::make_pieces(brushes, texinfos, &b.planes, &sides, &warnings);
  CHECK(warnings.empty());
  b.whole = mc::build_tree(std::move(pieces), {-16, -16, -16}, {2000, 2000, 500}, &b.planes,
                           &b.tree, leg, {.most = threads});
  return b;
}

bool same_nodes(const mc::Tree& a, const mc::Tree& b) {
  if (a.nodes.size() != b.nodes.size()) return false;
  for (size_t n = 0; n < a.nodes.size(); ++n) {
    const mc::Node &x = a.nodes[n], &y = b.nodes[n];
    if (x.plane != y.plane || x.child[0] != y.child[0] || x.child[1] != y.child[1]) return false;
    if (x.contents != y.contents || x.brushes != y.brushes || x.lo != y.lo || x.hi != y.hi)
      return false;
  }
  return true;
}

}  // namespace

TEST(the_tree_is_the_same_on_any_number_of_threads) {
  const std::vector<mc::Brush> brushes = field();
  const Built one = built(brushes, 1), eight = built(brushes, 8);
  CHECK(one.whole && eight.whole);
  CHECK(one.tree.nodes.size() > 1000);
  CHECK(same_nodes(one.tree, eight.tree));
}

TEST(a_point_in_a_brush_lies_in_a_leaf_that_names_it) {
  const std::vector<mc::Brush> brushes = field();
  const Built b = built(brushes, 0);
  int32_t lost = 0, tried = 0;
  for (size_t i = 0; i < brushes.size(); ++i) {
    // A point well inside: the middle of the box's lower half, which no slant cuts.
    mc::V3 p = {0, 0, 0};
    for (const mc::Side& s : brushes[i].sides)
      for (size_t k = 0; k < 3; ++k)
        if (std::fabs(s.plane.n[k]) == 1)
          p[k] += (k == 2 && s.plane.n[k] < 0 ? 0.75
                   : k == 2                   ? 0.25
                                              : 0.5) *
                  s.plane.d * s.plane.n[k];
    bool inside = true;
    for (const mc::Side& s : brushes[i].sides) inside = inside && mc::dist(s.plane, p) < -1;
    if (!inside) continue;
    ++tried;
    const std::vector<int>& in = b.tree.nodes[size_t(mc::leaf_at(b.tree, b.planes, p))].brushes;
    lost += std::find(in.begin(), in.end(), int(i)) == in.end();
  }
  CHECK(tried > 600);
  CHECK(lost == 0);
}

// A cell's face on a plane a hair from the cut goes to one half, whichever it lies in, and a face
// the cut crosses at a slant is parted with nothing left out.
TEST(a_face_beside_a_cut_that_nearly_coincides_goes_to_one_half) {
  const mc::Winding face = {{0, 0, 0}, {0, 64, 0}, {64, 64, 0}, {64, 0, 0}};
  const mc::PlaneD up{{0, 0, 1}, 0};  // the face of a cell above it
  mc::Winding front, back;
  for (const double off : {0.004, -0.004}) {
    mc::split_face(face, up, {{0, 0, 1}, off}, mc::kOnEps, &front, &back);
    CHECK(mc::tiny(front) == (off > 0) && mc::tiny(back) == (off < 0));
  }
  // On the very cut: the empty half, since the cut itself bounds the one the cell goes on in.
  mc::split_face(face, up, {{0, 0, 1}, 0}, mc::kOnEps, &front, &back);
  CHECK(mc::tiny(front) && !mc::tiny(back));
  mc::split_face(face, up, {{0, 0, -1}, 0}, mc::kOnEps, &front, &back);
  CHECK(!mc::tiny(front) && mc::tiny(back));
  // Crossing it by 0.005 at either end: both halves, whose areas make the whole.
  const double tilt = 0.01 / 64;
  const double l = std::sqrt(1 + tilt * tilt);
  mc::split_face(face, up, {{tilt / l, 0, 1 / l}, 0.005 / l}, mc::kOnEps, &front, &back);
  CHECK(!mc::tiny(front) && !mc::tiny(back));
  CHECK(std::fabs(mc::area(front) + mc::area(back) - 64.0 * 64.0) < 1e-6);
}

TEST(a_tree_told_to_stop_is_given_up) {
  // Before it starts, and by another thread once it is on its way.
  ge::core::SideJob never;
  never.give_up();
  CHECK(!built(field(), 2, never.leg()).whole);
  CHECK(never.share() < 0.1);
  ge::core::SideJob job;
  std::thread watcher([&job] {
    while (job.share() <= 0) std::this_thread::yield();
    job.give_up();
  });
  CHECK(!built(field(), 2, job.leg()).whole);
  watcher.join();
  ge::core::SideJob whole;
  CHECK(built(field(), 2, whole.leg()).whole);
  CHECK(whole.share() == 1);
}

TEST(open_leaves_keep_their_portals_when_the_solid_ones_are_shut) {
  const std::vector<mc::Brush> brushes = field();
  Built all = built(brushes, 0), few = built(brushes, 0);
  std::vector<char> shut(few.tree.nodes.size(), 0);
  for (size_t n = 0; n < shut.size(); ++n)
    shut[n] = few.tree.nodes[n].plane < 0 && few.tree.nodes[n].contents == mc::kSolid ? 1 : 0;
  mc::shut_leaves(shut, &few.tree);
  CHECK(mc::make_portals(&all.planes, &all.tree));
  CHECK(mc::make_portals(&few.planes, &few.tree));
  int32_t differ = 0, open = 0;
  for (size_t n = 0; n < shut.size(); ++n) {
    if (all.tree.nodes[n].plane >= 0 || shut[n] != 0) continue;
    ++open;
    const std::vector<int>&a = all.tree.nodes[n].portals, &b = few.tree.nodes[n].portals;
    bool same = a.size() == b.size();
    for (size_t k = 0; k < a.size() && same; ++k) {
      const mc::Portal& p = all.tree.portals[size_t(a[k])];
      const mc::Portal& q = few.tree.portals[size_t(b[k])];
      same = p.plane == q.plane && p.nodes[0] == q.nodes[0] && p.nodes[1] == q.nodes[1] &&
             p.w == q.w && (k == 0 || b[k - 1] < b[k]) == (k == 0 || a[k - 1] < a[k]);
    }
    differ += !same;
  }
  CHECK(open > 100);
  CHECK(differ == 0);
  int32_t needless = 0, kept = 0, whole = 0;
  for (const mc::Portal& p : few.tree.portals) {
    if (p.nodes[0] < 0) continue;
    ++kept;
    const auto looks = [&](int n) {
      return size_t(n) < shut.size() && shut[size_t(n)] == 0;  // the outside is past the last
    };
    needless += !looks(p.nodes[0]) && !looks(p.nodes[1]);
  }
  for (const mc::Portal& p : all.tree.portals) whole += p.nodes[0] >= 0;
  CHECK(needless == 0);
  CHECK(kept < whole);
}
