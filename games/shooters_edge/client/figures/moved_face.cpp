// See moved_face.hpp.
//
// ge:summary Cuts a marked face, bends it by a film's expression, bends limbs, follows a hand
// ge:keywords moved-face cut_face wear_face bend_limbs hand_way inside_picture film
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#include "shooters_edge/client/figures/moved_face.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <map>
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

// Taken from the engine's own head: every face's is laid alike and in the same colours.
struct Inside {
  InsideMesh mesh;
  ge::assets::Image picture;
  uint32_t corners = 0;  // of `Patch::inside`
};

// A triangle's colours lie in a tile of their own, so that they run evenly from corner to corner,
// its corners `kEdge` texels in so that a smaller copy of the picture mixes in no neighbour's. The
// picture's sides are powers of two: a game may scale any other to one, and the tiles with it.
constexpr uint32_t kTile = 8, kEdge = 2, kRun = kTile - 1 - 2 * kEdge, kTilesAcross = 64;

Inside make_inside() {
  Inside made;
  const gf::SampleHead head = gf::make_sample_head();
  gf::Face face;
  std::string error;
  if (!gf::make_face(head.skin(), head.marks, face, error)) return made;
  const gf::Patch& rest = face.rest;
  made.corners = uint32_t(rest.inside.size());
  using Three = std::array<uint32_t, 3>;
  std::map<Three, Three> points;                     // a triangle either way round: its points
  std::map<std::array<uint8_t, 9>, uint32_t> tiles;  // three colours: where they lie
  const auto rgb = [&rest](uint32_t corner) { return &rest.inside_rgb[size_t{corner} * 3]; };
  for (size_t t = 0; t + 2 < rest.inside_indices.size(); t += 3) {
    const Three asked = {rest.inside_indices[t], rest.inside_indices[t + 1],
                         rest.inside_indices[t + 2]};
    Three key = asked;
    std::ranges::sort(key);
    const auto [at, fresh] = points.try_emplace(key);
    if (fresh) {
      std::array<uint8_t, 9> colours{};
      for (size_t c = 0; c < 3; c++) std::copy_n(rgb(key[c]), 3, &colours[c * 3]);
      tiles.try_emplace(colours, uint32_t(tiles.size()));
      for (size_t c = 0; c < 3; c++) {
        at->second[c] = uint32_t(made.mesh.corner.size());
        made.mesh.corner.push_back(key[c]);
      }
    }
    for (const uint32_t corner : asked)
      made.mesh.tris.push_back(at->second[size_t(std::ranges::find(key, corner) - key.begin())]);
  }
  const uint32_t rows = uint32_t(tiles.size() + kTilesAcross - 1) / kTilesAcross;
  const uint32_t wide = kTilesAcross * kTile, high = std::bit_ceil(std::max(rows, 1u) * kTile);
  made.picture.width = int(wide), made.picture.height = int(high);
  made.picture.rgba.assign(size_t{wide} * high * 4, 255);
  for (const auto& [colours, tile] : tiles)
    for (uint32_t y = 0; y < kTile; y++)
      for (uint32_t x = 0; x < kTile; x++) {
        const size_t px = size_t{tile % kTilesAcross} * kTile + x;
        const size_t py = size_t{tile / kTilesAcross} * kTile + y;
        const int along = int(std::clamp(x, kEdge, kEdge + kRun) - kEdge);
        const int down = int(std::clamp(y, kEdge, kEdge + kRun) - kEdge);
        for (size_t a = 0; a < 3; a++) {
          const int from = colours[a];
          const int c =
              from + (along * (colours[3 + a] - from) + down * (colours[6 + a] - from)) / int(kRun);
          made.picture.rgba[(py * wide + px) * 4 + a] = uint8_t(std::clamp(c, 0, 255));
        }
      }
  for (size_t v = 0; v + 2 < made.mesh.corner.size(); v += 3) {
    std::array<uint8_t, 9> colours{};
    for (size_t c = 0; c < 3; c++) std::copy_n(rgb(made.mesh.corner[v + c]), 3, &colours[c * 3]);
    const uint32_t tile = tiles.at(colours);
    for (uint32_t c = 0; c < 3; c++) {
      const uint32_t x = tile % kTilesAcross * kTile + kEdge + (c == 1 ? kRun : 0);
      const uint32_t y = tile / kTilesAcross * kTile + kEdge + (c == 2 ? kRun : 0);
      made.mesh.uv.push_back((float(x) + 0.5f) / float(wide));
      made.mesh.uv.push_back((float(y) + 0.5f) / float(high));
    }
  }
  return made;
}
const Inside& inside() {
  static const Inside made = make_inside();
  return made;
}

}  // namespace

const InsideMesh& inside_mesh() { return inside().mesh; }
const ge::assets::Image& inside_picture() { return inside().picture; }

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
  gf::pose(turned, worn.patch.inside, frame, normals, worn.hung, worn.hung_normals);
  // A face whose mouth does not open is short of the mouth's corners, which come first.
  const std::vector<uint32_t>& corners = inside_mesh().corner;
  const auto own = uint32_t(worn.patch.inside.size()), all = inside().corners;
  const uint32_t missing = own < all ? all - own : 0;
  worn.inside_at.resize(corners.size() * 3), worn.inside_normals.resize(corners.size() * 3);
  for (size_t v = 0; v < corners.size(); v++) {
    const uint32_t c = corners[v] < missing ? 0 : corners[v] - missing;
    const bool has = c < own;
    std::copy_n(has ? &worn.hung[size_t{c} * 3] : worn.at.data(), 3, &worn.inside_at[v * 3]);
    std::copy_n(has ? &worn.hung_normals[size_t{c} * 3] : worn.normals.data(), 3,
                &worn.inside_normals[v * 3]);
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
