// engine/ragdoll's part tree: the mannequin, read off nothing but how its frames move it, falls
// apart into its own limbs, hung on each other as they are, each joint where the limb turns; a mesh
// that never moves is one piece, and a broken one is refused, each with its reason; the marked
// frame is the one the joints are laid out in.
//
// ge:summary Test: rigid parts and joints found from a mesh's frames; still and broken meshes
// ge:keywords test ragdoll part_tree parts joints limbs frames mannequin draft
// ge:skill assets testing
#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "ragdoll/draft.hpp"
#include "ragdoll/mannequin.hpp"
#include "ragdoll/part_tree.hpp"

namespace {

namespace gr = ge::ragdoll;
namespace gd = ge::detail;

// The part that took most of the skin of the limb `name`, and the share it took.
int32_t part_of(const gr::Mannequin& man, const gr::PartTree& t, const char* name,
                double* share = nullptr) {
  const int32_t limb = man.skeleton.find(name);
  std::array<int32_t, gr::kTreeParts> votes{};
  int32_t all = 0, best = 0;
  for (size_t v = 0; v < man.limb.size(); ++v)
    if (man.limb[v] == limb) ++votes[t.part[v]], ++all;
  for (int32_t p = 0; p < t.parts; ++p)
    if (votes[p] > votes[best]) best = p;
  if (share) *share = static_cast<double>(votes[best]) / all;
  return best;
}

const char* const kBends[][2] = {
    {"shin.l", "thigh.l"}, {"shin.r", "thigh.r"}, {"fore.l", "arm.l"}, {"fore.r", "arm.r"}};

}  // namespace

TEST(a_body_falls_apart_into_its_limbs_hung_as_they_are) {
  const gr::Mannequin man = gr::make_mannequin(24, 2.4, false);
  const gr::PartTree t = gr::part_tree(man.mesh());
  CHECK_MSG(t.parts >= 9, std::to_string(t.parts) + " parts: " + t.why);
  int32_t roots = 0;
  for (int32_t p = 0; p < t.parts; ++p) roots += t.parent[p] < 0 ? 1 : 0;
  CHECK_MSG(roots == 1, "one tree joins every part");
  for (const auto& [below, above] : kBends) {
    double share = 0;
    const int32_t p = part_of(man, t, below, &share), q = part_of(man, t, above);
    CHECK_MSG(share > 0.8, std::string(below) + " keeps " + std::to_string(share));
    CHECK_MSG(p != q, std::string(below) + " is a part of its own");
    const bool hung = t.parent[p] == q || t.parent[q] == p;
    CHECK_MSG(hung, std::string(below) + " hangs on " + above);
    if (!hung) continue;
    const gr::Part& marked = man.skeleton.part[man.skeleton.find(below)];
    const double off = gd::length(gd::sub(t.joint[t.parent[p] == q ? p : q], marked.from));
    CHECK_MSG(off < 0.05 * man.skeleton.height,
              std::string(below) + "'s joint is " + std::to_string(off) + " off");
  }
}

TEST(the_joints_are_laid_out_in_the_marked_frame) {
  const gr::Mannequin man = gr::make_mannequin(24, 2.4, false);
  gr::MeshFrames later = man.mesh();
  later.marked = 17;
  const gr::PartTree t = gr::part_tree(later);
  // A knee lies at the seam between its two parts, wherever the marked frame has the leg.
  const int32_t shin = part_of(man, t, "shin.l"), thigh = part_of(man, t, "thigh.l");
  CHECK(t.parent[shin] == thigh || t.parent[thigh] == shin);
  const gr::Vec3 knee = t.joint[t.parent[shin] == thigh ? shin : thigh];
  double near[2] = {1e30, 1e30};
  for (int32_t v = 0; v < man.verts; ++v)
    for (int side = 0; side < 2; ++side)
      if (t.part[v] == (side == 0 ? shin : thigh))
        near[side] = std::min(
            near[side],
            gd::length(gd::sub(man.at[17 * static_cast<size_t>(man.verts) + static_cast<size_t>(v)],
                               knee)));
  CHECK_MSG(near[0] < 5 && near[1] < 5, "the knee is " + std::to_string(near[0]) + " and " +
                                            std::to_string(near[1]) + " from its two sides");
}

TEST(a_mesh_with_no_parts_to_find_says_why) {
  const gr::Mannequin man = gr::make_mannequin(12, 2.0, false);
  gr::MeshFrames still = man.mesh();
  still.frames = 1;
  still.at = still.at.first(static_cast<size_t>(man.verts));
  gr::PartTree t = gr::part_tree(still);
  CHECK_MSG(t.parts == 0 && std::strstr(t.why, "one piece"), t.why);
  gr::MeshFrames bare = man.mesh();
  bare.tris = {};
  t = gr::part_tree(bare);
  CHECK_MSG(t.parts == 0 && std::strstr(t.why, "triangles"), t.why);
  gr::MeshFrames torn = man.mesh();
  torn.at = torn.at.first(torn.at.size() - 1);
  t = gr::part_tree(torn);
  CHECK_MSG(t.parts == 0 && std::strstr(t.why, "frames"), t.why);
  gr::Skeleton s;
  CHECK(!gr::draft_human(torn, {1, 0, 0}, s));
}
