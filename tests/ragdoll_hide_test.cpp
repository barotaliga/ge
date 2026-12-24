// engine/ragdoll's hide: every vertex goes with the limb it was grown round, the rifle with the
// hand and no flesh with the rifle; the parts stand where the mesh does in every frame of its
// walk; a corpse shows no jump at the moment of death; and through a whole fall the skin follows
// the bones without coming off them, stretching or going into the floor. The mannequin the tests
// and labs stand on is held here too: one closed skin, on its feet.
//
// ge:summary Test: skin owners against the truth, no jump at death, no stretch through a fall
// ge:keywords test ragdoll hide skin owner tie carry stretch mannequin closed mesh gear
// ge:skill assets testing
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/turn.hpp"
#include "ragdoll_support.hpp"

namespace {

namespace gr = ge::ragdoll;
namespace gd = ge::detail;
using ge::test::dead;
using ge::test::dummy;
using gr::Vec3;

double apart(const Vec3& a, const Vec3& b) { return gd::length(gd::sub(a, b)); }

bool next_door(const gr::Skeleton& s, size_t a, size_t b) {
  return s.part[a].parent == static_cast<int32_t>(b) || s.part[b].parent == static_cast<int32_t>(a);
}

}  // namespace

TEST(the_mannequin_is_one_closed_skin_on_its_feet) {
  const gr::Mannequin& man = dummy().man;
  std::map<std::pair<uint32_t, uint32_t>, int> edge;
  for (size_t t = 0; t < man.tris.size(); t += 3)
    for (size_t k = 0; k < 3; ++k) ++edge[{man.tris[t + k], man.tris[t + (k + 1) % 3]}];
  int open = 0;
  for (const auto& [e, n] : edge) open += n != 1 || edge.count({e.second, e.first}) == 0;
  CHECK_MSG(open == 0, std::to_string(open) + " edges with no other side");
  double low = 1e30, high = -1e30;
  for (const Vec3& p : dummy().pose(0)) low = std::min(low, p.y), high = std::max(high, p.y);
  CHECK(std::fabs(low) < 1 && std::fabs(high - man.skeleton.height) < 2);
}

TEST(every_vertex_goes_with_its_own_limb) {
  const gr::Mannequin& man = dummy().man;
  const gr::Hide& h = dummy().hide;
  int other = 0, far = 0, gear = 0;
  for (size_t v = 0; v < h.owner.size(); ++v) {
    const size_t got = h.owner[v], want = man.limb[v];
    if (got == want) continue;
    ++other;
    far += !next_door(h.skeleton, got, want);
    gear += h.skeleton.part[got].tissue == gr::Tissue::gear ||
            h.skeleton.part[want].tissue == gr::Tissue::gear;
  }
  CHECK_MSG(gear == 0, std::to_string(gear) + " vertices mix the rifle up with the body");
  CHECK_MSG(far == 0, std::to_string(far) + " vertices went to a limb across the body");
  CHECK_MSG(other < man.verts / 8,
            std::to_string(other) + " vertices sit on the wrong side of a joint");
  CHECK_MSG(h.worst < 0.04, "a vertex moves " + std::to_string(h.worst) + " heights off its part");
}

TEST(a_plate_worn_on_the_chest_is_no_arms) {
  // Armour close to an arm: a sheet that goes with the chest and passes the right elbow by, its
  // points far denser than the arm's own, so by nearness it would drag the arm along with it.
  const auto& d = dummy();
  gr::MeshFrames mesh = d.man.mesh();
  const int32_t chest = d.part("chest"), fore = d.part("fore.r");
  const Vec3 elbow = d.hide.skeleton.part[static_cast<size_t>(fore)].from;
  constexpr int32_t kSide = 32;
  std::vector<Vec3> sheet;
  for (int32_t i = 0; i < kSide; ++i)
    for (int32_t k = 0; k < kSide; ++k)
      sheet.push_back({elbow.x + 2, elbow.y + 0.35 * i, elbow.z - 0.5 * k});
  std::array<gr::Placed, gr::kMostParts> home, now;
  gr::place_parts(d.hide, d.pose(0), home);
  std::vector<Vec3> at;
  for (int32_t f = 0; f < d.man.frames; ++f) {
    const std::vector<Vec3> pose = d.pose(f);
    gr::place_parts(d.hide, pose, now);
    at.insert(at.end(), pose.begin(), pose.end());
    const gr::Placed &from = home[static_cast<size_t>(chest)],
                     &to = now[static_cast<size_t>(chest)];
    for (const Vec3& p : sheet)
      at.push_back(gd::add(to.p, gr::turn_vec(to.q, gr::unturn_vec(from.q, gd::sub(p, from.p)))));
  }
  std::vector<uint32_t> tris = d.man.tris;
  const auto first = static_cast<uint32_t>(d.man.verts);
  for (uint32_t i = 0; i + 1 < kSide; ++i)
    for (uint32_t k = 0; k + 1 < kSide; ++k) {
      const uint32_t a = first + i * kSide + k;
      tris.insert(tris.end(), {a, a + 1, a + kSide, a + 1, a + kSide + 1, a + kSide});
    }
  mesh.at = at, mesh.tris = tris, mesh.verts = d.man.verts + kSide * kSide;
  const gr::Hide h = gr::make_hide(d.man.skeleton, mesh);
  int strayed = 0;
  for (size_t v = first; v < h.owner.size(); ++v) {
    const gr::PartKind kind = h.skeleton.part[h.owner[v]].kind;
    strayed +=
        kind != gr::PartKind::chest && kind != gr::PartKind::belly && kind != gr::PartKind::pelvis;
  }
  CHECK_MSG(strayed == 0, std::to_string(strayed) + " of the sheet's vertices went to a limb");
}

