// See gpu_rtcw_moved.hpp.
//
// ge:summary Opens a head's mouth by its frames, cuts it fine, bends face and limbs, moves the gun
// ge:keywords rtcw rtcw-moved moved-face open_mouth wear head-frames finer-head hand limbs film
// ge:skill shooter movie
// ge:test tests/rtcw_moved_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_moved.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <utility>

#include "bsp/map.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_front_faces.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_getting_up.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
using ge::core::Vec3;

namespace {

constexpr int kTalks = 8;  // a head's first frames: its lips together, then wider apart
constexpr std::string_view kLids = "h_blink";  // closed eyes laid over its own
constexpr std::string_view kTeeth = "h_teeth", kPocket = "h_mouthin";  // inside the mouth

bool inside(std::string_view surface) {
  return surface.starts_with(kTeeth) || surface.starts_with(kPocket);
}

// Where a corner of the cut skin lies on a frame of it, unmoved.
std::array<double, 3> lies_at(const ge::face::Landing& corner, std::span<const float> frame) {
  std::array<double, 3> p{};
  for (size_t i = 0; i < 3; ++i)
    for (size_t a = 0; a < 3; ++a)
      p[a] += double{corner.share[i]} * double{frame[size_t{corner.of[i]} * 3 + a]};
  return p;
}

// A figure's own space in the bones' (client/figures/fallen_makeup.hpp), and back; `unit` 1 for a
// direction.
Vec3 to_body(const float* p, double unit) {
  return mirrored({double(p[0]) * unit, double(p[2]) * unit, double(p[1]) * unit});
}
void from_body(const Vec3& b, double unit, float* p) {
  const Vec3 w = mirrored(b);
  p[0] = float(w.x / unit), p[1] = float(w.z / unit), p[2] = float(w.y / unit);
}

bool talks(const gc::RtcwFigure& figure) {
  const auto& levels = figure.head.model.levels;
  return !levels.empty() && levels[0].frames.size() >= size_t(kTalks);
}

// Every mesh but what is in the hand, as one body.
bool bend(const Makeup& bones, const MovedBody& moved, gc::RtcwPosedFigure& posed) {
  constexpr double kUnit = ge::bsp::kUnitM;
  std::vector<Vec3> points, ways;
  for (const gc::RtcwMesh& m : posed.meshes) {
    if (rtcw_part_held(m.part)) continue;
    for (size_t v = 0; v + 2 < m.positions.size(); v += 3) {
      points.push_back(to_body(&m.positions[v], kUnit));
      ways.push_back(to_body(&m.normals[v], 1));
    }
  }
  HandWay hand;
  const std::vector<ge::ragdoll::Bent> limbs =
      moved.arms_hang ? with_arms_hung(bones, moved.limbs, points) : moved.limbs;
  if (!bend_limbs(bones, limbs, points, ways, -1, &hand)) return false;
  size_t n = 0;
  for (gc::RtcwMesh& m : posed.meshes) {
    const bool held = rtcw_part_held(m.part);
    for (size_t v = 0; v + 2 < m.positions.size(); v += 3) {
      const Vec3 at = held ? hand.at(to_body(&m.positions[v], kUnit)) : points[n];
      const Vec3 way = held ? hand.way(to_body(&m.normals[v], 1)) : ways[n];
      from_body(at, kUnit, &m.positions[v]), from_body(way, 1, &m.normals[v]);
      n += held ? 0 : 1;
    }
  }
  if (posed.has_muzzle) from_body(hand.at(to_body(posed.muzzle, kUnit)), kUnit, posed.muzzle);
  return true;
}

}  // namespace

void open_mouth(const gc::RtcwFigure& figure, const MovedBody& moved, gc::RtcwFigurePose& pose) {
  if (ge::face::still(moved.face)) return;
  pose.blink = false;
  if (!talks(figure)) return;
  const double at = std::clamp(moved.face.open, 0.0, 1.0) * (kTalks - 1);
  const int from = std::min(static_cast<int>(at), kTalks - 2);
  pose.head_frames = {from, from + 1, static_cast<float>(at - from)};
}

