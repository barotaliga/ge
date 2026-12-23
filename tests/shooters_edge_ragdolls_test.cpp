// Tests Shooter's Edge's limp bodies: who falls, a body falling onto a floor of the map's hull
// and lying on it, a blow pushing it its way, the body dropped when its death ends.
//
// ge:summary Tests ragdolls.hpp: death steps, shapes, falls onto hull and brushes, blows, drops
// ge:keywords test ragdolls v_ragdoll death_steps ragdoll_pose ragdoll_points limp-body
// ge:skill shooter
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "ragdoll/samples.hpp"
#include "shooters_edge/client/ragdoll_gore.hpp"
#include "shooters_edge/client/ragdoll_rigs.hpp"
#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/client/world_fx.hpp"

namespace cl = shooters_edge::client;
namespace gr = ge::render;
namespace sh = ge::shooter;
namespace br = ge::brush;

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
  double still_at = -1;   // when the body went to rest (s after its death); -1 never
  double landed_at = -1;  // when it lay on the ground
  double rise = 0;        // how far its middle came up again after that (a bounce), m
};

// The figure dies standing at the origin on a floor (the hull's box below y 0) and is drawn for
// `seconds`; `blows` hit it as it dies. With `brushes` (a map of brushes) it stands at `at`
// (engine axes, m) and its limbs sweep through that map instead.
Run fall(std::vector<cl::LimpBlow> blows, double seconds, br::BrushTracer* brushes = nullptr,
         const float at[3] = nullptr, std::vector<cl::LimpMover> movers = {},
         double lift_down_mps = 0, double lift_stop_s = 0) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  gr::MorphModel mesh = column_figure();
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = brushes == nullptr ? &hull : nullptr;
  world.brushes = brushes;
  world.blows = blows;
  const std::vector<cl::LimpMover> movers_at_death = movers;
  world.movers = movers;
  gr::MorphPose standing;
  if (at != nullptr)
    for (int k = 0; k < 3; k++) standing.position[k] = at[k];
  Run out;
  double lowest = 0;
  const int frames = int(seconds * 60);
  for (int n = 0; n <= frames; n++) {
    const double t = n / 60.0;
    // The lifts go down at `lift_down_mps` until `lift_stop_s`.
    for (size_t m = 0; m < movers.size(); m++) {
      const double down = lift_down_mps * std::min(t, lift_stop_s);
      movers[m].lo[1] = movers_at_death[m].lo[1] - down;
      movers[m].hi[1] = movers_at_death[m].hi[1] - down;
    }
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
    if (out.landed_at < 0 && !r.bodies.empty() && r.bodies[0].ground_s > 0) out.landed_at = t;
    if (out.still_at < 0 && !r.bodies.empty() && r.bodies[0].body.asleep) out.still_at = t;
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
    double mid = 0;
    for (size_t i = 1; i < f.size(); i += 3) mid += pose.position[1] + f[i];
    mid /= double(f.size()) / 3;
    if (out.landed_at >= 0 && t > out.landed_at) {
      lowest = std::min(lowest, mid);
      out.rise = std::max(out.rise, mid - lowest);
    } else {
      lowest = mid;
    }
  }
  return out;
}

// One of the engine's made-up animated models as a classic model's morph model: its frames (units
// to metres), then the spare frames.
gr::MorphModel sample_mesh(const ge::ragdoll::SampleModel& sm) {
  gr::MorphModel m;
  for (int32_t f = 0; f < sm.frames; f++) {
    std::vector<float> at;
    for (int32_t v = 0; v < sm.verts; v++) {
      const ge::core::Vec3& p = sm.frame[size_t(f) * size_t(sm.verts) + size_t(v)];
      at.insert(at.end(), {float(p.x * 0.025), float(p.y * 0.025), float(p.z * 0.025)});
    }
    m.positions.push_back(at);
  }
  m.indices = sm.triangles;
  m.positions.insert(m.positions.end(), cl::kRagdollFrames, m.positions[0]);
  m.normals.assign(m.positions.size(), std::vector<float>(m.positions[0].size(), 0));
  return m;
}

}  // namespace

