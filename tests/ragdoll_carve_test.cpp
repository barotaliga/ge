// engine/ragdoll's cut: a whole body draws its own mesh and nothing else; a torn joint leaves two
// closed solids that share no corner, their skin the skin there was; the piece that came off
// moves with its own limb and leaves nothing behind; a limb that hangs keeps its strip of skin;
// and a creature is cut the same way every time.
//
// ge:summary Test: a torn body's halves are closed, share nothing and keep all of their skin
// ge:keywords test ragdoll carve cut stump tear hang strap closed mesh area deterministic
// ge:skill assets testing
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "check.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/carve.hpp"
#include "ragdoll_support.hpp"

namespace {

namespace gr = ge::ragdoll;
namespace gd = ge::detail;
using ge::test::dead;
using ge::test::dummy;
using gr::Vec3;

const gr::Carving& carving() {
  static const gr::Carving c = gr::carve(dummy().hide, dummy().man.tris);
  return c;
}

// A corpse as it stands, its mesh and its triangles as they are torn.
struct Cut {
  gr::Corpse corpse;
  gr::Pelt skin;
  gr::Raw raw;
  gr::RawIndex index;
  std::vector<Vec3> at;

  explicit Cut(int32_t frame = 0) : corpse(dead(dummy(), frame)) {
    std::array<gr::Placed, gr::kMostParts> parts;
    gr::place_parts(dummy().hide, dummy().pose(frame), parts);
    skin = gr::tie_skin(dummy().hide, dummy().pose(frame), parts);
    raw = gr::lay_bare(carving(), dummy().hide, skin);
    draw();
  }
  void draw() {
    at.assign(carving().total(), {0, 0, 0});
    gr::carry_skin(dummy().hide, skin, corpse,
                   std::span<Vec3>(at.data(), static_cast<size_t>(carving().verts)));
    gr::carry_raw(carving(), raw, corpse, at);
    gr::raw_index(carving(), corpse, index);
  }
  double area(const std::vector<uint32_t>& tris) const {
    double sum = 0;
    for (size_t t = 0; t < tris.size(); t += 3)
      sum += 0.5 * gd::length(gd::cross(gd::sub(at[tris[t + 1]], at[tris[t]]),
                                        gd::sub(at[tris[t + 2]], at[tris[t]])));
    return sum;
  }
};

using Place = std::tuple<int64_t, int64_t, int64_t>;
Place place(const Vec3& p) {
  return {std::llround(p.x * 1e4), std::llround(p.y * 1e4), std::llround(p.z * 1e4)};
}

// The edges of the drawn triangles with no other side, by place.
int open_edges(const Cut& c) {
  std::map<std::pair<Place, Place>, int> edge;
  for (const std::vector<uint32_t>* list : {&c.index.skin, &c.index.stumps})
    for (size_t t = 0; t < list->size(); t += 3)
      for (size_t k = 0; k < 3; ++k) {
        const Place a = place(c.at[(*list)[t + k]]), b = place(c.at[(*list)[t + (k + 1) % 3]]);
        if (a != b) ++edge[std::minmax(a, b)];
      }
  int open = 0;
  for (const auto& [e, n] : edge) open += n % 2;
  return open;
}

}  // namespace

TEST(a_whole_body_is_its_own_mesh) {
  const Cut c;
  CHECK(c.index.skin == dummy().man.tris);
  CHECK(c.index.stumps.empty());
  CHECK(open_edges(c) == 0);
}

TEST(a_torn_joint_leaves_two_closed_solids) {
  const double whole = Cut().area(dummy().man.tris);
  for (const char* name :
       {"head", "neck", "arm.l", "fore.r", "hand.l", "thigh.r", "shin.l", "foot.r", "chest"}) {
    Cut c;
    gr::tear(c.corpse, dummy().part(name));
    c.draw();
    CHECK_MSG(!c.index.stumps.empty(), std::string(name) + " shows no inside");
    CHECK_MSG(open_edges(c) == 0,
              std::string(name) + " leaves " + std::to_string(open_edges(c)) + " open edges");
    const double skin = c.area(c.index.skin);
    CHECK_MSG(std::fabs(skin - whole) < 1e-3 * whole,
              std::string(name) + " changes the skin by " + std::to_string(skin / whole - 1));
    CHECK_MSG(c.index.source.size() * 3 == c.index.skin.size(), "a source for each triangle");
  }
}