// The teeth and the dark behind them are surfaces of their own: cut with the skin, the places the
// skin slides over would be theirs too. Each vertex goes where the skin nearest it goes. The teeth
// go by the lower lip, which stays when the upper one is drawn up off them.
void RtcwMoved::tie_inside(const ge::face::Face& face, std::span<const float> skin,
                           std::span<const float> at, Head::Surface& to) {
  const bool teeth = to.name.starts_with(kTeeth);
  std::vector<std::array<double, 3>> corners;
  corners.reserve(face.rest.at.size());
  for (const ge::face::Landing& corner : face.rest.at) corners.push_back(lies_at(corner, skin));
  const double line = (face.marks.mouth[0].z + face.marks.mouth[1].z) / 2;
  for (size_t v = 0; v + 2 < at.size(); v += 3) {
    std::array<std::pair<double, uint32_t>, kNear> best;
    best.fill({1e18, 0});
    for (size_t c = 0; c < corners.size(); ++c) {
      if (teeth && corners[c][2] > line) continue;
      double away = 0;
      for (size_t a = 0; a < 3; ++a) {
        const double d = corners[c][a] - double{at[v + a]};
        away += d * d * (a == 0 ? 0.25 : 1);  // as seen from in front, mostly
      }
      if (away >= best.back().first) continue;
      best.back() = {away, static_cast<uint32_t>(c)};
      std::sort(best.begin(), best.end());
    }
    for (const auto& [away, corner] : best) to.corners.push_back(corner);
  }
}

const RtcwMoved::Head& RtcwMoved::head_of(const gc::RtcwFigure& look) {
  const auto [it, fresh] = heads_.try_emplace(look.files.head_mesh);
  Head& out = it->second;
  const FrontFace* const mark = rtcw_front_face(look.files.head_mesh);
  if (!fresh || mark == nullptr || look.head.model.levels.empty()) return out;
  const ge::morph::Model& model = look.head.model.levels[0];
  if (size_t(mark->frame) >= model.frames.size()) return out;
  const std::vector<float>& rest = model.frames[size_t(mark->frame)].positions;

  // As it is posed: one surface after the other, the closed eyes left out.
  std::vector<float> at, st;
  std::vector<uint32_t> indices, surface_of;
  for (const ge::morph::Surface& s : model.surfaces) {
    if (s.name == kLids) continue;
    out.surfaces.emplace_back().name = s.name;
    if (inside(s.name)) continue;
    const auto first = uint32_t(at.size() / 3);
    const size_t from = s.first_vertex, count = s.vertex_count;
    at.insert(at.end(), rest.begin() + ptrdiff_t(from * 3),
              rest.begin() + ptrdiff_t((from + count) * 3));
    st.insert(st.end(), model.st.begin() + ptrdiff_t(from * 2),
              model.st.begin() + ptrdiff_t((from + count) * 2));
    for (uint32_t i = 0; i < s.index_count; ++i)
      indices.push_back(model.indices[s.first_index + i] - s.first_vertex + first);
    surface_of.insert(surface_of.end(), s.index_count / 3, uint32_t(out.surfaces.size() - 1));
  }
  constexpr ge::face::Stance kStance{.left = {0, 1, 0}, .up = {0, 0, 1}, .out = {1, 0, 0}};
  out.face = cut_face(*mark, {at, st, indices}, kStance, 1);
  if (out.face == nullptr) return out;
  const ge::face::Patch& fine = out.face->rest;
  size_t n = 0;
  for (const ge::morph::Surface& s : model.surfaces) {
    if (s.name == kLids) continue;
    if (inside(s.name))
      tie_inside(*out.face, at,
                 std::span(rest).subspan(size_t{s.first_vertex} * 3, size_t{s.vertex_count} * 3),
                 out.surfaces[n]);
    ++n;
  }
  constexpr uint32_t kNew = ~0u;
  std::vector<std::vector<uint32_t>> placed(out.surfaces.size(),
                                            std::vector<uint32_t>(fine.at.size(), kNew));
  for (size_t i = 0; i < fine.indices.size(); ++i) {
    const uint32_t row = surface_of[fine.triangle[i / 3]], corner = fine.indices[i];
    Head::Surface& s = out.surfaces[row];
    uint32_t& place = placed[row][corner];
    if (place == kNew) {
      place = uint32_t(s.corners.size());
      s.corners.push_back(corner);
      s.st.insert(s.st.end(), {fine.uv[size_t{corner} * 2], fine.uv[size_t{corner} * 2 + 1]});
    }
    s.indices.push_back(place);
  }
  size_t vertices = inside_mesh().corner.size(), corners = inside_mesh().tris.size();
  for (const Head::Surface& s : out.surfaces)
    vertices += s.corners.size(), corners += s.indices.size();
  if (vertices > kVertices || corners > kIndices) out.face = nullptr;  // no room is kept for it
  return out;
}

