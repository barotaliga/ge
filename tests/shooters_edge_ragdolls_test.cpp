// Tests Shooter's Edge's limp bodies: who falls, a body falling onto a floor of the map's hull
// and lying on it, a blow pushing it its way, the body dropped when its death ends.
//
// ge:summary Tests ragdolls.hpp: death steps, the shape table, a fall onto the hull, blows, drops
// ge:keywords test ragdolls v_ragdoll death_steps ragdoll_pose limp-body
// ge:skill shooter
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/client/world_fx.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::render;
namespace sh = ge::shooter;

namespace {

// A standing figure 1.4 m tall: rings of points up a column, closed by triangles between them;
// frame 0 its only frame, then the spare frames.
gr::MorphModel column_figure() {
  gr::MorphModel m;
  std::vector<float> at;
  constexpr int kRings = 15, kAround = 6;
  for (int r = 0; r < kRings; r++)
    for (int k = 0; k < kAround; k++) {
      const double a = k * 6.283185307179586 / kAround;
      const double w = r > 11 ? 0.1 : 0.18;
      at.push_back(float(w * ((k % 2) == 0 ? 1 : 0.9) * (a < 3.14 ? 1 : -1) * (k < 3 ? 1 : 0.8)));
      at.push_back(float(r * 0.1));
      at.push_back(float(w * ((k % 3) - 1)));
    }
  for (int r = 0; r + 1 < kRings; r++)
    for (int k = 0; k < kAround; k++) {
      const uint32_t a = uint32_t(r * kAround + k), b = uint32_t(r * kAround + (k + 1) % kAround);
      const uint32_t c = a + kAround, d = b + kAround;
      m.indices.insert(m.indices.end(), {a, b, c, b, d, c});
    }
  m.positions.assign(1 + cl::kRagdollFrames, at);
  m.normals.assign(1 + cl::kRagdollFrames, std::vector<float>(at.size(), 0));
  return m;
}

struct Run {
  double top = 0, low = 0, x = 0;  // the body's highest and lowest point, its middle across
  bool fell = false;
};

// The figure dies standing at the origin on a floor (the hull's box below y 0) and is drawn for
// `seconds`; `blows` hit it as it dies.
Run fall(std::vector<cl::LimpBlow> blows, double seconds) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  gr::MorphModel mesh = column_figure();
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = &hull;
  world.blows = blows;
  gr::MorphPose standing;
  Run out;
  const int frames = int(seconds * 60);
  for (int i = 0; i <= frames; i++) {
    const double t = i / 60.0;
    cl::begin_ragdolls(r, t);
    cl::RagdollIn in;
    in.entity = 5;
    in.modelindex = 3;
    in.spare = 1;
    in.step = 1;
    in.shape = &ge::ragdoll::biped();
    in.mesh = &mesh;
    in.pose = &standing;
    gr::MorphPose pose;
    out.fell = cl::ragdoll_pose(nullptr, nullptr, r, world, in, t, pose);
    if (!out.fell) return out;
    const std::vector<float>& f = mesh.positions[pose.frame_a];
    out.top = -1e9;
    out.low = 1e9;
    out.x = 0;
    for (size_t i = 0; i + 2 < f.size(); i += 3) {
      out.top = std::max(out.top, pose.position[1] + f[i + 1]);
      out.low = std::min(out.low, pose.position[1] + f[i + 1]);
      out.x += pose.position[0] + f[i];
    }
    out.x /= double(f.size()) / 3;
  }
  return out;
}

}  // namespace

TEST(death_steps_count_each_run_of_death_frames) {
  const std::vector<std::string> names = {"stand1",  "death1",  "death2", "death3",
                                          "deathc1", "deathc2", "run1"};
  const std::vector<uint8_t> steps = cl::death_steps(names);
  const std::vector<uint8_t> want = {0, 1, 2, 3, 1, 2, 0};
  CHECK(steps == want);
}

TEST(the_table_names_a_shape_for_the_figures_that_fall) {
  CHECK(cl::ragdoll_shape_of("progs/soldier.mdl") == &ge::ragdoll::biped());
  CHECK(cl::ragdoll_shape_of("progs/dog.mdl") == &ge::ragdoll::quadruped());
  CHECK(cl::ragdoll_shape_of("progs/fish.mdl") == &ge::ragdoll::chain());
  CHECK(cl::ragdoll_shape_of("progs/armor.mdl") == nullptr);
}

TEST(a_figure_that_dies_standing_falls_and_lies_on_the_floor) {
  const Run run = fall({}, 4);
  CHECK(run.fell);
  CHECK(run.top < 0.7);    // no longer standing: 1.4 m tall at death
  CHECK(run.low > -0.05);  // not through the floor
}

TEST(a_blow_pushes_the_body_its_way_and_a_load_of_pellets_no_harder_than_one) {
  const double at[3] = {0, 1.0, 0}, way[3] = {1, 0, 0};
  const cl::LimpBlow one = cl::round_blow(shooters_edge::effects::BloodBy::pellet, 6, at, way, 0);
  const Run pushed = fall({one}, 3);
  const Run still = fall({}, 3);
  CHECK(pushed.x > still.x + 0.1);
  const Run loaded = fall(std::vector<cl::LimpBlow>(12, one), 3);
  CHECK(loaded.x < pushed.x + 0.3);
  CHECK(loaded.low > -0.05);
}

TEST(a_body_is_dropped_when_its_death_ends) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  gr::MorphModel mesh = column_figure();
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = &hull;
  gr::MorphPose standing, pose;
  cl::RagdollIn in;
  in.entity = 9;
  in.spare = 1;
  in.step = 1;
  in.shape = &ge::ragdoll::biped();
  in.mesh = &mesh;
  in.pose = &standing;
  cl::begin_ragdolls(r, 0);
  CHECK(cl::ragdoll_pose(nullptr, nullptr, r, world, in, 0, pose));
  CHECK(cl::ragdoll_falling(r, 9));
  in.step = 0;  // respawned: standing again
  cl::begin_ragdolls(r, 0.1);
  CHECK(!cl::ragdoll_pose(nullptr, nullptr, r, world, in, 0.1, pose));
  CHECK(!cl::ragdoll_falling(r, 9));
  in.step = 5;  // first seen well into a death: animated as the game has it
  CHECK(!cl::ragdoll_pose(nullptr, nullptr, r, world, in, 0.2, pose));
}