TEST(a_models_own_frames_give_its_bones_and_a_body_falls_on_them) {
  // M94i: a figure whose frames move its limbs apart falls on the bones they show (its shape the
  // rig's), and lies on the floor; one whose frames only pulse keeps the table's shape.
  const ge::ragdoll::SampleModel walker = ge::ragdoll::sample_figure();
  gr::MorphModel mesh = sample_mesh(walker);
  const auto rig = cl::ragdoll_rig_of(mesh, uint32_t(walker.frames));
  CHECK_MSG(rig->derived, std::string("the walking figure gave no rig: ") + rig->why);
  CHECK(rig->parts >= 6);
  CHECK(cl::rig_fits(rig.get(), 1, mesh.vertex_count()));
  CHECK(!cl::rig_fits(rig.get(), 1.5f, mesh.vertex_count()));
  CHECK(!cl::rig_fits(rig.get(), 1, mesh.vertex_count() + 1));
  const ge::ragdoll::SampleModel blob = ge::ragdoll::sample_blob();
  const gr::MorphModel blob_mesh = sample_mesh(blob);
  CHECK(!cl::ragdoll_rig_of(blob_mesh, uint32_t(blob.frames))->derived);

  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = &hull;
  gr::MorphPose standing;
  double low = 1e9, top = -1e9;
  for (int n = 0; n <= 240; n++) {
    const double t = n / 60.0;
    cl::begin_ragdolls(r, t);
    cl::RagdollIn in;
    in.entity = 5;
    in.modelindex = 3;
    in.spare = uint32_t(walker.frames);
    in.step = 1;
    in.rig = rig.get();
    in.shape = &rig->shape;
    in.mesh = &mesh;
    in.pose = &standing;
    gr::MorphPose pose;
    CHECK(cl::ragdoll_pose(nullptr, nullptr, r, world, in, t, pose));
    const std::vector<float>& f = mesh.positions[pose.frame_a];
    low = 1e9, top = -1e9;
    for (size_t i = 1; i < f.size(); i += 3) {
      low = std::min(low, double(pose.position[1] + f[i]));
      top = std::max(top, double(pose.position[1] + f[i]));
    }
  }
  CHECK(r.bodies.size() == 1);
  CHECK(r.bodies[0].shape == &rig->shape);
  CHECK(r.bodies[0].body.bones == rig->shape.bones);
  CHECK_MSG(top < 0.8, "the body still stands: its top " + std::to_string(top));
  // Its skin may lie a little into the floor: the derived fit's end balls are smaller than the
  // limbs' tubes (7.4 cm on this figure at M94i, against the table's biped's 3.1 cm; M94j's limits
  // and the fit's reach are the engine's).
  CHECK_MSG(low > -0.09, "the body went through the floor: its lowest " + std::to_string(low));
}

TEST(a_run_of_death_frames_breaks_where_the_numbers_jump) {
  // A hundred a death: 101..103 one death, 201..202 the next; 9 then 10 counts on.
  const std::vector<std::string> names = {"death101", "death102", "death103", "death201",
                                          "death202", "death9",   "death10"};
  const std::vector<uint8_t> want = {1, 2, 3, 1, 2, 1, 2};
  CHECK(cl::death_steps(names) == want);
}

TEST(death_steps_count_each_run_of_death_frames) {
  const std::vector<std::string> names = {"stand1",  "death1",  "death2", "death3",
                                          "deathc1", "deathc2", "run1"};
  const std::vector<uint8_t> steps = cl::death_steps(names);
  const std::vector<uint8_t> want = {0, 1, 2, 3, 1, 2, 0};
  CHECK(steps == want);
}