void RtcwMoved::carry_inside(const Head::Surface& s, const ge::face::Face& face,
                             const WornFace& worn, gc::RtcwMesh& mesh) const {
  if (s.corners.size() * 3 != mesh.positions.size() * kNear) return;
  const size_t vertices = mesh.positions.size() / 3;
  std::vector<std::array<double, 3>> by(vertices, {0, 0, 0});
  for (size_t v = 0; v < vertices; ++v)
    for (size_t k = 0; k < kNear; ++k) {
      const size_t c = s.corners[v * kNear + k];
      const std::array<double, 3> was = lies_at(face.rest.at[c], at_);
      for (size_t a = 0; a < 3; ++a) by[v][a] += (double{worn.at[c * 3 + a]} - was[a]) / kNear;
    }
  // A row of teeth is stiff: all of it goes as far as it does on the whole.
  if (s.name.starts_with(kTeeth)) {
    std::array<double, 3> all{};
    for (const std::array<double, 3>& b : by)
      for (size_t a = 0; a < 3; ++a) all[a] += b[a] / double(vertices);
    std::ranges::fill(by, all);
  }
  for (size_t v = 0; v < vertices; ++v)
    for (size_t a = 0; a < 3; ++a) mesh.positions[v * 3 + a] += float(by[v][a]);
}

void RtcwMoved::wear_head(int32_t entity, const Head& head, const ge::face::Expression& on,
                          gc::RtcwPosedFigure& posed) {
  std::vector<gc::RtcwMesh*> meshes;
  at_.clear(), normals_.clear();
  for (gc::RtcwMesh& m : posed.meshes) {
    if (m.part != "head") continue;
    meshes.push_back(&m);
    if (meshes.size() > head.surfaces.size()) return;
    if (inside(head.surfaces[meshes.size() - 1].name)) continue;
    at_.insert(at_.end(), m.positions.begin(), m.positions.end());
    normals_.insert(normals_.end(), m.normals.begin(), m.normals.end());
  }
  if (meshes.size() != head.surfaces.size() || at_.size() != size_t{head.face->vertices} * 3)
    return;
  WornFace& worn = worn_[entity];
  wear_face(worn, *head.face, on, at_, normals_);
  const auto gather = [](const std::vector<uint32_t>& corners, const std::vector<float>& all,
                         std::vector<float>& out) {
    out.clear();
    for (const uint32_t c : corners)
      out.insert(out.end(), &all[size_t{c} * 3], &all[size_t{c} * 3] + 3);
  };
  for (size_t i = 0; i < meshes.size(); ++i) {
    const Head::Surface& s = head.surfaces[i];
    if (inside(s.name)) {
      carry_inside(s, *head.face, worn, *meshes[i]);
      continue;
    }
    gather(s.corners, worn.at, meshes[i]->positions);
    gather(s.corners, worn.normals, meshes[i]->normals);
    meshes[i]->st = s.st, meshes[i]->indices = s.indices;
  }
  // The balls of an eye opened wide, a shut one's lashes: in the head's own place and light.
  const InsideMesh& hung = inside_mesh();
  gc::RtcwMesh eyes;
  eyes.part = "head", eyes.surface = eyes.material = kRtcwInside;
  eyes.positions = worn.inside_at, eyes.normals = worn.inside_normals;
  eyes.st = hung.uv, eyes.indices = hung.tris;
  posed.meshes.push_back(std::move(eyes));
}

void RtcwMoved::begin(std::vector<Near> faces) {
  faces_ = std::move(faces);
  std::ranges::sort(faces_, {}, &Near::away);
  if (faces_.size() > kFaces) faces_.resize(kFaces);
}

void RtcwMoved::wear(const Figure& figure, const MovedBody& moved, gc::RtcwPosedFigure& posed) {
  if (figure.bones != nullptr && moves_body(moved)) bend(*figure.bones, moved, posed);
  if (std::ranges::find(faces_, figure.entity, &Near::entity) == faces_.end()) return;
  ge::face::Expression on = moved.face;
  if (talks(*figure.look)) on.open = 0;  // `open_mouth` did that
  if (ge::face::still(on)) return;
  const Head& head = head_of(*figure.look);
  if (head.face == nullptr) return;
  wear_head(figure.entity, head, on, posed);
}

}  // namespace shooters_edge::client
