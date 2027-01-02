// games/shooters_edge/games/rtcw/client/gpu_rtcw_moved.hpp: a mouth opened by the head's own
// frames, a smile on the finer head, a limb bent with the gun in its hand, on the engine's made-up
// head and man.
//
// ge:summary Tests Wolfenstein's figures with a film's expression and bent limbs on their meshes
// ge:keywords test rtcw rtcw-moved open_mouth wear front-face face-marks smile elbow weapon film
// ge:skill testing
#include "shooters_edge/games/rtcw/client/gpu_rtcw_moved.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "face/marks.hpp"
#include "face/sample.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_front_faces.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gf = ge::face;
using ge::core::Vec3;

namespace {

constexpr std::string_view kHead = "models/players/infantryss/head.mdc";

gf::FrontMarks marks_of(std::string_view line) {
  std::vector<gf::FrontMarks> read;
  std::string error;
  const bool ok = gf::read_marks(line, read, error) && read.size() == 1;
  CHECK_MSG(ok, error);
  return ok ? read[0] : gf::FrontMarks{};
}

// The made-up head as a model of the game's (x ahead, y to his left, z up), stretched so that its
// eyes and mouth are where a soldier's are; `frames` of it, and a soldier's closed eyes besides.
gc::RtcwFigure figure_of(size_t frames) {
  const gf::SampleHead head = gf::make_sample_head();
  const gf::FrontMarks is = marks_of(gf::sample_marks());
  const gf::FrontMarks to = marks_of(cl::rtcw_front_face(kHead)->marks);
  const double across = (to.eye[0][0] - to.eye[1][0]) / (is.eye[0][0] - is.eye[1][0]);
  const double up = (to.eye[0][1] - to.mouth[0][1]) / (is.eye[0][1] - is.mouth[0][1]);
  gc::RtcwFigure f;
  f.files.head_mesh = kHead;
  ge::morph::Model& m = f.head.model.levels.emplace_back();
  m.st = head.uv, m.indices = head.indices;
  ge::morph::Frame stands;
  for (size_t v = 0; v < head.positions.size(); v += 3) {
    stands.positions.push_back(static_cast<float>(head.positions[v + 2] * across));
    stands.positions.push_back(
        static_cast<float>(to.eye[0][0] + (head.positions[v] - is.eye[0][0]) * across));
    stands.positions.push_back(
        static_cast<float>(to.eye[0][1] + (head.positions[v + 1] - is.eye[0][1]) * up));
  }
  const auto vertices = static_cast<uint32_t>(head.uv.size() / 2);
  m.surfaces.push_back({.name = "h_head",
                        .materials = {},
                        .vertex_count = vertices,
                        .index_count = static_cast<uint32_t>(m.indices.size())});
  m.surfaces.push_back({.name = "h_blink",
                        .materials = {},
                        .first_vertex = vertices,
                        .vertex_count = 3,
                        .first_index = static_cast<uint32_t>(m.indices.size()),
                        .index_count = 3});
  for (uint32_t i = 0; i < 3; ++i) m.indices.push_back(vertices + i);
  m.st.insert(m.st.end(), 6, 0.0f);
  stands.positions.insert(stands.positions.end(), 9, 0.0f);
  m.frames.assign(frames, stands);
  return f;
}

// The head as it is posed, its eyes open.
gc::RtcwPosedFigure posed_of(const gc::RtcwFigure& f) {
  const ge::morph::Model& m = f.head.model.levels[0];
  const size_t count = m.surfaces[0].vertex_count;
  gc::RtcwPosedFigure out;
  gc::RtcwMesh& mesh = out.meshes.emplace_back();
  mesh.part = "head", mesh.surface = "h_head";
  mesh.positions.assign(m.frames[0].positions.begin(),
                        m.frames[0].positions.begin() + static_cast<ptrdiff_t>(count * 3));
  for (size_t v = 0; v < count; ++v) mesh.normals.insert(mesh.normals.end(), {1, 0, 0});
  mesh.st.assign(m.st.begin(), m.st.begin() + static_cast<ptrdiff_t>(count * 2));
  mesh.indices.assign(m.indices.begin(), m.indices.begin() + m.surfaces[0].index_count);
  return out;
}

}  // namespace

