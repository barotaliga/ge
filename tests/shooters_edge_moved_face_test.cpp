// games/shooters_edge/client/figures/moved_face.hpp, on the engine's made-up head and man: a face a
// film leaves alone is the model to the last point; a smile moves it the mouth's inside is there
// only while the lips are open and the eye balls while the eyes are wide or wink, in the engine's
// own colours; a bent arm takes what its hand holds along and leaves the
// other. And each game's marks by file: every line reads, and stands for a file the game asks for.
//
// ge:summary Test: a film's expression worn on a figure, its bent arm, and each game's face marks
// ge:keywords test moved-face wear_face bend_limbs hand_way front-face face-marks smile
// ge:keywords elbow teeth eye-balls wink
// ge:skill shooter testing movie
#include "shooters_edge/client/figures/moved_face.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "face/sample.hpp"
#include "ragdoll/marks.hpp"
#include "shooters_edge/games/q1/client/q1_front_faces.hpp"
#include "shooters_edge/games/q2/client/q2_front_faces.hpp"
#include "shooters_edge/games/q3/client/q3_corpse_marks.hpp"
#include "shooters_edge/games/q3/client/q3_front_faces.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace cl = shooters_edge::client;
namespace gf = ge::face;
namespace rd = ge::ragdoll;
using ge::core::Vec3;

namespace {

// The made-up head, half as big as its marks' line says.
struct Head {
  gf::SampleHead mesh = gf::make_sample_head();
  std::string line = gf::sample_marks();
  std::shared_ptr<const gf::Face> face;
  cl::WornFace worn;

  Head() {
    for (std::vector<float>* all : {&mesh.positions, &mesh.turned})
      for (float& f : *all) f *= 0.5f;
    face = cl::cut_face({.model = "sample", .marks = line}, mesh.skin(), {}, 0.5);
  }
  void wear(const gf::Expression& on) {
    cl::wear_face(worn, *face, on, mesh.positions, mesh.normals);
  }
};

float farthest(const std::vector<float>& a, const std::vector<float>& b) {
  float most = a.size() == b.size() ? 0.0f : 1e9f;
  for (size_t i = 0; i < std::min(a.size(), b.size()); i++)
    most = std::max(most, std::fabs(a[i] - b[i]));
  return most;
}

// How many triangles of its teeth, lashes and eye balls have any size: all, and those of the eyes.
struct Shown {
  size_t all = 0, eyes = 0;
};
Shown shown(const cl::WornFace& worn, size_t mouth) {
  Shown n;
  const cl::InsideMesh& mesh = cl::inside_mesh();
  const auto at = [&](uint32_t v) {
    const float* p = &worn.inside_at[size_t{v} * 3];
    return Vec3{p[0], p[1], p[2]};
  };
  for (size_t t = 0; t + 2 < mesh.tris.size(); t += 3) {
    const Vec3 a = at(mesh.tris[t]), b = at(mesh.tris[t + 1]), c = at(mesh.tris[t + 2]);
    const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
    if (ge::core::hypot3(u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x) <
        1e-9)
      continue;
    n.all++;
    if (mesh.corner[mesh.tris[t]] >= mouth) n.eyes++;
  }
  return n;
}

double apart(const Vec3& a, const Vec3& b) {
  return ge::core::hypot3(a.x - b.x, a.y - b.y, a.z - b.z);
}

}  // namespace

TEST(a_face_left_alone_is_the_model) {
  Head h;
  CHECK(h.face != nullptr);
  if (h.face == nullptr) return;
  h.wear({});
  CHECK(h.worn.at.size() >= h.mesh.positions.size());
  CHECK(h.worn.normals.size() == h.worn.at.size());
  CHECK(h.worn.inside_at.size() / 3 == cl::inside_mesh().corner.size());
  CHECK(shown(h.worn, 0).all == 0);
  // Every point of it lies within the head.
  const auto [lo, hi] = std::ranges::minmax_element(h.mesh.positions);
  for (const float f : h.worn.at) CHECK(f >= *lo - 1e-4f && f <= *hi + 1e-4f);
}

