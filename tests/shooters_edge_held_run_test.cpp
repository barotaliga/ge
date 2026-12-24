// A held weapon's clip kept as its telling poses (games/shooters_edge/view/held_run.hpp): the poses
// picked where a blend would miss, played back at their own times, a clip of one piece as it was.
//
// ge:summary Tests of a held weapon's clip kept as its telling poses and played back in time
// ge:keywords held_run key_frames held_with_runs run_frames run_s run_end keyframes
// ge:skill held-weapons testing
#include "shooters_edge/view/held_run.hpp"

#include <cmath>
#include <vector>

#include "assets/model.hpp"
#include "check.hpp"
#include "viewmodel/held.hpp"

namespace {

namespace va = ge::assets;
namespace vm = ge::viewmodel;
namespace view = shooters_edge::view;

// A triangle on one joint that jumps up in 4 frames, stands, and comes down over the last 30.
va::Model kicked() {
  va::Model m;
  m.joints.push_back({.name = "gun", .parent = -1, .rest = {}, .inverse_bind = {}});
  va::Mesh mesh;
  mesh.name = "gun";
  mesh.positions = {0, 0, 0, 0.1f, 0, 0, 0, 0, 0.5f};
  mesh.normals = {0, 1, 0, 0, 1, 0, 0, 1, 0};
  mesh.joints.assign(12, 0);
  mesh.weights = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
  mesh.parts.assign(3, 0);
  mesh.indices = {0, 1, 2};
  m.meshes.push_back(mesh);
  m.materials.push_back({.name = "iron"});
  va::Clip clip;
  clip.name = "fire";
  clip.frames = 61;
  for (int f = 0; f < 61; ++f) {
    va::Trs at;
    at.t[1] = f < 4    ? 0.025f * static_cast<float>(f)
              : f < 30 ? 0.1f
                       : 0.1f * static_cast<float>(60 - f) / 30.0f;
    clip.samples.push_back(at);
  }
  m.clips.push_back(clip);
  return m;
}

TEST(the_poses_kept_are_where_the_movement_turns) {
  const va::Model m = kicked();
  const std::vector<uint32_t> keys = view::key_frames(m, m.clips[0], 8);
  CHECK((keys == std::vector<uint32_t>{0, 4, 30, 60}));  // every other frame is their blend
  CHECK(view::key_frames(m, m.clips[0], 3).size() == 3);
}

TEST(a_run_is_played_at_its_own_times_to_its_end) {
  va::Model m = kicked();
  const vm::HeldModel held = view::held_with_runs(m, [](std::string_view) { return 8; });
  CHECK(held.frames.size() == 5 && held.clips.size() == 3);  // the rest pose and the four kept
  const int clip = vm::find_held_clip(held, "fire");
  CHECK(clip == 0 && vm::count_held_clips(held, "fire") == 1);
  CHECK(std::fabs(view::run_s(held, clip) - 1.0) < 1e-6 && view::run_end(held, clip) == 4);
  for (const double t : {0.0, 0.03, 0.2, 0.75, 1.0}) {
    int a = -1, b = -1;
    double u = -1;
    CHECK(view::run_frames(held, clip, t, a, b, u));
    std::vector<float> at, normals;
    vm::pose_frames(held, a, b, u, at, normals);
    const double up = t < 4 / 60.0 ? t * 1.5 : t < 0.5 ? 0.1 : 0.1 * (1 - t) * 2;
    CHECK_MSG(std::fabs(at[1] - up) < 1e-3, std::to_string(t) + ": " + std::to_string(at[1]));
  }
  int a = -1, b = -1;
  double u = -1;
  CHECK(!view::run_frames(held, clip, 1.1, a, b, u) && b == 4);
}

TEST(a_set_too_heavy_leaves_out_the_poses_least_missed) {
  va::Model m = kicked();
  const vm::HeldModel four = view::held_with_runs(m, [](std::string_view) { return 8; });
  va::Model again = kicked();
  again.clips[0].samples[30].t[1] += 0.01f;  // one more turn, a small one
  const vm::HeldModel more = view::held_with_runs(again, [](std::string_view) { return 16; });
  CHECK(more.frames.size() > four.frames.size());
  std::vector<vm::HeldModel> set = {four, more};
  const size_t pose = four.vertex_count() * view::kPoseVertexBytes;
  CHECK(view::fit_poses(set, 1000 * pose) == 0);
  const int all = static_cast<int>(four.frames.size() + more.frames.size());
  CHECK(view::fit_poses(set, 10 * pose) == all - 10);
  CHECK(set[0].frames.size() + set[1].frames.size() == 10);
  for (const vm::HeldModel& held : set) {
    const int clip = vm::find_held_clip(held, "fire");
    CHECK(std::fabs(view::run_s(held, clip) - 1.0) < 1e-6);  // as long as it was
    CHECK(view::run_end(held, clip) == static_cast<int>(held.frames.size()) - 1);
    int a = -1, b = -1;
    double u = -1;
    CHECK(view::run_frames(held, clip, 0.2, a, b, u));
    std::vector<float> at, normals;
    vm::pose_frames(held, a, b, u, at, normals);
    CHECK(std::fabs(at[1] - 0.1) < 0.011);
  }
  // A run's two ends are never left out.
  view::fit_poses(set, 0);
  CHECK(set[0].frames.size() == 3 && set[1].frames.size() == 3);
}

TEST(a_clip_of_one_piece_plays_as_it_did) {
  vm::HeldModel m;
  m.frames.resize(6);
  m.clips.push_back({.name = "fire", .first = 1, .count = 4, .fps = 10});
  m.clips.push_back({.name = "idle", .first = 5, .count = 1, .fps = 10});
  int a = 0, b = 0, c = 0, d = 0;
  double u = 0, v = 0;
  CHECK(view::run_frames(m, 0, 0.12, a, b, u));
  vm::held_clip_frames(m, 0, 0.12, false, c, d, v);
  CHECK(a == c && b == d && u == v);
  CHECK(view::run_end(m, 0) == 4 && std::fabs(view::run_s(m, 0) - 0.3) < 1e-9);
}

}  // namespace
