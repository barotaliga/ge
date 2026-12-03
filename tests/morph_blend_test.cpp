// The CPU blend of a third-family model (genres/morph/blend.hpp): on one frame the frame's own
// places and its packed normals opened; between two, places and directions blended by how much
// of the older frame shows, the directions brought near unit length; frames outside the model
// read its first; and the quick inverse root within a fifth of a percent.
//
// ge:summary Tests a third-family model blended between frames and the quick inverse root
// ge:keywords test morph blend blend_frames backlerp quick_inverse_root packed-normal
// ge:skill morph testing
#include <cmath>

#include "check.hpp"
#include "morph/blend.hpp"

namespace mo = ge::morph;

namespace {

mo::Model two_frames() {
  mo::Model m;
  m.frames.resize(2);
  m.frames[0].positions = {0, 0, 0, 8, 0, 0};
  m.frames[1].positions = {4, 0, 2, 8, 16, 0};
  m.frames[0].packed_normals = {0x0000, 0x0040};  // up, forward
  m.frames[1].packed_normals = {0x0040, 0x4040};  // forward, left
  return m;
}

}  // namespace

TEST(the_quick_inverse_root_is_near_the_true_one) {
  for (const float v : {0.01f, 0.5f, 1.0f, 2.0f, 3.0f, 100.0f, 65536.0f}) {
    const float got = mo::quick_inverse_root(v);
    CHECK(std::fabs(got * std::sqrt(v) - 1) < 0.002f);
  }
  CHECK_BITS(mo::quick_inverse_root(1.0f), 0.99830716848373413f);
}

TEST(on_one_frame_a_model_is_the_frame_itself) {
  const mo::Model m = two_frames();
  mo::Blended mesh;
  mo::blend_frames(m, 1, 1, 0.5f, &mesh);  // the same frame twice: nothing is blended
  CHECK(mesh.positions == m.frames[1].positions);
  float want[3];
  mo::unpack_normal(0x4040, want);
  CHECK_BITS(mesh.directions[3], want[0]);
  CHECK_BITS(mesh.directions[4], want[1]);
  mo::blend_frames(m, 0, 1, 0.0f, &mesh);  // nothing of the older one shows
  CHECK(mesh.positions == m.frames[1].positions);
  // A frame outside the model: both read the first.
  mo::blend_frames(m, 1, 2, 0.5f, &mesh);
  CHECK(mesh.positions == m.frames[0].positions);
  mo::blend_frames(m, -1, 1, 0.5f, &mesh);
  CHECK(mesh.positions == m.frames[0].positions);
  mo::blend_frames(mo::Model{}, 0, 0, 0, &mesh);
  CHECK(mesh.positions.empty() && mesh.directions.empty());
}

TEST(between_two_frames_places_and_directions_are_blended) {
  const mo::Model m = two_frames();
  mo::Blended mesh;
  mo::blend_frames(m, 0, 1, 0.25f, &mesh);  // a quarter of the older frame still shows
  CHECK_BITS(mesh.positions[0], 3.0f);
  CHECK_BITS(mesh.positions[2], 1.5f);
  CHECK_BITS(mesh.positions[4], 12.0f);
  // The first vertex's direction: a quarter up, three quarters forward, near unit length.
  const float* dir = &mesh.directions[0];
  const float length = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
  CHECK(std::fabs(length - 1) < 0.003f);
  CHECK(std::fabs(dir[0] / dir[2] - 3) < 0.05f && std::fabs(dir[1]) < 0.01f);
}
