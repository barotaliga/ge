// games/shooters_edge/client/figures/moved_face.hpp, on the engine's made-up head and man: a face a
// film leaves alone is the model to the last point; a smile moves it and the mouth's inside is
// there only while the lips are open; a bent arm takes what its hand holds along and leaves the
// other. And each game's marks by file: every line reads, and stands for a file the game asks for.
//
// ge:summary Test: a film's expression worn on a figure, its bent arm, and each game's face marks
// ge:keywords test moved-face wear_face bend_limbs hand_way front-face face-marks smile elbow
// ge:skill shooter testing movie
#include "shooters_edge/client/figures/moved_face.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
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

bool all_in_one_place(const std::vector<float>& at) {
  for (size_t i = 3; i < at.size(); i++)
    if (at[i] != at[i - 3]) return false;
  return !at.empty();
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
  CHECK(all_in_one_place(h.worn.mouth_at));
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
  CHECK(all_in_one_place(h.worn.mouth_at));
  gf::Expression open;
  open.open = 1;
  h.wear(open);
  const cl::MouthMesh& mouth = cl::mouth_mesh();
  CHECK(h.worn.mouth_at.size() / 3 == mouth.uv.size() / 2);
  CHECK(!all_in_one_place(h.worn.mouth_at));
  // Wide eyes bring balls of their own: the mouth is the same with them, and shut without it.
  const std::vector<float> mouth_open = h.worn.mouth_at;
  open.lid[0] = open.lid[1] = -1;
  h.wear(open);
  CHECK(farthest(h.worn.mouth_at, mouth_open) < 1e-6f);
  open.open = 0;
  h.wear(open);
  CHECK(all_in_one_place(h.worn.mouth_at));
  CHECK(std::ranges::max(mouth.tris) < mouth.uv.size() / 2);
  CHECK(cl::mouth_picture().rgba.size() ==
        size_t(cl::mouth_picture().width) * size_t(cl::mouth_picture().height) * 4);
  h.wear({});  // and back again
  CHECK(farthest(h.worn.at, still) < 1e-6f);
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
    CHECK(hand.to.z < hand.from.z - 1);  // down from where the frame held it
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
