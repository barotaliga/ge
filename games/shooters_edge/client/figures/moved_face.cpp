// See moved_face.hpp.
//
// ge:summary Cuts a marked face, bends it by a film's expression, bends limbs, follows a hand
// ge:keywords moved-face cut_face wear_face bend_limbs hand_way mouth_picture film
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#include "shooters_edge/client/figures/moved_face.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "core/output.hpp"
#include "detail/vec.hpp"
#include "face/sample.hpp"
#include "ragdoll/turn.hpp"

namespace shooters_edge::client {

namespace gf = ge::face;
namespace rd = ge::ragdoll;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::sub;

namespace {

bool same(const gf::Expression& a, const gf::Expression& b) { return gf::still(gf::add(a, b, -1)); }

// What every opened mouth holds: taken from the engine's own head, as they are all hung alike.
struct Mouth {
  MouthMesh mesh;
  ge::assets::Image picture;
};
const Mouth& mouth() {
  static const Mouth made = [] {
    Mouth m;
    const gf::SampleHead head = gf::make_sample_head();
    gf::Face face;
    std::string error;
    gf::Patch open;
    gf::Expression wide;
    wide.open = 1;
    if (gf::make_face(head.skin(), head.marks, face, error)) gf::bend(face, wide, open);
    if (open.inside_indices.size() < 3) return m;
    // Rows from lip to lip: the first triangle's third corner is the next row's first point.
    const uint32_t across = open.inside_indices[2];
    const uint32_t rows = uint32_t(open.inside.size()) / across;
    m.picture.width = int(across), m.picture.height = int(rows);
    for (uint32_t i = 0; i < across * rows; i++) {
      const uint32_t row = i / across;
      const uint8_t* rgb = &open.inside_rgb[size_t{i} * 3];
      m.picture.rgba.insert(m.picture.rgba.end(), {rgb[0], rgb[1], rgb[2], 255});
      m.mesh.uv.push_back((float(i % across) + 0.5f) / float(across));
      m.mesh.uv.push_back((float(row) + 0.5f) / float(rows));
    }
    m.mesh.tris = open.inside_indices;
    return m;
  }();
  return made;
}

}  // namespace

const MouthMesh& mouth_mesh() { return mouth().mesh; }
const ge::assets::Image& mouth_picture() { return mouth().picture; }

std::shared_ptr<const gf::Face> cut_face(const FrontFace& mark, const gf::Skin& skin,
                                         const gf::Stance& stance, double unit) {
  std::vector<gf::FrontMarks> read;
  std::string error;
  auto face = std::make_shared<gf::Face>();
  gf::Marks marks;
  bool made = gf::read_marks(mark.marks, read, error) && !read.empty();
  if (made) {
    gf::FrontMarks& f = read.front();
    for (size_t i = 0; i < 2; i++)
      for (size_t a = 0; a < 2; a++) f.eye[i][a] *= unit, f.mouth[i][a] *= unit;
    f.chin[0] *= unit, f.chin[1] *= unit;
    made = gf::lay_marks(skin, stance, f, marks, error) && gf::make_face(skin, marks, *face, error);
  }
  if (made) return face;
  ge::core::output::status("shooters_edge: " + std::string(mark.model) +
                           "'s face cannot move in a film: " + error);
  return nullptr;
}

void wear_face(WornFace& worn, const gf::Face& face, const gf::Expression& on,
               std::span<const float> frame, std::span<const float> normals) {
  if (worn.face != &face || !same(worn.on, on)) gf::bend(face, on, worn.patch);
  worn.face = &face, worn.on = on;
  const gf::Turned turned = gf::turned(face, frame);
  gf::pose(turned, worn.patch.at, frame, normals, worn.at, worn.normals);
  const size_t points = mouth_mesh().uv.size() / 2;
  // The mouth's inside comes first, before any eye balls.
  const bool open = face.marks.opens && (on.open > 0 || on.lip > 0);
  if (open && worn.patch.inside.size() >= points) {
    gf::pose(turned, std::span(worn.patch.inside).first(points), frame, normals, worn.mouth_at,
             worn.mouth_normals);
    return;
  }
  worn.mouth_at.assign(points * 3, 0), worn.mouth_normals.assign(points * 3, 0);
  for (size_t v = 0; v < points; v++) {
    std::copy_n(worn.at.begin(), 3, &worn.mouth_at[v * 3]);
    worn.mouth_normals[v * 3 + 1] = 1;
  }
}

Vec3 HandWay::at(const Vec3& p) const { return add(to, ge::core::rotate(turn, sub(p, from))); }
Vec3 HandWay::way(const Vec3& d) const { return ge::core::rotate(turn, d); }

namespace {

// The middle of the outer half of the forearm `fore` and its `hand` (-1: none of its own).
Vec3 far_end(const rd::Hide& hide, std::span<const Vec3> at, int32_t fore, int32_t hand,
             const Vec3& elbow) {
  const auto mine = [&](size_t v) {
    const auto p = int32_t(hide.tie[v].part);
    return p == fore || (hand >= 0 && p == hand);
  };
  const auto off = [&](size_t v) { return ge::detail::length(sub(at[v], elbow)); };
  double most = 0;
  for (size_t v = 0; v < at.size(); v++)
    if (mine(v)) most = std::max(most, off(v));
  Vec3 sum{0, 0, 0};
  double n = 0;
  for (size_t v = 0; v < at.size(); v++)
    if (mine(v) && off(v) * 2 >= most) sum = add(sum, at[v]), n++;
  return n > 0 ? ge::detail::mul(sum, 1 / n) : elbow;
}

}  // namespace

std::vector<rd::Bent> with_arms_hung(const Makeup& body, std::span<const rd::Bent> limbs,
                                     std::span<const Vec3> at) {
  using ge::detail::mul;
  std::vector<rd::Bent> out(limbs.begin(), limbs.end());
  if (at.size() != body.hide.marked.size()) return out;
  const rd::Physique& ph = body.hide.physique;
  std::array<rd::Placed, rd::kMostParts> was{};
  rd::place_parts(body.hide, at, std::span(was).first(size_t(ph.parts)));
  const auto part = [&](rd::PartKind kind, int32_t side) {
    for (int32_t i = 0; i < ph.parts; i++)
      if (ph.part[size_t(i)].kind == kind && ph.part[size_t(i)].side == side) return i;
    return -1;
  };
  const auto joint = [&](int32_t i) {
    const rd::Placed& p = was[size_t(i)];
    return add(p.p, rd::turn_vec(p.q, ph.part[size_t(i)].at_self));
  };
  const auto along = [&](int32_t i) {  // from its joint down the bone
    return ge::detail::normalized(sub(was[size_t(i)].p, joint(i)));
  };
  const int32_t left = part(rd::PartKind::upper_arm, 1), right = part(rd::PartKind::upper_arm, -1);
  if (left < 0 || right < 0) return out;
  Vec3 across = sub(joint(left), joint(right));
  across.y = 0;
  if (ge::detail::length(across) < 1e-6) return out;
  across = ge::detail::normalized(across);
  const Vec3 ahead{-across.z, 0, across.x};  // `across` x up

  for (const int32_t side : {1, -1}) {
    const int32_t upper = side > 0 ? left : right, fore = part(rd::PartKind::forearm, side);
    const auto said = [&](const rd::Bent& b) {
      return (b.part == rd::PartKind::upper_arm || b.part == rd::PartKind::forearm) &&
             (b.side == 0 || b.side == side);
    };
    const int32_t up = ph.part[size_t(upper)].parent;
    if (up < 0 || std::any_of(limbs.begin(), limbs.end(), said)) continue;
    const int32_t thigh = part(rd::PartKind::thigh, -side);
    const double stride = thigh < 0 ? 0 : ge::detail::dot(along(thigh), ahead);
    const auto turned = [&](int32_t i, const ge::core::Quat& parent, const ge::core::Quat& own) {
      return rd::joint_angles(ge::core::multiply(rd::inverse(ph.part[size_t(i)].neutral),
                                                 ge::core::multiply(rd::inverse(parent), own)));
    };
    // Turns part `i` at its joint from where the frame has it to `to`.
    const auto put = [&](int32_t i, const std::array<double, 3>& to) {
      const rd::Solid& s = ph.part[size_t(i)];
      const std::array<double, 3> is = turned(i, was[size_t(s.parent)].q, was[size_t(i)].q);
      std::array<double, 3> more{};
      for (size_t k = 0; k < 3; k++)  // counted the way the joint bends (posture.hpp)
        more[k] = (to[k] - is[k]) * (s.hi[k] >= -s.lo[k] ? 1 : -1);
      out.push_back(
          {.part = s.kind, .side = side, .flex = more[0], .away = more[1], .twist = more[2]});
    };
    const Vec3 down = ge::detail::normalized(
        add(add(Vec3{0, -1, 0}, mul(across, 0.2 * side)), mul(ahead, 0.5 * stride)));
    // Where the arm points is measured to its hand as the model has it: the bones laid in it run
    // only about so.
    const Vec3 shoulder = joint(upper);
    Vec3 to = along(upper);
    if (fore >= 0) {
      const Vec3 elbow = joint(fore);
      const Vec3 hand = far_end(body.hide, at, fore, part(rd::PartKind::hand, side), elbow);
      const rd::Solid& s = ph.part[size_t(fore)];
      const ge::core::Quat &q = was[size_t(fore)].q, &above = was[size_t(upper)].q;
      const std::array<double, 3> is = turned(fore, above, q);
      const auto reaches = [&](double flex) {
        const ge::core::Quat now = ge::core::multiply(
            above, ge::core::multiply(s.neutral, rd::joint_turn({flex, is[1], is[2]})));
        return sub(
            add(elbow, rd::turn_vec(ge::core::multiply(now, rd::inverse(q)), sub(hand, elbow))),
            shoulder);
      };
      constexpr int kSteps = 48;
      constexpr double kRest = 0.2;  // radians: an arm at rest is never quite straight
      const double lo = std::min(s.lo[0], is[0]), hi = std::max(s.hi[0], is[0]);
      double best = is[0];
      for (int n = 0; n <= kSteps; n++) {
        const double flex = lo + (hi - lo) * n / kSteps;
        if (ge::detail::length(reaches(flex)) > ge::detail::length(reaches(best))) best = flex;
      }
      best = std::min(best + kRest, hi);
      to = ge::detail::normalized(reaches(best));
      put(fore, {best, is[1], is[2]});
    }
    put(upper, turned(upper, was[size_t(up)].q,
                      ge::core::multiply(rd::quat_between(to, down), was[size_t(upper)].q)));
  }
  return out;
}

bool bend_limbs(const Makeup& body, std::span<const rd::Bent> limbs, std::vector<Vec3>& at,
                std::vector<Vec3>& normals, int32_t side, HandWay* hand) {
  if (at.size() != body.hide.marked.size()) return false;
  std::vector<Vec3> bent(at.size()), turned(normals.size());
  if (!rd::bend_body(body.hide, limbs, at, bent, normals, turned)) return false;
  if (hand != nullptr) {
    const rd::Skeleton& bones = body.hide.skeleton;
    const auto of = [&](rd::PartKind kind) {
      for (int32_t i = 0; i < bones.parts; i++)
        if (bones.part[size_t(i)].kind == kind && bones.part[size_t(i)].side == side) return i;
      return -1;
    };
    int32_t held = of(rd::PartKind::hand);
    if (held < 0) held = of(rd::PartKind::forearm);
    if (held >= 0) {
      std::array<rd::Placed, rd::kMostParts> was{}, is{};
      const auto parts = size_t(bones.parts);
      rd::place_parts(body.hide, at, std::span(was).first(parts));
      rd::place_parts(body.hide, bent, std::span(is).first(parts));
      const auto n = size_t(held);
      const ge::core::Quat& q = was[n].q;
      hand->turn = ge::core::multiply(is[n].q, {-q.x, -q.y, -q.z, q.w});
      hand->from = was[n].p, hand->to = is[n].p;
    }
  }
  at.swap(bent);
  if (!normals.empty()) normals.swap(turned);
  return true;
}

}  // namespace shooters_edge::client
