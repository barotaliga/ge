// The human skeleton laid on a player figure's own joints (own_rig.hpp).
//
// ge:summary v_ragdoll: a player figure of our own falls on the skeleton it was built with
// ge:keywords ragdoll own_rig own-figure skeleton rig anatomy_shape joint-ranges fold
// ge:skill shooter classic
// ge:test tests/shooters_edge_own_rig_test.cpp
#include "shooters_edge/client/own_rig.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "morph/model.hpp"
#include "ragdoll/anatomy.hpp"
#include "shooters_edge/classic/own_figure.hpp"

namespace shooters_edge::client {
namespace {

namespace rg = ge::ragdoll;
namespace cl = ge::classic;
using cl::OwnJoint;
using cl::OwnLimb;
using ge::core::Vec3;

constexpr int kBodyPiece = 0, kGunPiece = 1;  // FigureParts::piece_of
constexpr double kWidenDeg = 15;              // a joint's range past what the frames reach
// A knee's or an elbow's far end this far off its parent's line (of its length) shows the way it
// folds.
constexpr double kFoldShare = 0.1;

// The template's joints by name: the figure's joint there, the limb of the bone that ends at it,
// and the limb that hangs from it (the same: none does).
struct JointRow {
  std::string_view name;
  OwnJoint at;
  OwnLimb ends, hangs;
};
constexpr JointRow kRows[] = {
    {"pelvis", OwnJoint::pelvis, OwnLimb::pelvis, OwnLimb::pelvis},
    {"waist", OwnJoint::waist, OwnLimb::pelvis, OwnLimb::chest},
    {"chest", OwnJoint::chest, OwnLimb::chest, OwnLimb::head},
    {"neck", OwnJoint::neck, OwnLimb::head, OwnLimb::head},
    {"head", OwnJoint::crown, OwnLimb::head, OwnLimb::head},
    {"hip_r", OwnJoint::hip_r, OwnLimb::pelvis, OwnLimb::thigh_r},
    {"knee_r", OwnJoint::knee_r, OwnLimb::thigh_r, OwnLimb::shin_r},
    {"foot_r", OwnJoint::foot_r, OwnLimb::shin_r, OwnLimb::shin_r},
    {"hip_l", OwnJoint::hip_l, OwnLimb::pelvis, OwnLimb::thigh_l},
    {"knee_l", OwnJoint::knee_l, OwnLimb::thigh_l, OwnLimb::shin_l},
    {"foot_l", OwnJoint::foot_l, OwnLimb::shin_l, OwnLimb::shin_l},
    {"shoulder_r", OwnJoint::shoulder_r, OwnLimb::chest, OwnLimb::upper_r},
    {"elbow_r", OwnJoint::elbow_r, OwnLimb::upper_r, OwnLimb::fore_r},
    {"hand_r", OwnJoint::fist_r, OwnLimb::fore_r, OwnLimb::fore_r},
    {"shoulder_l", OwnJoint::shoulder_l, OwnLimb::chest, OwnLimb::upper_l},
    {"elbow_l", OwnJoint::elbow_l, OwnLimb::upper_l, OwnLimb::fore_l},
    {"hand_l", OwnJoint::fist_l, OwnLimb::fore_l, OwnLimb::fore_l},
};

const JointRow* row_of(const rg::Shape& s, int32_t joint) {
  for (const JointRow& r : kRows)
    if (r.name == s.joint[size_t(joint)].name) return &r;
  return nullptr;
}

Vec3 to_world(const float* p) {
  double w[3];
  ge::brush::to_engine(p, w);
  return {w[0], w[1], w[2]};
}
Vec3 minus(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 plus(const Vec3& a, const Vec3& b, double k) {
  return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k};
}
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(const Vec3& a) { return std::sqrt(dot(a, a)); }
Vec3 unit(const Vec3& a) {
  const double l = length(a);
  return l > 0 ? Vec3{a.x / l, a.y / l, a.z / l} : Vec3{0, 0, 0};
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

// The template's ranges at each joint, widened to every angle the figure's frames reach, and the
// way its knees and elbows fold.
void ranges(const cl::OwnSkeleton& bones, const std::array<OwnJoint, rg::kMaxJoints>& at,
            rg::Rig& rig) {
  rg::Shape& s = rig.shape;
  for (int32_t i = 0; i < s.limits; i++) {
    rg::LimitDef& l = s.limit[size_t(i)];
    if (l.min_deg < 0) continue;  // held as it died
    const rg::BoneDef &parent = s.bone[l.parent], &child = s.bone[l.child];
    const size_t j = child.a, far = child.b, near = parent.a == j ? parent.b : parent.a;
    for (const cl::OwnSkeleton::Pose& pose : bones.frames) {
      const Vec3 mid = to_world(pose[size_t(at[j])].data());
      const Vec3 a = unit(minus(to_world(pose[size_t(at[near])].data()), mid));
      const Vec3 b = unit(minus(to_world(pose[size_t(at[far])].data()), mid));
      const double deg =
          ge::core::libm::acos(std::clamp(dot(a, b), -1.0, 1.0)) * 180 / std::numbers::pi;
      l.min_deg = std::max(0.0, std::min(l.min_deg, deg - kWidenDeg));
      l.max_deg = std::min(180.0, std::max(l.max_deg, deg + kWidenDeg));
    }
    const bool knee = std::string_view(s.joint[j].name).starts_with("knee");
    const bool elbow = std::string_view(s.joint[j].name).starts_with("elbow");
    if (!knee && !elbow) continue;
    // The side the far end leans to off the parent's line as it stands; nearly straight, a body's
    // way: a knee back, an elbow forward (the figure faces +x).
    const Vec3 line = unit(minus(rig.joint_rest[j], rig.joint_rest[near]));
    const Vec3 reach = minus(rig.joint_rest[far], rig.joint_rest[j]);
    Vec3 off = plus(reach, line, -dot(reach, line));
    if (length(off) < kFoldShare * length(reach)) {
      const Vec3 way{knee ? -1.0 : 1.0, 0, 0};
      off = plus(way, line, -dot(way, line));
    }
    if (length(off) <= 1e-6) continue;
    l.hinge = 1;
    l.fold = unit(off);
  }
}

}  // namespace

std::vector<uint8_t> own_pieces(const cl::OwnFigure& figure, const ge::morph::Model& model) {
  const std::vector<int>& piece = figure.parts.piece_of;
  if (model.vertex_count() != piece.size()) return {};
  std::vector<uint8_t> out;
  out.reserve(piece.size());
  for (const int p : piece) out.push_back(uint8_t(p));
  return out;
}

RigLater own_rig(const cl::OwnFigure& figure, const ge::morph::Model& model) {
  const std::vector<uint32_t> from = taken(figure, model);
  const size_t rest = figure.parts.stand;
  if (from.empty() || rest >= model.frames.size() || rest >= figure.skeleton.frames.size())
    return {};

  auto rig = std::make_shared<rg::Rig>();
  rig->shape = rg::anatomy_shape();
  const rg::Shape& s = rig->shape;
  rig->parts = int32_t(OwnLimb::count);
  static_assert(size_t(OwnLimb::count) <= size_t(rg::kMaxParts));
  rig->parent.fill(-1);
  std::array<OwnJoint, rg::kMaxJoints> at{};
  for (int32_t j = 0; j < s.joints; j++) {
    const JointRow* row = row_of(s, j);
    if (row == nullptr) return {};  // the template has a joint this table does not know
    at[size_t(j)] = row->at;
    rig->joint_rest[size_t(j)] = to_world(figure.skeleton.frames[rest][size_t(row->at)].data());
    rig->joint_parts[size_t(j)] = row->ends == row->hangs ? 1 : 2;
    rig->joint_part[size_t(j)] = {uint8_t(row->ends), uint8_t(row->hangs)};
    if (row->ends != row->hangs) rig->parent[size_t(row->hangs)] = int8_t(row->ends);
  }
  for (int32_t b = 0; b < s.bones; b++)
    rig->part_of[size_t(b)] = uint8_t(row_of(s, s.bone[size_t(b)].b)->ends);

  const std::vector<float>& pose = model.frames[rest].positions;
  // As it stands: the gun in the right hand, the axe on its back.
  const auto held = uint8_t(OwnLimb::fore_r), slung = uint8_t(OwnLimb::chest);
  Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
  for (size_t v = 0; v < from.size(); v++) {
    const int piece = figure.parts.piece_of[from[v]];
    rig->part.push_back(piece == kBodyPiece  ? uint8_t(figure.skeleton.limbs[from[v]])
                        : piece == kGunPiece ? held
                                             : slung);
    const Vec3 p = to_world(&pose[v * 3]);
    rig->rest.push_back(p);
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  rig->size = length(minus(hi, lo));
  rig->frames_read = int32_t(figure.skeleton.frames.size());
  ranges(figure.skeleton, at, *rig);
  rig->derived = rig->anatomical = true;

  std::promise<std::shared_ptr<const rg::Rig>> ready;
  ready.set_value(std::move(rig));
  return ready.get_future().share();
}

}  // namespace shooters_edge::client
