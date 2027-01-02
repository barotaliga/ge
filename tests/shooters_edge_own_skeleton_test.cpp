// The player figure of our own falls on the skeleton it was built with
// (client/figures/own_skeleton.hpp): a man's parts between its own joints, its flesh where its
// limbs are, its weapons gear he lets go.
//
// ge:summary The warden's bones as a body: its parts at its joints, whole limbs, weapons as gear
// ge:keywords own_skeleton ragdoll skeleton warden player-model makeup gear gun axe test
// ge:skill shooter testing
#include "shooters_edge/client/figures/own_skeleton.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/client/figures/fallen_draw.hpp"
#include "shooters_edge/client/figures/fallen_makeup.hpp"
#include "shooters_edge_fallen_support.hpp"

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
  ge::bsp::to_engine(p, w);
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

TEST(torn_apart_he_fits_the_room_a_body_is_drawn_in) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  rg::Skeleton s;
  se::MakeupFrames mesh = frames_of(f.body);
  CHECK(se::own_skeleton(f, f.body, s, mesh.marked));
  se::Born born;
  born.makeup = se::make_up(s, mesh);
  CHECK(born.makeup != nullptr);
  if (born.makeup == nullptr) return;
  std::vector<ge::render::MorphModel> morphs;
  se::FallenPool pool;
  se::list_fallen_pool(morphs, mesh.verts, uint32_t(mesh.tris.size()), pool);
  CHECK(se::fallen_fits(pool, *born.makeup));

  // Standing on a floor, then in pieces: what is laid bare fits.
  const ge::test::Floor floor;
  se::FallenWorld world;
  world.hull = &floor.hull;
  se::FallenBodies bodies;
  const double eye[3] = {0, 1, 0};
  born.figure.entity = 5;
  born.figure.dead = true;
  std::vector<Vec3> stood;
  for (size_t v = 0; v < mesh.verts; ++v)
    stood.push_back(se::mirrored(mesh.at[size_t(mesh.marked) * mesh.verts + v]));
  born.verts = stood;
  const int32_t place = se::lay_down(bodies, world, born, eye, 0);
  CHECK(place >= 0);
  if (place < 0) return;
  se::burst_fallen(bodies, world, place, 0);
  se::FallenShape shape;
  se::cut_fallen(bodies.bodies[size_t(place)], shape);
  CHECK(!shape.stump_index.empty());
  CHECK_MSG(shape.stumps.size() <= se::kFallenStumpVerts, std::to_string(shape.stumps.size()));
  CHECK(shape.stump_index.size() <= se::kFallenStumpIndices);
  se::FallenPose pose;
  se::carry_fallen(bodies.bodies[size_t(place)], shape, pose);
  CHECK(pose.inner.size() == shape.stumps.size());
}

TEST(the_finest_men_fit_cut_open_and_one_past_the_room_is_told_once) {
  // The most a carving was seen to add, by the man it was added to.
  const std::pair<uint32_t, uint32_t> men[] = {
      {828, 2083}, {1196, 2467}, {1240, 2609}, {1964, 3061}};
  for (const auto& [verts, cut] : men) {
    std::vector<ge::render::MorphModel> morphs;
    se::FallenPool pool;
    se::list_fallen_pool(morphs, verts, 6000, pool);  // he is the finest model there
    auto made = std::make_shared<se::Makeup>();
    made->carving.verts = verts;
    made->carving.cut.resize(cut);
    CHECK(se::fallen_has_room(pool, made));
    CHECK(pool.refused.empty());
    made->carving.cut.resize(pool.verts);
    CHECK(!se::fallen_has_room(pool, made));
    CHECK(!se::fallen_has_room(pool, made));
    CHECK(pool.refused.size() == 1u);
  }
}
