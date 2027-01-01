// games/shooters_edge/client/figures/talking_face.hpp: a head of a few squares on a body, its mouth
// cut open along the line its marks say: shut it is the model to the last point; open, the chin
// falls and the brow does not; the head turns and looks up on the neck and the body stays; the head
// a pose has moved takes its mouth with it. And Quake's own marks by file.
//
// ge:summary Test: a figure's painted mouth cut open, its jaw, and its head turned on its neck
// ge:keywords test talking-face face-marks jaw head-turn make_face pose_face
// ge:skill shooter testing movie
#include "shooters_edge/client/figures/talking_face.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "render/morph.hpp"
#include "shooters_edge/games/q1/client/q1_face_marks.hpp"

namespace cl = shooters_edge::client;

namespace {

void near(float got, float want) { CHECK(std::fabs(got - want) < 1e-5f); }

constexpr float kM = static_cast<float>(ge::bsp::kUnitM);

// A box from `lo` to `hi` (units; x forward, y up, z to its left), each side a square of `cells`.
void box(ge::render::MorphModel& m, std::vector<float>& at, std::vector<float>& normal,
         const float lo[3], const float hi[3]) {
  for (size_t axis = 0; axis < 3; axis++)
    for (const bool far : {false, true}) {
      const size_t u = (axis + 1) % 3, v = (axis + 2) % 3;
      const auto base = static_cast<uint32_t>(at.size() / 3);
      for (int c = 0; c < 4; c++) {
        float p[3], n[3] = {0, 0, 0};
        p[axis] = far ? hi[axis] : lo[axis];
        p[u] = (c & 1) != 0 ? hi[u] : lo[u];
        p[v] = (c & 2) != 0 ? hi[v] : lo[v];
        n[axis] = far ? 1.0f : -1.0f;
        for (const float f : p) at.push_back(f * kM);
        normal.insert(normal.end(), n, n + 3);
        m.uv.insert(m.uv.end(), {static_cast<float>(c & 1), static_cast<float>(c >> 1)});
      }
      m.indices.insert(m.indices.end(), {base, base + 1, base + 2, base + 1, base + 3, base + 2});
    }
}

// A body from -24 to 16 and a head from 18 to 28, in two frames: as it stands, and a step ahead.
ge::render::MorphModel figure() {
  ge::render::MorphModel m;
  std::vector<float> at, normal;
  const float body_lo[3] = {-4, -24, -8}, body_hi[3] = {4, 16, 8};
  const float head_lo[3] = {-4, 18, -4}, head_hi[3] = {4, 28, 4};
  box(m, at, normal, body_lo, body_hi);
  box(m, at, normal, head_lo, head_hi);
  m.positions = {at, at};
  m.normals = {normal, normal};
  for (size_t v = 0; v < at.size(); v += 3) m.positions[1][v] += 10 * kM;
  return m;
}

constexpr cl::FaceMarks kMarks = {.pose = "stand1",
                                  .neck_from = 17,
                                  .neck_to = 18,
                                  .neck_up = 18,
                                  .mouth_up = 21,
                                  .half = 2,
                                  .hinge_x = -1,
                                  .hinge_up = 22,
                                  .front = 2,
                                  .chin = 19,
                                  .throat = 17,
                                  .opens = 20,
                                  .deep = 1,
                                  .teeth = 0.4f};

const std::vector<std::string> kNames = {"stand1", "step1"};

struct Posed {
  std::vector<float> at, normal;
  // The point now there whose place was nearest to `x y z` (units) shut.
  // The last of several: the first are the model's own, which its finer triangles replace.
  const float* of(const std::vector<float>& shut, float x, float y, float z) const {
    size_t best = 0;
    float least = 1e9f;
    for (size_t v = 0; v + 2 < shut.size(); v += 3) {
      const float d = std::hypot(shut[v] - x * kM, shut[v + 1] - y * kM, shut[v + 2] - z * kM);
      if (d <= least + 1e-7f) least = std::min(d, least), best = v;
    }
    return &at[best];
  }
};

Posed pose(const cl::FaceMesh& f, const ge::render::MorphModel& m, size_t frame,
           const cl::ToldFace& told) {
  Posed p;
  cl::pose_face(f, m.positions[frame], m.normals[frame], told, p.at, p.normal);
  return p;
}

}  // namespace