TEST(each_death_frame_knows_its_runs_length) {
  const std::vector<std::string> names = {"stand1",  "death1",  "death2", "death3",
                                          "deathc1", "deathc2", "run1"};
  const std::vector<uint8_t> want = {0, 3, 3, 3, 2, 2, 0};
  CHECK(cl::death_lengths(names) == want);
}

TEST(v_ragdoll_start_plays_a_share_of_the_death_before_the_body_goes_limp) {
  CHECK(cl::limp_step(0, 11) == 1);     // limp at once
  CHECK(cl::limp_step(0.35, 11) == 5);  // Quake's first death: four frames, then limp
  CHECK(cl::limp_step(0.35, 9) == 4);
  CHECK(cl::limp_step(1, 9) == 9);  // the whole animation, limp where it ends
  CHECK(cl::limp_step(2, 9) == 9);
  CHECK(cl::limp_step(0.5, 1) == 1);
}

TEST(the_table_names_a_shape_for_the_figures_that_fall) {
  CHECK(cl::ragdoll_shape_of("progs/soldier.mdl") == &ge::ragdoll::biped());
  CHECK(cl::ragdoll_shape_of("progs/dog.mdl") == &ge::ragdoll::quadruped());
  CHECK(cl::ragdoll_shape_of("progs/fish.mdl") == &ge::ragdoll::chain());
  CHECK(cl::ragdoll_shape_of("progs/armor.mdl") == nullptr);
  CHECK(cl::ragdoll_shape_of("models/monsters/soldier/tris.md2") == &ge::ragdoll::biped());
  CHECK(cl::ragdoll_shape_of("models/monsters/parasite/tris.md2") == &ge::ragdoll::quadruped());
  CHECK(cl::ragdoll_shape_of("players/female/tris.md2") == &ge::ragdoll::biped());
}

TEST(a_figure_that_dies_standing_falls_and_lies_on_the_floor) {
  const Run run = fall({}, 4);
  CHECK(run.fell);
  CHECK(run.top < 0.7);    // no longer standing: 1.4 m tall at death
  CHECK(run.low > -0.05);  // not through the floor
}

TEST(a_figure_killed_in_the_air_falls_to_the_floor_unless_a_lift_carries_it) {
  // Niclas, 2026-12-10: "scrags for example they die in the air and stay in the air". A figure
  // 3 m over the floor with nothing under its feet died in the air: it falls. The same figure on
  // a lift (a moving brush whose top is at its feet) lies there.
  const float high[3] = {0, 3, 0};
  const Run flying = fall({}, 4, nullptr, high);
  CHECK(flying.fell);
  CHECK_MSG(flying.top < 0.7, "the body stayed in the air: its top " + std::to_string(flying.top));
  CHECK(flying.low > -0.05);
  cl::LimpMover lift;
  lift.lo[0] = -1, lift.lo[1] = 2.8, lift.lo[2] = -1;
  lift.hi[0] = 1, lift.hi[1] = 3, lift.hi[2] = 1;
  const Run carried = fall({}, 4, nullptr, high, {lift});
  CHECK(carried.fell);
  CHECK_MSG(carried.low > 2.9,
            "the body fell through its lift: its lowest " + std::to_string(carried.low));
}

TEST(a_body_on_a_lift_rides_it_down) {
  // Niclas, 2026-12-17 (e1m1): "the monster body is stuck midair when the elevator goes down". A
  // figure killed on a lift whose top is 3 m up lies on it as it goes down 2 m (at 2 m/s, then
  // still): the body ends on the lift's top at 1 m, not hung where it died.
  const float high[3] = {0, 3, 0};
  cl::LimpMover lift;
  lift.entity = 9;
  lift.lo[0] = -1, lift.lo[1] = 2.8, lift.lo[2] = -1;
  lift.hi[0] = 1, lift.hi[1] = 3, lift.hi[2] = 1;
  const Run rode = fall({}, 4, nullptr, high, {lift}, 2, 1);
  CHECK(rode.fell);
  CHECK_MSG(rode.low > 0.9 && rode.low < 1.1,
            "the body did not ride its lift down to 1 m: its lowest " + std::to_string(rode.low));
}

