// The player figure of our own falls on the skeleton it was built with (client/own_rig.hpp).
//
// ge:summary The warden's ragdoll rig: its joints, its limbs, what it holds, its joint ranges
// ge:keywords own_rig ragdoll rig warden player-model skeleton test
// ge:skill shooter testing
#include "shooters_edge/client/own_rig.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "check.hpp"
#include "ragdoll/derive.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/client/ragdolls.hpp"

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

Vec3 world(const float* p) {
  double w[3];
  ge::brush::to_engine(p, w);
  return {w[0], w[1], w[2]};
}

std::vector<Vec3> pose_of(const ge::morph::Model& m, size_t frame) {
  std::vector<Vec3> out;
  for (size_t v = 0; v < m.vertex_count(); v++)
    out.push_back(world(&m.frames[frame].positions[v * 3]));
  return out;
}

double apart(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

}  // namespace

TEST(a_dying_figures_joints_are_its_skeletons) {
  // Laid over the frames a body turns limp in, whichever of the gun and the axe is in the hand and
  // whether it still is: every joint within a few centimetres of where the figure's own bones put
  // it.
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  const auto later = se::own_rig(f, f.body);
  const rg::Rig* rig = se::rig_now(later);
  CHECK(rig != nullptr && rig->derived && rig->anatomical);
  if (rig == nullptr) return;
  CHECK(se::rig_fits(rig, 1, f.body.vertex_count()));
  // The template's joints and the figure's are listed alike.
  CHECK(rig->shape.joints == int32_t(cl::OwnJoint::count));
  const std::vector<uint8_t> pieces = se::own_pieces(f, f.body);
  CHECK(pieces.size() == f.body.vertex_count());
  for (const size_t frame : {size_t{44}, size_t{54}, size_t{70}, size_t{94}}) {
    const std::vector<Vec3> pose = pose_of(f.body, frame);
    rg::Skin skin;
    const rg::Body body = se::figure_body(rig->shape, rig, pose, f.body.indices, {}, {0, 0, 0}, {},
                                          0.02, skin, se::held_pieces(pose, pieces));
    double worst = 0;
    for (int32_t j = 0; j < rig->shape.joints; j++)
      worst = std::max(
          worst, apart(body.at[size_t(j)], world(f.skeleton.frames[frame][size_t(j)].data())));
    CHECK_MSG(worst < 0.06, f.body.frames[frame].name + ": a joint " + std::to_string(worst * 100) +
                                " cm from the figure's own");
    // The skin starts where the frame had it, what it holds included.
    std::vector<Vec3> skinned(pose.size());
    rg::pose_skin(body, skin, skinned, {});
    double off = 0;
    for (size_t v = 0; v < pose.size(); v++) off = std::max(off, apart(skinned[v], pose[v]));
    CHECK_MSG(off < 0.01, f.body.frames[frame].name + ": skin " + std::to_string(off) + " m off");
  }
}

TEST(a_body_turns_limp_with_its_weapon_in_the_hand) {
  // The frames a third of the way through a death, where v_ragdoll_start leaves it by default: the
  // gun (the axe) still touches the right hand, so the limp body falls holding it.
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  const std::vector<uint8_t> pieces = se::own_pieces(f, f.body);
  for (const auto& [first, count] :
       std::vector<std::pair<int, int>>{{41, 9}, {50, 11}, {61, 9}, {70, 15}, {85, 9}, {94, 9}}) {
    const int limp = first + se::limp_step(0.35, uint8_t(count)) - 1;
    const std::vector<Vec3> pose = pose_of(f.body, size_t(limp));
    const uint8_t held = first == 41 ? 2 : 1;
    double near = 1e9;
    for (size_t v = 0; v < pose.size(); v++)
      if (pieces[v] == held)
        for (const uint32_t h : f.parts.rear_hand) near = std::min(near, apart(pose[v], pose[h]));
    CHECK_MSG(near < 0.02, f.body.frames[size_t(limp)].name + ": its weapon " +
                               std::to_string(near * 100) + " cm from the hand");
  }
}

TEST(what_a_limp_body_holds_stays_out_of_the_floor) {
  // A rod gripped 10 cm over the floor whose far end is 30 cm under it and whose butt is too: it
  // turns up about the grip, no shorter, and stays by the hand.
  const std::vector<uint8_t> pieces{0, 1, 1, 1, 1};
  std::vector<Vec3> at{
      {0, 0.12, 0}, {0, 0.1, 0}, {0.7, -0.3, 0}, {0.35, -0.1, 0.02}, {-0.2, 0.2, 0}};
  const std::vector<se::HeldPiece> held = se::held_pieces(at, pieces);
  CHECK(held.size() == 1 && held[0].verts.size() == 4 && held[0].grip == 1 && held[0].near == 0);
  const double long_was = apart(at[1], at[2]);
  const rg::World floor{[](void*, const Vec3& from, const Vec3& to, double radius) {
                          rg::Contact c;
                          c.hit = to.y < radius && from.y > 0;
                          c.at = {to.x, radius, to.z};
                          return c;
                        },
                        nullptr};
  se::keep_held_out(held, floor, at);
  for (size_t v = 1; v < at.size(); v++) CHECK_MSG(at[v].y > 0, std::to_string(at[v].y));
  CHECK(std::abs(apart(at[1], at[2]) - long_was) < 1e-9);
  CHECK(apart(at[0], at[1]) < 0.1);
}

TEST(the_body_the_visible_weapons_draw_has_a_rig_and_a_stranger_has_none) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  ge::morph::Model bare;
  bool own = false;
  const cl::OpenModel no_pack = [](std::string_view, ge::morph::Model&) { return false; };
  CHECK(cl::own_figure_model(f, "progs/vwplayer.mdl", no_pack, bare, &own));
  CHECK(se::own_pieces(f, bare).empty());
  const auto later = se::own_rig(f, bare);
  const rg::Rig* rig = se::rig_now(later);
  CHECK(se::rig_fits(rig, 1, bare.vertex_count()));
  if (rig != nullptr) {
    for (int limb = 0; limb < rig->parts; limb++)
      CHECK(std::count(rig->part.begin(), rig->part.end(), limb) > 20);
    // A body's ranges, and no wider than the angle can be.
    for (int32_t i = 0; i < rig->shape.limits; i++) {
      const rg::LimitDef& l = rig->shape.limit[size_t(i)];
      CHECK(l.min_deg < 0 || (l.min_deg < l.max_deg && l.max_deg <= 180));
    }
  }
  CHECK(!se::own_rig(f, f.head).valid());
}