TEST(the_parts_stand_where_the_mesh_does) {
  // In every frame the skin put back on the parts, as if each frame were the last alive, from the
  // marked pose's tie: within the bend of a joint of where the frame has it.
  const auto& d = dummy();
  std::array<gr::Placed, gr::kMostParts> home;
  gr::place_parts(d.hide, d.pose(0), home);
  const gr::Pelt skin = gr::tie_skin(d.hide, d.pose(0), home);
  std::vector<Vec3> out(static_cast<size_t>(d.man.verts));
  for (int32_t f = 0; f < d.man.frames; f += 5) {
    const std::vector<Vec3> pose = d.pose(f);
    gr::carry_skin(d.hide, skin, dead(d, f), out);
    double sum = 0, most = 0;
    for (size_t v = 0; v < out.size(); ++v) {
      const double off = apart(out[v], pose[v]);
      sum += off, most = std::max(most, off);
    }
    const double mean = sum / static_cast<double>(out.size()) / d.man.skeleton.height;
    CHECK_MSG(mean < 0.006, "frame " + std::to_string(f) + " is off by " + std::to_string(mean));
    CHECK_MSG(most < 0.06 * d.man.skeleton.height,
              "frame " + std::to_string(f) + " has a vertex off by " + std::to_string(most));
  }
}

TEST(death_shows_no_jump_and_the_skin_stays_on_through_the_fall) {
  const auto& d = dummy();
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  const int32_t frame = 9;
  const std::vector<Vec3> pose = d.pose(frame);
  gr::Corpse c = dead(d, frame, 4);
  std::array<gr::Placed, gr::kMostParts> parts;
  gr::place_parts(d.hide, pose, parts);
  const gr::Pelt skin = gr::tie_skin(d.hide, pose, parts);
  std::vector<Vec3> out(pose.size());
  gr::carry_skin(d.hide, skin, c, out);
  double jump = 0;
  for (size_t v = 0; v < out.size(); ++v) jump = std::max(jump, apart(out[v], pose[v]));
  CHECK_MSG(jump < 1e-6 * c.height, "the skin jumps " + std::to_string(jump) + " at death");

  gr::Blow b;
  b.at = {4, 41, 1};
  b.push = {-90, 10, 20};
  gr::strike(c, b);
  double longest = 1, low = 0;
  int64_t edges = 0, long_ones = 0;
  for (int i = 0; i < 4 * 120; ++i) {
    gr::step_corpse(c, world, {}, 1.0 / 120);
    if (i % 12 != 0) continue;
    gr::carry_skin(d.hide, skin, c, out);
    for (const Vec3& p : out) low = std::min(low, p.y);
    for (size_t t = 0; t < d.man.tris.size(); t += 3) {
      for (size_t k = 0; k < 3; ++k) {
        const uint32_t p = d.man.tris[t + k], q = d.man.tris[t + (k + 1) % 3];
        // An edge as long as the mesh is coarse, not a sliver's.
        const double was = std::max(apart(pose[p], pose[q]), 0.02 * c.height);
        const double is = apart(out[p], out[q]) / was;
        ++edges, long_ones += is > 1.6;
        longest = std::max(longest, is);
      }
    }
  }
  CHECK_MSG(longest < 3, "an edge of the skin grew " + std::to_string(longest) + " times");
  CHECK_MSG(static_cast<double>(long_ones) < 0.01 * static_cast<double>(edges),
            std::to_string(long_ones) + " of " + std::to_string(edges) + " edges stretched");
  CHECK_MSG(low > -0.02 * c.height, "the skin is " + std::to_string(-low) + " in the floor");
}