TEST(a_body_that_lands_goes_still_soon_after_and_does_not_wobble_on) {
  // Niclas, 2026-12-07: the bodies stop moving soon after they hit the ground; a body is dense and
  // soft, so it lands dead (no bounce) and its flesh soaks up the fall.
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &bytes, &error));
  br::Map map;
  CHECK(br::read_bsp(bytes, &map, &error));
  br::BrushTracer brushes(map);
  const float middle[3] = {256 * 0.025f, 0, 192 * 0.025f};
  cl::LimpBlow shot;
  shot.dir[0] = 1;
  shot.at[1] = 1.0;
  shot.speed = 4;
  shot.reach = 2;
  cl::LimpBlow brush_shot = shot;
  brush_shot.at[0] = middle[0];
  brush_shot.at[2] = middle[2];
  const Run runs[4] = {fall({}, 5), fall({shot}, 5), fall({}, 5, &brushes, middle),
                       fall({brush_shot}, 5, &brushes, middle)};
  for (const Run& run : runs) {
    CHECK(run.landed_at > 0 && run.still_at > run.landed_at);
    // At the latest a second after it lands (the settle pass's cap), counted in 60 Hz frames.
    CHECK(run.still_at - run.landed_at < 1.0 + 1.5 / 60);
    CHECK(run.rise < 0.03);
  }
}

TEST(on_a_map_of_brushes_the_body_falls_onto_the_floor_and_not_through_it) {
  // The fixture's hall (version 38, the family whose maps hold brushes, not clip hulls): its floor
  // at height 0 under the middle of the room, 256 by 192 units into it.
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &bytes, &error));
  br::Map map;
  CHECK(br::read_bsp(bytes, &map, &error));
  br::BrushTracer brushes(map);
  const float middle[3] = {256 * 0.025f, 0, 192 * 0.025f};
  const Run run = fall({}, 4, &brushes, middle);
  CHECK(run.fell);
  CHECK(run.top < 0.7);
  CHECK(run.low > -0.05);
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

TEST(a_body_is_left_when_its_player_respawns_and_the_corpse_takes_it_over) {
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
  // First seen well into a death somewhere else: animated as the game has it.
  gr::MorphPose elsewhere = standing;
  elsewhere.position[0] = 3;
  cl::RagdollIn other = in;
  other.entity = 30;
  other.step = 5;
  other.pose = &elsewhere;
  CHECK(!cl::ragdoll_pose(nullptr, nullptr, r, world, other, 0.2, pose));
  // The corpse the game leaves where he lay (a new entity in his last death frame) takes his body
  // over, and lies limp in his place.
  other.entity = 31;
  other.pose = &standing;
  uint32_t drawn = 77;
  other.drawn = &drawn;
  CHECK(cl::ragdoll_pose(nullptr, nullptr, r, world, other, 0.2, pose));
  CHECK(cl::ragdoll_falling(r, 31) && drawn == 0);
  // The corpse no longer drawn (the game reused it): the body goes with it.
  cl::begin_ragdolls(r, 0.3);
  cl::begin_ragdolls(r, 0.3 + cl::kHandOverS + 0.1);
  CHECK(!cl::ragdoll_falling(r, 31));
}

