// See own_skeleton.hpp.
//
// ge:summary v_ragdoll: the bones of a player figure of our own, from the skeleton it is built with
// ge:keywords ragdoll own_skeleton own-figure skeleton warden parts gear pieces
// ge:skill shooter classic
// ge:test tests/shooters_edge_own_skeleton_test.cpp
#include "shooters_edge/client/figures/own_skeleton.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <span>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "detail/vec.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/client/figures/fallen_makeup.hpp"

namespace shooters_edge::client {
namespace {

namespace rg = ge::ragdoll;
namespace cl = ge::classic;
using cl::OwnJoint;
using ge::core::Vec3;
using rg::PartKind;

constexpr int kBodyPiece = 0;        // FigureParts::piece_of
constexpr double kFootM = 0.17;      // a foot forward of its ankle, and a hand past its fist's
constexpr double kHandM = 0.06;      // middle: the figure's joints end there
constexpr double kFootDropM = 0.05;  // the toes this far under the ankle

struct Row {
  std::string_view name, parent;
  int32_t side;
  PartKind kind;
  OwnJoint from, to;
};
constexpr Row kRows[] = {
    {"pelvis", "", 0, PartKind::pelvis, OwnJoint::pelvis, OwnJoint::waist},
    {"belly", "pelvis", 0, PartKind::belly, OwnJoint::waist, OwnJoint::chest},
    {"chest", "belly", 0, PartKind::chest, OwnJoint::chest, OwnJoint::neck},
    {"head", "chest", 0, PartKind::head, OwnJoint::neck, OwnJoint::crown},
    {"arm.r", "chest", -1, PartKind::upper_arm, OwnJoint::shoulder_r, OwnJoint::elbow_r},
    {"fore.r", "arm.r", -1, PartKind::forearm, OwnJoint::elbow_r, OwnJoint::fist_r},
    {"arm.l", "chest", 1, PartKind::upper_arm, OwnJoint::shoulder_l, OwnJoint::elbow_l},
    {"fore.l", "arm.l", 1, PartKind::forearm, OwnJoint::elbow_l, OwnJoint::fist_l},
    {"thigh.r", "pelvis", -1, PartKind::thigh, OwnJoint::hip_r, OwnJoint::knee_r},
    {"shin.r", "thigh.r", -1, PartKind::shin, OwnJoint::knee_r, OwnJoint::foot_r},
    {"thigh.l", "pelvis", 1, PartKind::thigh, OwnJoint::hip_l, OwnJoint::knee_l},
    {"shin.l", "thigh.l", 1, PartKind::shin, OwnJoint::knee_l, OwnJoint::foot_l},
};

Vec3 place(const float* p) {
  double w[3];
  ge::bsp::to_engine(p, w);
  return mirrored({w[0], w[1], w[2]});
}

// The figure's vertices `model` has, in order: all of them, or its body's; none for another model.
std::vector<uint32_t> taken(const cl::OwnFigure& f, const ge::morph::Model& model) {
  std::vector<uint32_t> all, body;
  for (uint32_t v = 0; v < f.parts.piece_of.size(); v++) {
    all.push_back(v);
    if (f.parts.piece_of[v] == kBodyPiece) body.push_back(v);
  }
  if (model.vertex_count() == all.size()) return all;
  if (model.vertex_count() == body.size()) return body;
  return {};
}

// Held gear on part `parent`: a straight bone through the middle of the mesh `at`, as long as the
// mesh is along the axis it reaches furthest on.
void add_gear(rg::Skeleton& s, std::string_view name, std::string_view parent,
              std::span<const Vec3> at) {
  if (at.empty()) return;
  constexpr std::array<double Vec3::*, 3> kAxes{&Vec3::x, &Vec3::y, &Vec3::z};
  Vec3 mid{0, 0, 0}, half{0, 0, 0};
  double most = -1;
  for (const auto axis : kAxes) {
    const auto [least, furthest] = std::ranges::minmax(at, {}, axis);
    const double reach = furthest.*axis - least.*axis;
    mid.*axis = std::accumulate(at.begin(), at.end(), 0.0,
                                [&](double sum, const Vec3& p) { return sum + p.*axis; }) /
                double(at.size());
    if (reach <= most) continue;
    most = reach;
    half = {0, 0, 0};
    half.*axis = reach / 2;
  }
  const int32_t bone = s.add(name, s.find(parent), PartKind::gear, 0, ge::detail::sub(mid, half),
                             ge::detail::add(mid, half));
  if (bone >= 0) s.part[size_t(bone)].pieces.push_back(mid);
}

}  // namespace

bool own_skeleton(const cl::OwnFigure& figure, const ge::morph::Model& model, rg::Skeleton& out,
                  int32_t& marked) {
  const std::vector<uint32_t> from = taken(figure, model);
  const size_t rest = figure.parts.stand;
  if (from.empty() || rest >= model.frames.size() || rest >= figure.skeleton.frames.size())
    return false;
  marked = int32_t(rest);
  out = {};
  out.name = figure.name;
  out.pose = model.frames[rest].name;

  const std::vector<float>& pose = model.frames[rest].positions;
  std::vector<Vec3> gun, axe;
  double low = 1e30, high = -1e30;
  for (size_t v = 0; v < from.size(); v++) {
    const Vec3 p = place(&pose[v * 3]);
    low = std::min(low, p.y);
    high = std::max(high, p.y);
    const int piece = figure.parts.piece_of[from[v]];
    if (piece == figure.parts.gun) gun.push_back(p);
    if (piece == figure.parts.axe) axe.push_back(p);
  }
  out.height = high - low;

  const cl::OwnSkeleton::Pose& joints = figure.skeleton.frames[rest];
  const auto joint = [&](OwnJoint j) { return place(joints[size_t(j)].data()); };
  for (const Row& r : kRows)
    out.add(r.name, r.parent.empty() ? -1 : out.find(r.parent), r.kind, r.side, joint(r.from),
            joint(r.to));
  // The hands past the fists and the feet before the ankles, where the figure's bones end.
  const auto hand = [&](std::string_view name, std::string_view arm, int32_t side, OwnJoint elbow,
                        OwnJoint fist) {
    const Vec3 way = ge::detail::normalized(ge::detail::sub(joint(fist), joint(elbow)));
    const int32_t part = out.add(name, out.find(arm), PartKind::hand, side, joint(fist),
                                 ge::detail::add(joint(fist), ge::detail::mul(way, kHandM)));
    // Named by its middle: round what it holds it lies as near the gun's bone as its own.
    if (part >= 0) out.part[size_t(part)].pieces.push_back(joint(fist));
  };
  hand("hand.r", "fore.r", -1, OwnJoint::elbow_r, OwnJoint::fist_r);
  hand("hand.l", "fore.l", 1, OwnJoint::elbow_l, OwnJoint::fist_l);
  const auto foot = [&](std::string_view name, std::string_view shin, int32_t side, OwnJoint at) {
    out.add(name, out.find(shin), PartKind::foot, side, joint(at),
            ge::detail::add(joint(at), {kFootM, -kFootDropM, 0}));
  };
  foot("foot.r", "shin.r", -1, OwnJoint::foot_r);
  foot("foot.l", "shin.l", 1, OwnJoint::foot_l);
  add_gear(out, "gun", "hand.r", gun);
  add_gear(out, "axe", "chest", axe);
  return true;
}

}  // namespace shooters_edge::client