TEST(a_shut_mouth_is_the_model_as_it_was) {
  const ge::render::MorphModel m = figure();
  const auto f = cl::make_face(m, kNames, kMarks);
  CHECK(f != nullptr);
  if (f == nullptr) return;
  CHECK(f->tris.size() > m.indices.size());
  for (const size_t frame : {size_t{0}, size_t{1}}) {
    const Posed p = pose(*f, m, frame, {.told = true});
    for (size_t i = 0; i < m.positions[frame].size(); i++) near(p.at[i], m.positions[frame][i]);
  }
}

TEST(the_chin_falls_and_the_brow_does_not) {
  const ge::render::MorphModel m = figure();
  const auto f = cl::make_face(m, kNames, kMarks);
  CHECK(f != nullptr);
  if (f == nullptr) return;
  const std::vector<float> shut = pose(*f, m, 0, {.told = true}).at;
  const Posed open = pose(*f, m, 0, {.told = true, .mouth = 1});
  CHECK_MSG(open.of(shut, 4, 18, 4)[1] < (18 - 0.5f) * kM,
            std::to_string(open.of(shut, 4, 18, 4)[1] / kM));
  near(open.of(shut, 4, 28, 4)[1], 28 * kM);
  near(open.of(shut, 4, -24, 8)[1], -24 * kM);
}

TEST(a_head_turns_on_its_neck_over_a_body_that_stays) {
  const ge::render::MorphModel m = figure();
  const auto f = cl::make_face(m, kNames, kMarks);
  CHECK(f != nullptr);
  if (f == nullptr) return;
  const std::vector<float> shut = pose(*f, m, 0, {.told = true}).at;
  const Posed left = pose(*f, m, 0, {.told = true, .looks = true, .yaw = 60});
  const float* nose = left.of(shut, 4, 28, 4);
  const float* other = left.of(shut, 4, 28, -4);
  const double way =
      std::atan2(double{nose[2] + other[2]}, double{nose[0] + other[0]}) * 180 / 3.14159265;
  CHECK(std::fabs(way - 60) < 0.1);
  near(left.of(shut, 4, -24, 8)[0], 4 * kM);
  // Up: the brow goes back and the chin forward.
  const Posed up = pose(*f, m, 0, {.told = true, .looks = true, .pitch = 30});
  CHECK(up.of(shut, 4, 28, 4)[0] < 2 * kM);
  CHECK(up.of(shut, 4, 28, 4)[1] > 28 * kM);
}

TEST(a_face_goes_where_its_pose_has_the_head) {
  const ge::render::MorphModel m = figure();
  const auto f = cl::make_face(m, kNames, kMarks);
  CHECK(f != nullptr);
  if (f == nullptr) return;
  const cl::ToldFace told{.told = true, .mouth = 0.7f, .looks = true, .yaw = 20, .pitch = 10};
  const Posed here = pose(*f, m, 0, told), ahead = pose(*f, m, 1, told);
  for (size_t v = 0; v + 2 < here.at.size(); v += 3) {
    near(ahead.at[v], here.at[v] + 10 * kM);
    near(ahead.at[v + 1], here.at[v + 1]);
  }
}

TEST(a_model_without_the_marked_frame_keeps_its_painted_mouth) {
  const ge::render::MorphModel m = figure();
  const std::vector<std::string> names = {"frame1", "frame2"};
  CHECK(cl::make_face(m, names, kMarks) == nullptr);
  CHECK(cl::q1_face_marks("progs/player.mdl") != nullptr);
  CHECK(cl::q1_face_marks("progs/boss.mdl") != nullptr);
  CHECK(cl::q1_face_marks("progs/dog.mdl") == nullptr);
}