TEST(a_body_pushed_along_the_floor_stops_on_it_rather_than_sliding_on) {
  // Pushed sideways as it dies: it lands and the floor drags it to a stop, on the point hull and
  // on a map of brushes alike.
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &bytes, &error));
  br::Map map;
  CHECK(br::read_bsp(bytes, &map, &error));
  br::BrushTracer brushes(map);
  const float middle[3] = {256 * 0.025f, 0, 192 * 0.025f};
  const double way[3] = {1, 0, 0}, at_hull[3] = {0, 1, 0}, at_brushes[3] = {6.4, 1, 4.8};
  using By = shooters_edge::effects::BloodBy;
  const cl::LimpBlow hull_blow = cl::round_blow(By::pellet, 6, at_hull, way, 0);
  const cl::LimpBlow brush_blow = cl::round_blow(By::pellet, 6, at_brushes, way, 0);
  const Run hull_2 = fall({hull_blow}, 2), hull_4 = fall({hull_blow}, 4);
  const Run brush_2 = fall({brush_blow}, 2, &brushes, middle);
  const Run brush_4 = fall({brush_blow}, 4, &brushes, middle);
  std::printf("  hull %.2f m then %.2f m; brushes %.2f m then %.2f m\n", hull_2.x, hull_4.x,
              brush_2.x - middle[0], brush_4.x - middle[0]);
  CHECK(hull_4.x - hull_2.x < 0.1);
  CHECK(brush_4.x - brush_2.x < 0.1);
  CHECK(hull_4.x < 2.0);
  CHECK(brush_4.low > -0.05);
}

namespace {

// The column figure as a figure worked out on the CPU (LimpPoints), standing at the origin on the
// hull's floor; its body's middle across after `seconds`, or NaN when it never fell.
double fall_points(bool own_speed, std::vector<cl::LimpBlow> blows, double seconds) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  const gr::MorphModel mesh = column_figure();
  std::vector<ge::core::Vec3> verts;
  for (size_t i = 0; i + 2 < mesh.positions[0].size(); i += 3)
    verts.push_back({mesh.positions[0][i], mesh.positions[0][i + 1], mesh.positions[0][i + 2]});
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = &hull;
  world.blows = blows;
  std::vector<ge::core::Vec3> out, normals;
  double x = 0;
  for (int n = 0; n <= int(seconds * 60); n++) {
    const double t = n / 60.0;
    cl::begin_ragdolls(r, t);
    cl::LimpPoints in;
    in.entity = 7;
    in.key = 1;
    in.step = 1;
    in.shape = &ge::ragdoll::biped();
    in.verts = verts;
    in.tris = mesh.indices;
    in.has_velocity = own_speed;
    in.velocity = {2, 0, 0};
    if (!cl::ragdoll_points(r, world, in, t, out, normals)) return std::nan("");
    CHECK(out.size() == verts.size() && normals.size() == verts.size());
    x = 0;
    for (const ge::core::Vec3& v : out) x += v.x;
    x /= double(out.size());
  }
  return x;
}

}  // namespace

TEST(a_figure_worked_out_each_frame_falls_with_the_games_own_speed) {
  // A blast just before its death on its far side, as the game's own speed already holds it.
  cl::LimpBlow blast;
  blast.at[0] = 1;
  blast.at[1] = 0.5;
  blast.speed = 9;
  blast.reach = 4;
  blast.blast = true;
  const double still = fall_points(false, {}, 2);
  const double own = fall_points(true, {blast}, 2);
  const double blown = fall_points(false, {blast}, 2);
  // Its bones rigid, the column topples over its feet rather than buckling: its middle ends up to
  // a quarter of its 1.4 m height away.
  CHECK(std::abs(still) < 0.4);
  CHECK(own > 0.5);     // carried along +x by the speed it was given
  CHECK(blown < -0.5);  // without one, the blast before its death throws it away from it
}

TEST(a_figure_worked_out_each_frame_is_dropped_when_it_lives_again) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  const gr::MorphModel mesh = column_figure();
  std::vector<ge::core::Vec3> verts;
  for (size_t i = 0; i + 2 < mesh.positions[0].size(); i += 3)
    verts.push_back({mesh.positions[0][i], mesh.positions[0][i + 1], mesh.positions[0][i + 2]});
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = &hull;
  std::vector<ge::core::Vec3> out, normals;
  cl::LimpPoints in;
  in.entity = 7;
  in.key = 1;
  in.shape = &ge::ragdoll::biped();
  in.verts = verts;
  in.tris = mesh.indices;
  cl::begin_ragdolls(r, 0);
  CHECK(!cl::ragdoll_points(r, world, in, 0, out, normals));  // alive: as animated
  in.step = 3;
  CHECK(!cl::ragdoll_points(r, world, in, 0, out, normals));  // seen first well into its death
  in.step = 1;
  CHECK(cl::ragdoll_points(r, world, in, 0, out, normals));
  cl::begin_ragdolls(r, 0.1);
  in.step = 3;
  CHECK(cl::ragdoll_points(r, world, in, 0.1, out, normals));  // still lying
  in.step = 0;
  cl::begin_ragdolls(r, 0.2);
  CHECK(!cl::ragdoll_points(r, world, in, 0.2, out, normals));  // respawned
  CHECK(!cl::ragdoll_falling(r, 7));
}