TEST(a_smile_moves_it_and_an_open_mouth_has_an_inside) {
  Head h;
  CHECK(h.face != nullptr);
  if (h.face == nullptr) return;
  h.wear({});
  const std::vector<float> still = h.worn.at;
  gf::Expression smile;
  smile.corner[0] = smile.corner[1] = 1;
  h.wear(smile);
  CHECK(farthest(h.worn.at, still) > 0.02f);
  CHECK(shown(h.worn, 0).all == 0);
  gf::Expression open;
  open.open = 1;
  h.wear(open);
  CHECK(shown(h.worn, 0).all > 0);
  h.wear({});  // and back again
  CHECK(farthest(h.worn.at, still) < 1e-6f);
}

TEST(wide_eyes_and_winks_are_hung_on_any_face) {
  Head h;
  CHECK(h.face != nullptr);
  if (h.face == nullptr) return;
  // One whose mouth stays shut has the eyes alone: the others' without the mouth before them.
  gf::SampleHead small = gf::make_sample_head();
  small.marks.opens = false;
  gf::Face shut;
  std::string error;
  CHECK(gf::make_face(small.skin(), small.marks, shut, error));
  const size_t mouth = h.face->rest.inside.size() - shut.rest.inside.size();
  CHECK(mouth > 0 && std::ranges::equal(shut.rest.inside_rgb,
                                        std::span(h.face->rest.inside_rgb).subspan(mouth * 3)));
  gf::Expression wide, wink;
  wide.lid[0] = wide.lid[1] = -1;
  wink.lid[0] = 1;
  for (const gf::Expression& on : {wide, wink}) {
    h.wear(on);
    const Shown full = shown(h.worn, mouth);
    CHECK(full.eyes > 0 && full.all == full.eyes);
    cl::WornFace worn;
    cl::wear_face(worn, shut, on, small.positions, small.normals);
    CHECK(shown(worn, mouth).all == full.all && shown(worn, mouth).eyes == full.eyes);
  }
}

TEST(each_piece_has_the_colours_the_engine_gave_it) {
  const Head h;
  CHECK(h.face != nullptr);
  if (h.face == nullptr) return;
  const cl::InsideMesh& mesh = cl::inside_mesh();
  const ge::assets::Image& picture = cl::inside_picture();
  CHECK(mesh.uv.size() == mesh.corner.size() * 2);
  CHECK(mesh.tris.size() == h.face->rest.inside_indices.size());
  CHECK(picture.rgba.size() == size_t(picture.width) * size_t(picture.height) * 4);
  // Quake III Arena scales any other picture, and the colours would run into each other.
  CHECK(std::has_single_bit(unsigned(picture.width)) &&
        std::has_single_bit(unsigned(picture.height)));
  size_t wrong = 0;
  for (size_t i = 0; i < mesh.tris.size(); i++) {
    const size_t v = mesh.tris[i], corner = mesh.corner[v];
    wrong += corner != h.face->rest.inside_indices[i];
    const auto x = size_t(mesh.uv[v * 2] * float(picture.width));
    const auto y = size_t(mesh.uv[v * 2 + 1] * float(picture.height));
    wrong +=
        !std::equal(&h.face->rest.inside_rgb[corner * 3], &h.face->rest.inside_rgb[corner * 3] + 3,
                    &picture.rgba[(y * size_t(picture.width) + x) * 4]);
  }
  CHECK(wrong == 0);
}

TEST(marks_beside_the_model_are_no_face) {
  const gf::SampleHead mesh = gf::make_sample_head();
  const std::string line = gf::sample_marks();
  CHECK(cl::cut_face({.model = "sample", .marks = line}, mesh.skin(), {}, 50) == nullptr);
  CHECK(cl::cut_face({.model = "sample", .marks = "face"}, mesh.skin(), {}, 1) == nullptr);
}