TEST(a_mouth_opens_by_the_heads_own_frames) {
  const gc::RtcwFigure talks = figure_of(16), plain = figure_of(1);
  cl::MovedBody says;
  says.face.open = 0.5;
  gc::RtcwFigurePose pose;
  pose.blink = true;
  cl::open_mouth(talks, says, pose);
  CHECK(pose.head_frames.from == 3 && pose.head_frames.to == 4);
  CHECK_BITS(pose.head_frames.part, 0.5f);
  CHECK(!pose.blink);
  says.face.open = 1;
  cl::open_mouth(talks, says, pose);
  CHECK(pose.head_frames.from == 6 && pose.head_frames.to == 7);
  CHECK_BITS(pose.head_frames.part, 1.0f);
  // No frames to speak in, or nothing said.
  gc::RtcwFigurePose other;
  other.blink = true;
  cl::open_mouth(plain, {}, other);
  CHECK(other.blink && other.head_frames.to == 0);
  cl::open_mouth(plain, says, other);
  CHECK(!other.blink && other.head_frames.to == 0);
}

TEST(a_smile_lifts_the_corners_of_a_finer_mouth) {
  const gc::RtcwFigure f = figure_of(16);
  const gc::RtcwPosedFigure stands = posed_of(f);
  cl::RtcwMoved moved;
  moved.begin({{.away = 1, .entity = 1}});
  cl::MovedBody says;
  says.face.open = 0.5;  // its frames' work alone
  gc::RtcwPosedFigure posed = stands;
  moved.wear({.entity = 1, .look = &f}, says, posed);
  CHECK(posed.meshes[0].positions == stands.meshes[0].positions);

  cl::MovedBody smiles;
  smiles.face.corner[0] = smiles.face.corner[1] = 1;
  moved.wear({.entity = 1, .look = &f}, smiles, posed);
  const gc::RtcwMesh &was = stands.meshes[0], &is = posed.meshes[0];
  CHECK(is.indices.size() > was.indices.size());
  CHECK(is.positions.size() == is.normals.size() && is.st.size() * 3 == is.positions.size() * 2);
  CHECK(is.positions.size() / 3 < cl::RtcwMoved::kVertices);
  CHECK(is.indices.size() < cl::RtcwMoved::kIndices);
  CHECK(std::ranges::all_of(is.indices, [&](uint32_t i) { return i < is.positions.size() / 3; }));
  // The balls of his eyes hang beside the skin, out of sight behind it until they open wide.
  CHECK(posed.meshes.size() == stands.meshes.size() + 1);
  const gc::RtcwMesh eyes = posed.meshes.back();
  CHECK(eyes.part == "head" && eyes.material == cl::kRtcwInside);
  CHECK(eyes.st.size() * 3 == eyes.positions.size() * 2 && !eyes.indices.empty());
  cl::MovedBody scared;
  scared.face.lid[0] = scared.face.lid[1] = -1;
  posed = stands;
  moved.wear({.entity = 1, .look = &f}, scared, posed);
  CHECK(posed.meshes.back().positions != eyes.positions);
  // Past the most finer heads of a picture, those farthest off keep their own.
  std::vector<cl::RtcwMoved::Near> all;
  all.reserve(9);
  for (int32_t i = 0; i < 9; ++i) all.push_back({.away = static_cast<float>(9 - i), .entity = i});
  moved.begin(all);
  const auto finer = [&](int32_t entity) {
    posed = stands;
    moved.wear({.entity = entity, .look = &f}, smiles, posed);
    return posed.meshes[0].indices.size() > was.indices.size();
  };
  CHECK(!finer(0) && !finer(2) && finer(3) && finer(8));
}

TEST(the_gun_goes_with_the_hand_that_holds_it) {
  constexpr double kUnit = ge::bsp::kUnitM;
  const ge::test::Man& man = ge::test::man();
  const cl::MovedBody bends{
      .face = {}, .limbs = {{.part = ge::ragdoll::PartKind::forearm, .side = -1, .flex = 1}}};
  std::vector<Vec3> at(man.mesh.at.begin(), man.mesh.at.begin() + man.mesh.verts), normals;
  const auto add = [](const Vec3& b, gc::RtcwMesh& to) {
    for (const double p : {b.x, -b.z, b.y}) to.positions.push_back(static_cast<float>(p / kUnit));
    to.normals.insert(to.normals.end(), {1, 0, 0});
  };
  gc::RtcwPosedFigure posed;
  posed.meshes.resize(2);
  posed.meshes[0].part = "body", posed.meshes[1].part = "weapon";
  for (const Vec3& p : at) add(p, posed.meshes[0]);
  cl::HandWay hand;
  CHECK(cl::bend_limbs(*man.makeup, bends.limbs, at, normals, -1, &hand));
  add(hand.from, posed.meshes[1]);
  posed.has_muzzle = true;
  std::copy_n(posed.meshes[1].positions.begin(), 3, posed.muzzle);

  const gc::RtcwFigure nobody;
  cl::RtcwMoved moved;
  moved.wear({.entity = 1, .look = &nobody, .bones = man.makeup.get()}, bends, posed);
  const auto away = [](const float* p, const Vec3& b) {
    return std::max({std::fabs(p[0] * kUnit - b.x), std::fabs(-p[1] * kUnit - b.z),
                     std::fabs(p[2] * kUnit - b.y)});
  };
  CHECK(away(posed.meshes[1].positions.data(), hand.from) > 0.5);
  CHECK(away(posed.meshes[1].positions.data(), hand.to) < 1e-3);
  CHECK(away(posed.muzzle, hand.to) < 1e-3);
  double most = 0;
  for (size_t v = 0; v < at.size(); ++v)
    most = std::max(most, away(&posed.meshes[0].positions[v * 3], at[v]));
  CHECK(most < 1e-3);
}