TEST(with_r_gore_a_bursting_body_tears_into_limp_pieces_drawn_whatever_its_entity_does) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  for (const bool gore : {false, true}) {
    gr::MorphModel mesh = column_figure();
    cl::Ragdolls r;
    gr::MorphPose standing, pose;
    cl::RagdollIn in;
    in.entity = 9;
    in.spare = 1;
    in.step = 1;
    in.shape = &ge::ragdoll::biped();
    in.mesh = &mesh;
    in.pose = &standing;
    cl::RagdollWorld world;
    world.hull = &hull;
    world.burst_damage = 40;
    world.gore = gore;
    cl::begin_ragdolls(r, 0);
    CHECK(cl::ragdoll_pose(nullptr, nullptr, r, world, in, 0, pose));
    cl::note_ragdoll_look(r, 9, gr::MorphDraw{});
    // A rocket at his chest once he lies: a body's worth of damage and more.
    const double chest[3] = {0, 0.3, 0.2};
    const std::vector<cl::LimpBlow> blows = {cl::blast_blow(chest, 1.0)};
    world.blows = blows;
    std::vector<gr::MorphDraw> draws;
    for (int n = 61; n <= 120; n++) {
      const double t = n / 60.0;
      cl::begin_ragdolls(r, t);
      draws.clear();
      if (n < 70) CHECK(cl::ragdoll_pose(nullptr, nullptr, r, world, in, t, pose));
      cl::step_gore(nullptr, nullptr, r, world, t, draws);
    }
    CHECK(!r.bursts.empty() && r.bursts.back().gore == gore);
    if (!gore) {
      CHECK(draws.empty());  // the game's pieces thrown, the body gone with its entity
      continue;
    }
    // Torn: more than one piece, each a body of its own, the torn-off ones on no entity, every one
    // drawn though the entity stopped drawing at once; pushed apart by the blast.
    CHECK(r.bodies.size() >= 2);
    CHECK(draws.size() == r.bodies.size());
    double spread = 0;
    for (const cl::Ragdoll& b : r.bodies) {
      CHECK(b.gore);
      const double d[3] = {b.body.at[0].x - r.bodies[0].body.at[0].x,
                           b.body.at[0].y - r.bodies[0].body.at[0].y,
                           b.body.at[0].z - r.bodies[0].body.at[0].z};
      spread = std::max(spread, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
    }
    for (size_t i = 1; i < r.bodies.size(); i++) CHECK(r.bodies[i].entity == 0);
    CHECK(spread > 0.3);
    // Kept a while, then gone with their spare frames.
    cl::begin_ragdolls(r, 1.0 + cl::kGoreKeepS + 1);
    CHECK(r.bodies.empty() && r.used[0] == 0);
  }
}

