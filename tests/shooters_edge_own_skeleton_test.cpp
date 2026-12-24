// The player figure of our own falls on the skeleton it was built with (client/own_skeleton.hpp):
// a man's parts between its own joints, its flesh where its limbs are, its weapons gear he lets go.
//
// ge:summary The warden's bones as a body: its parts at its joints, whole limbs, weapons as gear
// ge:keywords own_skeleton ragdoll skeleton warden player-model makeup gear gun axe test
// ge:skill shooter testing
#include "shooters_edge/client/own_skeleton.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "check.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/client/fallen_makeup.hpp"

namespace {

namespace cl = ge::classic;
namespace rg = ge::ragdoll;
namespace se = shooters_edge::client;
using ge::core::Vec3;

const cl::OwnFigure& warden() {
  std::string error;
  const cl::OwnFigure* f = cl::own_figure("warden", &error);
  CHECK_MSG(f != nullptr, error);
  static const cl::OwnFigure none;
  return f != nullptr ? *f : none;
}

Vec3 in_body(const float* p) {
  double w[3];
  ge::brush::to_engine(p, w);
  return se::mirrored({w[0], w[1], w[2]});
}

se::MakeupFrames frames_of(const ge::morph::Model& m) {
  se::MakeupFrames f;
  f.verts = uint32_t(m.vertex_count());
  f.frames = uint32_t(m.frames.size());
  f.tris = m.indices;
  for (const auto& frame : m.frames)
    for (size_t v = 0; v < f.verts; ++v) f.at.push_back(in_body(&frame.positions[v * 3]));
  return f;
}

double apart(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

}  // namespace

TEST(the_figures_body_is_a_man_at_its_own_joints_with_its_weapons_as_gear) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  rg::Skeleton s;
  se::MakeupFrames mesh = frames_of(f.body);
  CHECK(se::own_skeleton(f, f.body, s, mesh.marked));
  const auto made = se::make_up(s, mesh);
  CHECK(made != nullptr);
  if (made == nullptr) return;
  // Every limb of him has skin of its own.
  std::vector<int> skin(size_t(s.parts), 0);
  for (const uint8_t p : made->hide.owner)
    if (p < s.parts) ++skin[p];
  for (int32_t p = 0; p < s.parts; ++p)
    CHECK_MSG(skin[size_t(p)] > 8, "part " + std::to_string(p) + " has " +
                                       std::to_string(skin[size_t(p)]) + " vertices");
  // What he holds and carries is gear.
  CHECK(
      std::ranges::any_of(s.part, [](const rg::Part& p) { return p.tissue == rg::Tissue::gear; }));

  // Laid on a death's frames the skin is where the frame has it: his bones follow his own.
  for (const size_t frame : {size_t{44}, size_t{54}, size_t{70}, size_t{94}}) {
    std::vector<rg::Placed> at(size_t(s.parts));
    const std::span<const Vec3> pose(&mesh.at[frame * mesh.verts], mesh.verts);
    rg::place_parts(made->hide, pose, at);
    const rg::Pelt pelt = rg::tie_skin(made->hide, pose, at);
    std::vector<Vec3> skinned(mesh.verts);
    rg::carry_skin(made->hide, pelt, rg::make_corpse(made->hide.physique, at, {}, 0, {0, 0, 0}, 1),
                   skinned);
    double off = 0;
    for (size_t v = 0; v < skinned.size(); ++v) off = std::max(off, apart(skinned[v], pose[v]));
    CHECK_MSG(off < 0.01, f.body.frames[frame].name + ": skin " + std::to_string(off) + " m off");
  }
}

TEST(the_body_the_visible_weapons_draw_has_the_same_bones_and_a_stranger_has_none) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  ge::morph::Model bare;
  bool own = false;
  const cl::OpenModel no_pack = [](std::string_view, ge::morph::Model&) { return false; };
  CHECK(cl::own_figure_model(f, "progs/vwplayer.mdl", no_pack, bare, &own));
  rg::Skeleton s;
  se::MakeupFrames mesh = frames_of(bare);
  CHECK(se::own_skeleton(f, bare, s, mesh.marked));
  CHECK(se::make_up(s, mesh) != nullptr);
  CHECK(!se::own_skeleton(f, f.head, s, mesh.marked));
}