TEST(what_a_hand_holds_goes_with_the_bent_arm) {
  const cl::Makeup& body = *ge::test::man().makeup;
  const std::vector<Vec3> stood(ge::test::man().mesh.at.begin(),
                                ge::test::man().mesh.at.begin() + ge::test::man().mesh.verts);
  const std::vector<rd::Bent> elbow = {
      {.part = rd::PartKind::forearm, .side = -1, .flex = std::numbers::pi / 3}};
  std::vector<Vec3> at = stood, normals;
  cl::HandWay right;
  CHECK(cl::bend_limbs(body, elbow, at, normals, -1, &right));
  CHECK(apart(right.from, right.to) > 1);
  CHECK(apart(right.at(right.from), right.to) < 1e-9);
  CHECK(std::fabs(apart(right.way({1, 0, 0}), {0, 0, 0}) - 1) < 1e-9);
  at = stood;
  cl::HandWay left;
  CHECK(cl::bend_limbs(body, elbow, at, normals, 1, &left));
  // A part is placed by the points round it, and one or two of them answer to both sides.
  CHECK(apart(left.from, left.to) < 0.01);
  // Nothing asked, nothing touched.
  at = stood;
  CHECK(!cl::bend_limbs(body, {}, at, normals));
  CHECK(
      std::ranges::equal(at, stood, [](const Vec3& a, const Vec3& b) { return apart(a, b) == 0; }));
}

TEST(empty_hands_are_let_down_and_a_told_arm_is_left_alone) {
  const cl::Makeup& body = *ge::test::man().makeup;
  const std::vector<Vec3> stood(ge::test::man().mesh.at.begin(),
                                ge::test::man().mesh.at.begin() + ge::test::man().mesh.verts);
  // Each hand held out before him first.
  std::vector<rd::Bent> out;
  for (const int side : {-1, 1})
    out.push_back({.part = rd::PartKind::forearm, .side = side, .flex = std::numbers::pi / 2});
  std::vector<Vec3> held = stood, normals;
  CHECK(cl::bend_limbs(body, out, held, normals));
  for (const int side : {-1, 1}) {
    const std::vector<rd::Bent> hung = cl::with_arms_hung(body, {}, held);
    CHECK(!hung.empty());
    std::vector<Vec3> at = held;
    cl::HandWay hand;
    CHECK(cl::bend_limbs(body, hung, at, normals, side, &hand));
    CHECK(hand.to.y < hand.from.y - 1);  // down from where the frame held it
  }
  // An arm the film bends is the film's.
  const std::vector<rd::Bent> mine = {
      {.part = rd::PartKind::forearm, .side = 1, .flex = std::numbers::pi / 3}};
  int of_mine = 0;
  for (const rd::Bent& b : cl::with_arms_hung(body, mine, held)) of_mine += b.side == 1 ? 1 : 0;
  CHECK(of_mine == 1);
}

TEST(every_figure_of_quake_iii_marked_by_hand_reads) {
  for (const char* m :
       {"slash", "doom", "razor", "visor", "tim", "anarki", "grunt", "keel", "orbb", "xaero"}) {
    const std::string file = "models/players/" + std::string(m) + "/lower.md3";
    for (const std::string_view text : {cl::q3_corpse_marks(m), cl::q3_file_marks(file)}) {
      const rd::MarksRead read = rd::read_marks(text);
      CHECK_MSG(read.ok, std::string(m) + ": " + read.error);
    }
  }
  // One whose shape says it, and what is no player's.
  CHECK(cl::q3_file_marks("models/players/sarge/lower.md3").empty());
  CHECK(cl::q3_file_marks("models/weapons2/shotgun/shotgun.md3").empty());
}

TEST(every_games_marks_read) {
  const auto reads = [](const cl::FrontFace* f) {
    std::vector<gf::FrontMarks> read;
    std::string error;
    const bool ok = f != nullptr && gf::read_marks(f->marks, read, error) && read.size() == 1;
    CHECK_MSG(ok, error);
    // His left eye first, over his mouth, over his chin.
    if (ok) CHECK(read[0].eye[0][1] > read[0].mouth[0][1] && read[0].mouth[0][1] > read[0].chin[1]);
  };
  for (const char* m : {"progs/player.mdl", "progs/soldier.mdl"}) reads(cl::q1_front_face(m));
  for (const char* m :
       {"players/male/tris.md2", "players/female/tris.md2", "models/monsters/gunner/tris.md2"})
    reads(cl::q2_front_face(m));
  for (const char* m : {"sarge", "major", "grunt"})
    reads(cl::q3_front_face("models/players/" + std::string(m) + "/head.md3"));
  CHECK(cl::q1_front_face("progs/shambler.mdl") == nullptr);
}