TEST(with_r_gore_a_figure_killed_outright_tears_from_the_pose_it_last_stood_in) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  for (const bool gore : {false, true}) {
    gr::MorphModel mesh = column_figure();
    cl::Ragdolls r;
    gr::MorphPose standing, pose;
    cl::RagdollIn in;
    in.entity = 9;
    in.modelindex = 3;
    in.spare = 1;
    in.step = 0;  // alive
    in.shape = &ge::ragdoll::biped();
    in.mesh = &mesh;
    in.pose = &standing;
    cl::RagdollWorld world;
    world.hull = &hull;
    world.gore = gore;
    for (int n = 0; n < 60; n++) {
      cl::begin_ragdolls(r, n / 60.0);
      CHECK(!cl::ragdoll_pose(nullptr, nullptr, r, world, in, n / 60.0, pose));  // as animated
      gr::MorphDraw look;
      look.figure = 7;  // a figure of the frame it was drawn in (r_living)
      cl::note_ragdoll_look(r, 9, look);
    }
    // A quad rocket at his chest: the entity turns its head (another model) the next frame.
    CHECK(cl::ragdoll_killed_outright(r, 9, 4) == gore);
    CHECK(!cl::ragdoll_killed_outright(r, 9, 3));  // still the figure: alive, or dying slowly
    const double chest[3] = {0, 1.2, 0.2};
    const std::vector<cl::LimpBlow> blows = {cl::blast_blow(chest, 0.99)};
    world.blows = blows;
    const std::vector<int> killed = {9};
    world.gore_kills = killed;
    std::vector<gr::MorphDraw> draws;
    for (int n = 60; n <= 90; n++) {
      const double t = n / 60.0;
      cl::begin_ragdolls(r, t);
      cl::burst_ragdolls_now(r, world, t);
      world.gore_kills = {};
      draws.clear();
      cl::step_gore(nullptr, nullptr, r, world, t, draws);
    }
    if (!gore) {
      CHECK(r.bodies.empty() && draws.empty());  // the game's own gibs
      continue;
    }
    // Torn from the standing pose into limp pieces, each drawn, the burst throwing blood only.
    CHECK(!r.bursts.empty() && r.bursts.back().gore);
    CHECK(r.bodies.size() >= 2);
    CHECK(draws.size() == r.bodies.size());
    for (const cl::Ragdoll& b : r.bodies) CHECK(b.gore);
    // Another body's number by now: a piece never wears it.
    for (const gr::MorphDraw& g : draws) CHECK(g.figure == -1);
  }
}

TEST(a_round_on_a_rails_line_is_a_beams_blow_along_it_and_no_other_is) {
  const double on[3] = {1, 1, 0.1}, off[3] = {1, 1, 2}, way[3] = {0, 0, 1};
  std::vector<cl::LimpBlow> blows = {
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 1, on, way, 2.0),
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 1, off, way, 2.0),
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 1, on, way, 5.0)};
  cl::SlugLine rail;  // fired along +x through the first
  rail.from[0] = -3, rail.from[1] = 1, rail.from[2] = 0;
  rail.to[0] = 6, rail.to[1] = 1, rail.to[2] = 0;
  rail.t = 2.0;
  const std::vector<cl::SlugLine> slugs = {rail};
  cl::mark_slug_blows(blows, slugs);
  CHECK(blows[0].beam && blows[0].dir[0] > 0.999 && blows[0].damage >= cl::kSlugDamage);
  CHECK(!blows[1].beam);  // off its line
  CHECK(!blows[2].beam);  // another moment
}

