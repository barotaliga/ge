// Tests Shooter's Edge's fallen bodies (games/shooters_edge/client/figures/fallen.hpp) with a
// made-up man: he goes down and lies still, on the map's hull, its brushes, a lift going down and
// past an edge; a round and a blast send him their way; torn apart, all of him is still there; ten
// shot apart in five seconds all are; the corpse a game leaves of a player takes his body over.
//
// ge:summary Tests fallen.hpp: falls, lifts, edges, blows, bursts, ten gibbed, hand-over, drawing
// ge:keywords test ragdoll fallen v_ragdoll lay_down step_fallen burst_fallen meet_figure gib
// ge:keywords vanish crowd lift ledge death_steps cut_fallen carry_fallen mark_slug_blows
// ge:keywords fallen_in_sight
// ge:skill shooter
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/figures/fallen_shape.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace cl = shooters_edge::client;
namespace br = ge::bsp;
using ge::core::Vec3;

namespace {

// The lowest and highest any drawn vertex of `b` lies, and their number.
struct Extent {
  double low = 1e9, high = -1e9;
  size_t verts = 0;
};
Extent extent(const cl::Fallen& b) {
  cl::FallenShape shape;
  cl::FallenPose pose;
  cl::cut_fallen(b, shape);
  cl::carry_fallen(b, shape, pose);
  Extent e;
  const std::span<const uint32_t> tris = cl::skin_triangles(b, shape);
  for (const uint32_t v : tris) {
    const Vec3 at = cl::out_of_body(b, pose.at[v]);
    e.low = std::min(e.low, at.y), e.high = std::max(e.high, at.y);
  }
  e.verts = tris.size() + shape.stump_index.size();
  return e;
}

struct Film {
  cl::FallenBodies bodies;
  double t = 0;
  double still_at = -1;  // when the first body lay still
  // Drawn on for `seconds` at 60 frames a second, body `entity` its game's corpse still.
  template <class Each>
  void run(cl::FallenWorld& world, double seconds, Each&& each) {
    const double eye[3] = {0, 1, 0};
    const int frames = int(seconds * 60);
    for (int n = 0; n < frames; ++n) {
      t += 1.0 / 60;
      cl::begin_fallen(bodies, t);
      for (cl::Fallen& b : bodies.bodies) {
        if (!b.used || b.entity == 0) continue;
        cl::FallenFigure as;
        as.entity = b.entity;
        as.kin = b.kin;
        as.dead = true;
        for (int k = 0; k < 3; ++k) as.at[k] = b.entity_at[k];
        cl::meet_figure(bodies, as, t);
      }
      each(t);
      cl::step_fallen(bodies, world, eye, t);
      if (still_at < 0 && cl::fallen_speed(bodies.bodies[0]) <= 0) still_at = t;
    }
  }
  void run(cl::FallenWorld& world, double seconds) {
    run(world, seconds, [](double) {});
  }
};

int lying(const cl::FallenBodies& f) {
  return int(std::ranges::count_if(f.bodies, [](const cl::Fallen& b) { return b.used; }));
}

}  // namespace

TEST(a_man_shot_goes_down_and_lies_still_on_the_floor) {
  CHECK(ge::test::man().makeup != nullptr);
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  const double at[3] = {0, 1.0, 0}, way[3] = {1, 0, 0};
  const std::vector<cl::BodyBlow> blows{
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 6, at, way, 0)};
  Film film;
  world.blows = blows;
  CHECK(ge::test::drop_man(film.bodies, world, {0, 0.01, 0}, 0) == 0);
  film.run(world, 8);
  const Extent e = extent(film.bodies.bodies[0]);
  CHECK_MSG(e.high < 0.75, "his highest point " + std::to_string(e.high) + " m up");
  CHECK_MSG(e.low > -0.08, "his lowest " + std::to_string(e.low) + " m");
  CHECK_MSG(film.still_at > 0 && film.still_at < 7, "still at " + std::to_string(film.still_at));
}