TEST(what_comes_off_takes_all_of_itself_along) {
  // Every limb torn off and each piece carried its own way: no triangle reaches between two.
  Cut c;
  for (const char* name : {"head", "arm.l", "arm.r", "thigh.l", "thigh.r"})
    gr::tear(c.corpse, dummy().part(name));
  for (size_t i = 0; i < static_cast<size_t>(c.corpse.parts); ++i)
    c.corpse.part[i].at.p.x += 1000.0 * c.corpse.island[i];
  c.draw();
  double most = 0;
  for (const std::vector<uint32_t>* list : {&c.index.skin, &c.index.stumps})
    for (size_t t = 0; t < list->size(); t += 3)
      for (size_t k = 0; k < 3; ++k)
        most = std::max(most,
                        gd::length(gd::sub(c.at[(*list)[t + k]], c.at[(*list)[t + (k + 1) % 3]])));
  CHECK_MSG(most < 0.3 * c.corpse.height,
            "a triangle " + std::to_string(most) + " long ties two pieces");
  std::set<int32_t> pieces(c.corpse.island.begin(), c.corpse.island.begin() + c.corpse.parts);
  CHECK_MSG(pieces.size() >= 6, std::to_string(pieces.size()) + " pieces of six");
}

TEST(a_hanging_limb_keeps_its_strip_of_skin) {
  Cut c;
  const int32_t arm = dummy().part("fore.l");
  gr::hang(c.corpse, arm);
  c.draw();
  Cut off;
  gr::tear(off.corpse, arm);
  off.draw();
  CHECK_MSG(!c.index.stumps.empty(), "it shows its inside");
  CHECK_MSG(c.index.skin != off.index.skin, "but not all of its skin is cut");
  // Pulled a little apart, the strip still reaches from one side to the other.
  std::set<uint32_t> above, below;
  const auto side = [&](uint32_t v) {
    const size_t part =
        v < carving().verts ? dummy().hide.owner[v] : c.raw.part[v - carving().verts];
    int32_t p = static_cast<int32_t>(part);
    while (p >= 0 && p != arm) p = dummy().man.skeleton.part[static_cast<size_t>(p)].parent;
    return p == arm;
  };
  int strip = 0;
  for (size_t t = 0; t < c.index.skin.size(); t += 3) {
    const bool a = side(c.index.skin[t]), b = side(c.index.skin[t + 1]),
               d = side(c.index.skin[t + 2]);
    strip += a != b || b != d;
  }
  CHECK_MSG(strip > 0, "no skin goes over the wound");
}

TEST(a_creature_is_cut_the_same_every_time) {
  const gr::Carving a = gr::carve(dummy().hide, dummy().man.tris, 5);
  const gr::Carving b = gr::carve(dummy().hide, dummy().man.tris, 5);
  CHECK(a.split_index == b.split_index && a.stump_index == b.stump_index &&
        a.stump_uv == b.stump_uv);
  CHECK(a.cut.size() == b.cut.size());
  for (size_t i = 0; i < a.cut.size(); ++i) CHECK(a.cut[i].weight == b.cut[i].weight);
  CHECK(gr::flesh_texture(3) == gr::flesh_texture(3));
  CHECK(gr::flesh_texture(3).size() == size_t{4} * gr::kFleshSize * gr::kFleshSize);
  for (const auto& uv : a.stump_uv) CHECK(uv[0] >= -4 && uv[0] <= 4 && uv[1] >= 0 && uv[1] <= 1);
}
