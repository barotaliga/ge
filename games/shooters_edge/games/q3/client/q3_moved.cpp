// See q3_moved.hpp.
//
// ge:summary Cuts a Quake III head by surface, bends the three joined parts, wears the face
// ge:keywords q3 q3-moved head cut surface limbs bend place film face
// ge:skill shooter movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#include "shooters_edge/games/q3/client/q3_moved.hpp"

#include <algorithm>
#include <utility>

#include "bsp/map.hpp"
#include "shooters_edge/games/q3/client/q3_fallen.hpp"
#include "shooters_edge/games/q3/client/q3_front_faces.hpp"

namespace shooters_edge::client {

namespace ca = ge::classic::app;
namespace cc = ge::classic::content;
namespace mo = ge::morph;
using ge::core::Vec3;

namespace {

// The file's axes: ahead, to its left, up.
constexpr ge::face::Stance kHead{{0, 1, 0}, {0, 0, 1}, {1, 0, 0}};
constexpr std::string_view kInside = "*inside";

// A point (or, with no `origin`, a direction) of a part in a body's frame, and back.
Vec3 to_body(const mo::TagPose& place, const float* p, bool point) {
  ge::shooter::Vec3f w{0, 0, 0};
  float* out[3] = {&w.x, &w.y, &w.z};
  for (size_t k = 0; k < 3; k++) {
    *out[k] = point ? place.origin[k] : 0;
    for (size_t a = 0; a < 3; a++) *out[k] += p[a] * place.axis[a][k];
  }
  const Vec3 b = mirrored(q3_to_world(w));
  return point ? b : Vec3{b.x / ge::bsp::kUnitM, b.y / ge::bsp::kUnitM, b.z / ge::bsp::kUnitM};
}
void to_part(const mo::TagPose& place, const Vec3& b, bool point, float* p) {
  const double unit = point ? 1 : ge::bsp::kUnitM;
  const ge::shooter::Vec3f w = q3_to_map(mirrored({b.x * unit, b.y * unit, b.z * unit}));
  const float from[3] = {w.x, w.y, w.z};
  for (size_t a = 0; a < 3; a++) {
    p[a] = 0;
    for (size_t k = 0; k < 3; k++)
      p[a] += (from[k] - (point ? place.origin[k] : 0)) * place.axis[a][k];
  }
}

void follow(const HandWay& hand, mo::TagPose& place) {
  constexpr float kHere[3] = {0, 0, 0};
  const Vec3 at = hand.at(to_body(place, kHere, true));
  mo::TagPose moved;
  const mo::TagPose world;  // the map's own axes
  to_part(world, at, true, moved.origin.data());
  for (size_t a = 0; a < 3; a++)
    to_part(world, hand.way(to_body(world, place.axis[a].data(), false)), false,
            moved.axis[a].data());
  place = moved;
}

}  // namespace

std::unique_ptr<Q3HeadCut> Q3Moved::read(const ThingsRead& r, const cc::Q3FigureFiles& files,
                                         const ca::Q3FigureLook& look, std::string_view name) {
  const FrontFace* const mark = q3_front_face(name);
  if (mark == nullptr || files.head.levels.empty() || look.head.rows.empty()) return nullptr;
  const mo::Model& head = files.head.levels[0];
  if (size_t(mark->frame) >= head.frames.size()) return nullptr;
  auto cut = std::make_unique<Q3HeadCut>();
  cut->face = cut_face(*mark, {head.frames[size_t(mark->frame)].positions, head.st, head.indices},
                       kHead, 1);
  if (cut->face == nullptr) return nullptr;

  const ge::face::Patch& fine = cut->face->rest;
  mo::Model& out = cut->model.levels.emplace_back();
  constexpr uint32_t kNew = ~0u;
  for (const mo::Surface& from : head.surfaces) {
    mo::Surface& s = out.surfaces.emplace_back(from);
    s.first_vertex = uint32_t(cut->corner.size()), s.first_index = uint32_t(out.indices.size());
    std::vector<uint32_t> here(fine.at.size(), kNew);
    for (size_t t = 0; t * 3 < fine.indices.size(); t++) {
      const uint32_t was = fine.triangle[t] * 3;
      if (was < from.first_index || was >= from.first_index + from.index_count) continue;
      for (size_t c = 0; c < 3; c++) {
        const uint32_t corner = fine.indices[t * 3 + c];
        if (here[corner] == kNew) {
          here[corner] = uint32_t(cut->corner.size());
          cut->corner.push_back(corner);
          out.st.insert(out.st.end(),
                        {fine.uv[size_t{corner} * 2], fine.uv[size_t{corner} * 2 + 1]});
        }
        out.indices.push_back(here[corner]);
      }
    }
    s.vertex_count = uint32_t(cut->corner.size()) - s.first_vertex;
    s.index_count = uint32_t(out.indices.size()) - s.first_index;
  }
  const InsideMesh& hung = inside_mesh();
  mo::Surface& inside = out.surfaces.emplace_back();
  inside.name = kInside;
  inside.first_vertex = uint32_t(cut->corner.size());
  inside.vertex_count = uint32_t(hung.uv.size() / 2);
  inside.first_index = uint32_t(out.indices.size());
  inside.index_count = uint32_t(hung.tris.size());
  out.st.insert(out.st.end(), hung.uv.begin(), hung.uv.end());
  for (const uint32_t i : hung.tris) out.indices.push_back(inside.first_vertex + i);
  // What a fog asks: the ball its frame gives it.
  mo::Frame& ball = out.frames.emplace_back();
  ball.middle = head.frames[0].middle, ball.radius = head.frames[0].radius;

  const ge::bsp::app::PictureSource pictures = [&r](std::string_view asked,
                                                    ge::assets::Image* picture) {
    if (!asked.starts_with(kInside)) return (*r.pictures)(asked, picture);
    *picture = inside_picture();
    return true;
  };
  cut->look.rows = {look.head.rows[0]};
  cut->look.rows[0].push_back(
      ge::bsp::app::add_entity_material(*r.scene, *r.book, pictures, kInside));
  return cut;
}

ca::Q3PartsMoved Q3Moved::wear(const Figure& figure, const MovedBody& moved, mo::TagPose& gun) {
  ca::Q3PartsMoved parts;
  const cc::Q3FigureFiles& files = *figure.files;
  if (files.legs.levels.empty() || files.torso.levels.empty() || files.head.levels.empty())
    return parts;
  Worn& worn = worn_[figure.entity];
  const ge::classic::Q3FigurePose& pose = *figure.pose;
  const ge::classic::Q3FigurePlaces at = ge::classic::q3_place_figure(
      pose, files.legs.levels[0], files.torso.levels[0], figure.origin);
  const mo::Model* const mesh[3] = {&files.legs.levels[0], &files.torso.levels[0],
                                    &files.head.levels[0]};
  const mo::TagPose* const place[3] = {&at.legs, &at.torso, &at.head};
  const int before[3] = {pose.legs_before, pose.torso_before, 0};
  const int frame[3] = {pose.legs_frame, pose.torso_frame, 0};
  const float back[3] = {pose.legs_back, pose.torso_back, 0};
  for (size_t p = 0; p < 3; p++) {
    const int frames = int(mesh[p]->frames.size());
    const bool good = before[p] >= 0 && before[p] < frames && frame[p] >= 0 && frame[p] < frames;
    mo::blend_frames(*mesh[p], good ? before[p] : 0, good ? frame[p] : 0, back[p], &blended_);
    worn.at[p] = blended_.positions, worn.directions[p] = blended_.directions;
  }

  bool bent = false;
  if (figure.body != nullptr && (moved.arms_hang || !moved.limbs.empty())) {
    std::vector<Vec3> points, ways;
    for (size_t p = 0; p < 3; p++)
      for (size_t v = 0; v + 2 < worn.at[p].size(); v += 3) {
        points.push_back(to_body(*place[p], &worn.at[p][v], true));
        ways.push_back(to_body(*place[p], &worn.directions[p][v], false));
      }
    HandWay hand;
    std::vector<ge::ragdoll::Bent> limbs = moved.limbs;
    if (moved.arms_hang) limbs = with_arms_hung(*figure.body, limbs, points);
    bent = bend_limbs(*figure.body, limbs, points, ways, -1, &hand);
    size_t n = 0;
    for (size_t p = 0; bent && p < 3; p++)
      for (size_t v = 0; v + 2 < worn.at[p].size(); v += 3, n++) {
        to_part(*place[p], points[n], true, &worn.at[p][v]);
        to_part(*place[p], ways[n], false, &worn.directions[p][v]);
      }
    if (bent) follow(hand, gun);
  }
  for (size_t p = 0; bent && p < 3; p++)
    parts.at[p] = worn.at[p].data(), parts.directions[p] = worn.directions[p].data();

  if (figure.head == nullptr || ge::face::still(moved.face)) return parts;
  wear_face(worn.face, *figure.head->face, moved.face, worn.at[2], worn.directions[2]);
  const auto gather = [&](const std::vector<float>& skin, const std::vector<float>& hung,
                          std::vector<float>& out) {
    out.clear();
    for (const uint32_t c : figure.head->corner)
      out.insert(out.end(), &skin[size_t{c} * 3], &skin[size_t{c} * 3] + 3);
    out.insert(out.end(), hung.begin(), hung.end());
  };
  gather(worn.face.at, worn.face.inside_at, worn.head_at);
  gather(worn.face.normals, worn.face.inside_normals, worn.head_directions);
  parts.at[2] = worn.head_at.data(), parts.directions[2] = worn.head_directions.data();
  parts.head = &figure.head->model, parts.head_look = &figure.head->look;
  return parts;
}

}  // namespace shooters_edge::client