TEST(on_a_map_of_brushes_he_lies_on_the_floor_and_not_in_it) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &bytes, &error));
  br::Map map;
  CHECK(br::read_bsp(bytes, &map, &error));
  br::BrushTracer brushes(map);
  cl::FallenWorld world;
  world.brushes = &brushes;
  Film film;
  // The hall's floor is at height 0, 256 by 192 units into it.
  CHECK(ge::test::drop_man(film.bodies, world, {256 * 0.025, 0.01, 192 * 0.025}, 0) == 0);
  film.run(world, 5);
  const Extent e = extent(film.bodies.bodies[0]);
  CHECK_MSG(e.high < 0.8 && e.low > -0.08, std::to_string(e.low) + ".." + std::to_string(e.high));
}

TEST(a_body_on_a_lift_rides_it_down) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  std::vector<cl::FallenMover> lift(1);
  lift[0].entity = 40;
  const auto put = [&](double top) {
    lift[0].lo[0] = lift[0].lo[2] = -2, lift[0].hi[0] = lift[0].hi[2] = 2;
    lift[0].lo[1] = top - 0.2, lift[0].hi[1] = top;
  };
  put(4);
  world.movers = lift;
  Film film;
  CHECK(ge::test::drop_man(film.bodies, world, {0, 4.01, 0}, 0) == 0);
  CHECK(film.bodies.bodies[0].mover == 40);
  film.run(world, 5, [&](double t) { put(4 - std::min(t, 2.0)); });
  const Extent e = extent(film.bodies.bodies[0]);
  CHECK_MSG(e.low > 1.9 && e.high < 2.9, std::to_string(e.low) + ".." + std::to_string(e.high));
}

TEST(one_who_dies_over_an_edge_goes_over_it) {
  const ge::test::Floor floor(0);
  cl::FallenWorld world;
  world.hull = &floor.hull;
  Film film;
  CHECK(ge::test::drop_man(film.bodies, world, {-0.3, 0.01, 0}, 0, 5, {3, 1, 0}) == 0);
  film.run(world, 2);
  CHECK(extent(film.bodies.bodies[0]).low < -1);
}

TEST(a_blast_throws_him_away_from_it) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  const double heart[3] = {-0.8, 0.3, 0};
  const std::vector<cl::BodyBlow> blows{cl::blast_blow(heart, 0)};
  world.blows = blows;
  Film film;
  CHECK(ge::test::drop_man(film.bodies, world, {0, 0.01, 0}, 0) == 0);
  film.run(world, 4);
  const double went = cl::fallen_middle(film.bodies.bodies[0]).x;
  CHECK_MSG(went > 0.5, "he went " + std::to_string(went) + " m");
}

TEST(torn_apart_he_is_in_pieces_and_all_of_him_is_still_there) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  Film film;
  const int32_t place = ge::test::drop_man(film.bodies, world, {0, 0.01, 0}, 0);
  CHECK(place == 0);
  const size_t whole = extent(film.bodies.bodies[0]).verts;
  cl::burst_fallen(film.bodies, world, place, 0);
  const cl::Fallen& b = film.bodies.bodies[0];
  int pieces = 0;
  for (int32_t p = 0; p < b.corpse.parts; ++p) pieces += b.corpse.island[size_t(p)] == p ? 1 : 0;
  CHECK_MSG(pieces >= 4, std::to_string(pieces) + " pieces");
  const Extent torn = extent(b);
  CHECK_MSG(torn.verts > whole, "the cuts add what is inside, and nothing of the skin goes");
  film.run(world, 6);
  const Extent e = extent(b);
  CHECK_MSG(e.low > -0.12 && e.high < 0.8, std::to_string(e.low) + ".." + std::to_string(e.high));
  CHECK(film.still_at > 0);
}

TEST(ten_gibbed_in_five_seconds_all_lie_there) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  Film film;
  for (int n = 0; n < 10; ++n) {
    const int32_t place = ge::test::drop_man(
        film.bodies, world, {(n % 5) * 1.5 - 3, 0.01, n < 5 ? 0.0 : 2.0}, film.t, 20 + n);
    CHECK(place >= 0);
    cl::burst_fallen(film.bodies, world, place, film.t);
    film.run(world, 0.5);
    CHECK_MSG(lying(film.bodies) == n + 1,
              std::to_string(lying(film.bodies)) + " lie there after " + std::to_string(n + 1));
  }
  film.run(world, 3);
  CHECK(lying(film.bodies) == 10);
  for (const cl::Fallen& b : film.bodies.bodies)
    if (b.used) CHECK(b.burst && extent(b).verts > 0);
}