TEST(a_row_of_teeth_moves_as_one) {
  gc::RtcwFigure f = figure_of(16);
  ge::morph::Model& m = f.head.model.levels[0];
  const gf::FrontMarks marks = marks_of(cl::rtcw_front_face(kHead)->marks);
  const auto first = static_cast<uint32_t>(m.st.size() / 2);
  m.surfaces.push_back({.name = "h_teeth",
                        .materials = {},
                        .first_vertex = first,
                        .vertex_count = 3,
                        .first_index = static_cast<uint32_t>(m.indices.size()),
                        .index_count = 3});
  std::vector<float> row;
  for (uint32_t i = 0; i < 3; ++i) {
    m.indices.push_back(first + i);
    m.st.insert(m.st.end(), 2, 0.0f);
    const double along = marks.mouth[0][0] + (marks.mouth[1][0] - marks.mouth[0][0]) * 0.5 * i;
    row.insert(row.end(), {0, static_cast<float>(along), static_cast<float>(marks.mouth[0][1])});
  }
  for (ge::morph::Frame& frame : m.frames)
    frame.positions.insert(frame.positions.end(), row.begin(), row.end());
  gc::RtcwPosedFigure posed = posed_of(f);
  gc::RtcwMesh& teeth = posed.meshes.emplace_back();
  teeth.part = "head", teeth.surface = "h_teeth";
  teeth.positions = row, teeth.normals = {1, 0, 0, 1, 0, 0, 1, 0, 0};
  cl::RtcwMoved moved;
  moved.begin({{.away = 1, .entity = 1}});
  cl::MovedBody grins;
  grins.face.corner[0] = 1, grins.face.corner[1] = -1, grins.face.open = 1;
  moved.wear({.entity = 1, .look = &f}, grins, posed);
  CHECK(posed.meshes.size() == 3);
  const std::vector<float>& is = posed.meshes[1].positions;
  double went = 0, apart = 0;
  for (size_t v = 0; v < 3; ++v)
    for (size_t a = 0; a < 3; ++a) {
      const double by = double{is[v * 3 + a]} - double{row[v * 3 + a]};
      went = std::max(went, std::fabs(by));
      apart = std::max(apart, std::fabs(by - (double{is[a]} - double{row[a]})));
    }
  CHECK_MSG(went > 1e-3 && apart < 1e-5, std::to_string(went) + " " + std::to_string(apart));
}

TEST(every_marked_head_reads) {
  for (const char* const name :
       {"bj2/head",        "blackguard/head",  "deathshead1/head", "director/head",
        "doc/head2",       "drz/head",         "drz/head2",        "drz/head3",
        "eliteguard/head", "eliteguard/head2", "eliteguard/head3", "eliteguard/head4",
        "eva/head",        "hans/head",        "helga/head",       "higgs/head",
        "himmler/head",    "infantryss/head",  "inge/head",        "inge/head2",
        "jack/head",       "mechanic/head",    "multi/head",       "multi_axis/head",
        "murphy/head",     "officerss/head",   "partisan/head",    "priestess/head",
        "trench/head",     "zemph/head"}) {
    const cl::FrontFace* const face =
        cl::rtcw_front_face("models/players/" + std::string(name) + ".mdc");
    CHECK_MSG(face != nullptr, name);
    if (face == nullptr) continue;
    const gf::FrontMarks m = marks_of(face->marks);
    CHECK_MSG(m.eye[0][0] > m.eye[1][0] && m.mouth[0][0] > m.mouth[1][0], name);
    CHECK_MSG(m.eye[0][1] > m.mouth[0][1] && m.mouth[0][1] > m.chin[1], name);
    CHECK_MSG(!m.rest.opens, name);
  }
  CHECK(cl::rtcw_has_front_face("infantryss") && !cl::rtcw_has_front_face("zombie"));
  CHECK(cl::rtcw_front_face("models/players/multi/head.md3") != nullptr);
  CHECK(cl::rtcw_front_face("models/players/zombie/head.mdc") == nullptr);
}