TEST(with_r_gore_a_figure_worked_out_each_frame_tears_into_pieces_drawn_from_their_points) {
  const sh::BoxHull floor = sh::make_box_hull({-4000, -4000, -400}, {4000, 4000, 0});
  const sh::Hull hull = floor.hull();
  const gr::MorphModel mesh = column_figure();
  std::vector<ge::core::Vec3> verts;
  for (size_t i = 0; i + 2 < mesh.positions[0].size(); i += 3)
    verts.push_back({mesh.positions[0][i], mesh.positions[0][i + 1], mesh.positions[0][i + 2]});
  cl::Ragdolls r;
  cl::RagdollWorld world;
  world.hull = &hull;
  std::vector<ge::core::Vec3> out, normals, caps;
  cl::LimpPoints in;
  in.entity = 0;  // a figure's numbers start at 0: its pieces are no entity's
  in.key = 1;
  in.step = 1;
  in.shape = &ge::ragdoll::biped();
  in.verts = verts;
  in.tris = mesh.indices;
  cl::begin_ragdolls(r, 0);
  CHECK(cl::ragdoll_points(r, world, in, 0, out, normals));
  CHECK(r.bodies.size() == 1 && r.bodies[0].shape == &ge::ragdoll::biped());
  // A rocket at its chest tears it apart: more pieces than a model has spare frames, if it likes.
  const double chest[3] = {0, 1.2, 0.2};
  const cl::LimpBlow blast = cl::blast_blow(chest, 0);
  const ge::ragdoll::Body whole = r.bodies[0].body;
  CHECK(!cl::tear_ragdoll(r, 0, blast, 200, 0));  // no model's frames to draw it in
  CHECK(cl::tear_points(r, 0, mesh.indices, blast, 200, 0));
  CHECK(r.bodies.size() >= 2);
  size_t capped = 0;
  for (int n = 1; n <= 30; n++) {
    const double t = n / 60.0;
    cl::begin_ragdolls(r, t);
    cl::step_gore_points(r, world, t, 64);
  }
  for (const cl::Ragdoll& b : r.bodies) {
    CHECK(b.gore && b.entity == -1 && b.cap_slot == ~0u);
    cl::gore_points(b, mesh.indices, out, normals, caps);
    CHECK(out.size() == verts.size() && normals.size() == verts.size());
    CHECK(caps.size() % 3 == 0);
    capped += caps.empty() ? 0 : 1;
    for (const ge::core::Vec3& p : out) CHECK(p.y > -0.05);  // on the floor, not through it
  }
  CHECK(capped >= 2);  // the opening on either side of a tear is closed
  CHECK(cl::gore_cap_layer(0) == 0 && cl::gore_cap_layer(14) == 3);
  // Its figure seen again (alive, or another death) never takes a piece over.
  in.step = 0;
  CHECK(!cl::ragdoll_points(r, world, in, 0.5, out, normals));
  CHECK(r.bodies.size() >= 2);
  // A piece is its own bones alone, fewer than the body's, and everything it keeps is among them;
  // one piece carries the head.
  int heads = 0;
  for (const cl::Ragdoll& b : r.bodies) {
    const ge::ragdoll::Body& body = b.body;
    CHECK(body.bones > 0 && body.bones < whole.bones);
    CHECK(body.points > 0 && body.points < whole.points);
    for (int32_t l = 0; l < body.links; l++)
      CHECK(body.link[size_t(l)].a < body.points && body.link[size_t(l)].b < body.points);
    for (int32_t k = 0; k < body.twists; k++)
      CHECK(body.twist[size_t(k)].parent < body.bones && body.twist[size_t(k)].child < body.bones);
    for (int32_t k = 0; k < body.ties; k++)
      CHECK(body.tie[size_t(k)].bone_a < body.bones && body.tie[size_t(k)].bone_b < body.bones);
    for (const ge::ragdoll::Bound& v : b.skin.verts)
      for (int32_t k = 0; k < v.count; k++) CHECK(v.bone[size_t(k)] < body.bones);
    CHECK(b.head < body.bones);
    heads += b.head >= 0 ? 1 : 0;
  }
  CHECK(heads == 1);
  // On the floor, each piece comes to rest, and is stepped no more.
  for (int n = 31; n <= 240; n++) {
    const double t = n / 60.0;
    cl::begin_ragdolls(r, t);
    cl::step_gore_points(r, world, t, 64);
  }
  for (const cl::Ragdoll& b : r.bodies) CHECK(b.body.asleep);
  // No more pieces than room for: the newest are kept.
  uint64_t newest = 0;
  for (const cl::Ragdoll& b : r.bodies) newest = std::max(newest, b.piece);
  cl::begin_ragdolls(r, 4.1);
  cl::step_gore_points(r, world, 4.1, 1);
  CHECK(r.bodies.size() == 1 && r.bodies[0].piece == newest);
}