TEST(a_player_alive_again_leaves_his_body_and_the_corpse_his_game_leaves_is_it) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  Film film;
  const int32_t place = ge::test::drop_man(film.bodies, world, {0, 0.01, 0}, 0, 9);
  film.run(world, 1);
  CHECK(cl::fallen_of(film.bodies, 9) == place);
  cl::FallenFigure alive;
  alive.entity = 9;
  alive.at[0] = 20;
  CHECK(cl::meet_figure(film.bodies, alive, film.t) < 0);
  CHECK(cl::fallen_of(film.bodies, 9) < 0 && lying(film.bodies) == 1);
  cl::FallenFigure corpse;
  corpse.entity = 31;
  corpse.dead = true;
  corpse.at[1] = 0.6;
  CHECK(cl::meet_figure(film.bodies, corpse, film.t) == place);
  CHECK(cl::fallen_of(film.bodies, 31) == place);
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

TEST(a_death_it_still_acts_in_counts_from_its_last_act_on) {
  // A last shot on the third frame of the first death: not dead until past it. The second death,
  // and another figure's with the same frames, count from their first.
  const std::vector<std::string> names = {"stand1",   "death101", "death102", "death103",
                                          "death104", "death105", "death201", "death202"};
  const cl::DyingAct acts[] = {{"a.md2", 1, 3}};
  CHECK((cl::death_steps(names, "a.md2", acts) == std::vector<uint8_t>{0, 0, 0, 0, 1, 2, 1, 2}));
  CHECK((cl::death_steps(names, "b.md2", acts) == std::vector<uint8_t>{0, 1, 2, 3, 4, 5, 1, 2}));
}

TEST(a_round_on_a_rails_line_is_a_beams_blow_along_it_and_no_other_is) {
  const double on[3] = {1, 1, 0.1}, off[3] = {1, 1, 2}, way[3] = {0, 0, 1};
  std::vector<cl::BodyBlow> blows = {
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 1, on, way, 2.0),
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 1, off, way, 2.0),
      cl::round_blow(shooters_edge::effects::BloodBy::pellet, 1, on, way, 5.0)};
  cl::SlugLine rail;  // fired along +x through the first
  rail.from[0] = -3, rail.from[1] = 1;
  rail.to[0] = 6, rail.to[1] = 1;
  rail.t = 2.0;
  cl::mark_slug_blows(blows, std::vector<cl::SlugLine>{rail});
  CHECK(blows[0].kind == ge::ragdoll::Blow::beam && blows[0].dir[0] > 0.999);
  CHECK(blows[0].damage >= cl::kSlugDamage);
  CHECK(blows[1].kind != ge::ragdoll::Blow::beam);  // off its line
  CHECK(blows[2].kind != ge::ragdoll::Blow::beam);  // another moment
}

// Two rooms that do not see each other, a wall between them at x = 0.
TEST(a_body_is_in_sight_from_the_room_it_lies_in) {
  br::Map map;
  map.planes.push_back({});
  map.planes[0].n[0] = 1;
  map.nodes.push_back({});
  map.nodes[0].child[0] = -1, map.nodes[0].child[1] = -2;
  map.leaves.resize(2);
  map.leaves[0].cluster = 0, map.leaves[1].cluster = 1;
  map.clusters = 2;
  map.row_bytes = 1;
  map.pvs = {1, 2};
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  cl::FallenBodies bodies;
  CHECK(ge::test::drop_man(bodies, world, {5, 0.01, 0}, 0) == 0);
  CHECK(ge::test::drop_man(bodies, world, {0.2, 0.01, 0}, 0) == 1);  // on the threshold
  const std::vector<uint8_t> right{1}, left{2};
  CHECK(cl::fallen_in_sight(bodies.bodies[0], map, right));
  CHECK(!cl::fallen_in_sight(bodies.bodies[0], map, left));
  CHECK(cl::fallen_in_sight(bodies.bodies[1], map, right));
  CHECK(cl::fallen_in_sight(bodies.bodies[1], map, left));
  map.pvs.clear();
  CHECK(cl::fallen_in_sight(bodies.bodies[0], map, left));
}
