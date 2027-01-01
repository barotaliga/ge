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
