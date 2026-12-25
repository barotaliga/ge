// The way out of a moving wall's hall (bot/brain/way_refuge.hpp): with the wall coming he goes for
// the room beside its course, never to one past it; a wall that goes away, or hurts nobody, leaves
// him to his plan.
//
// ge:summary Leaving the hall a wall comes down
// ge:keywords way_refuge refuge crusher train test
// ge:skill shooterbots bots testing
#include "bot/brain/way_refuge.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// A hall along y with him at its middle, node 0; a side room behind the wall (2, by 1), one on
// ahead of him (4, by 3).
struct Hall {
  lb::Bench bench;
  std::unique_ptr<View> view;
  sb::NavGraph g;
  int wall = 0;
  Hall() {
    bench.start({lb::box({-1024, -1024, -64}, {1024, 1024, 0})});
    wall = sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    bench.sv.edicts[1].origin = {0, 0, 24};
    for (const sh::Vec3f at :
         {sh::Vec3f{0, 0, 24}, sh::Vec3f{0, -300, 24}, sh::Vec3f{150, -300, 24},
          sh::Vec3f{0, 400, 24}, sh::Vec3f{150, 400, 24}}) {
      sb::NavNode n;
      n.origin = at;
      g.nodes.push_back(n);
    }
    g.movers.emplace_back();
    g.movers[0].ent = wall;
    g.movers[0].dmg = 1000;
  }
  int32_t refuge(float vy, float bottom = 0, float top = 128) {
    sh::Edict& e = bench.sv.edicts[static_cast<size_t>(wall)];
    e.absmin = {-64, -240, bottom};
    e.absmax = {64, -200, top};
    e.velocity = {0, vy, 0};
    const double cost[] = {0, 1, 1.5, 2, 2.5};
    const int32_t prev[] = {-1, 0, 1, 0, 3};
    return sb::way_refuge(
        g, sb::BotView(*view), 1, [&](int32_t n) { return cost[n]; },
        [&](int32_t n) { return prev[n]; });
  }
};

}  // namespace

TEST(a_wall_coming_down_his_hall_sends_him_to_the_room_ahead_beside_it) {
  Hall x;
  CHECK(x.refuge(50) == 4);  // not 2, nearer, past the wall
}

TEST(beside_its_way_he_waits_for_it_to_go_by) {
  Hall x;
  x.bench.sv.edicts[1].origin = {110, -220, 24};  // at the side room's door, the wall before it
  CHECK(x.refuge(50) >= 0);
  x.bench.sv.edicts[1].origin = {110, -400, 24};  // gone by
  CHECK(x.refuge(50) == -1);
}

TEST(a_wall_that_is_no_danger_leaves_him_to_his_plan) {
  Hall x;
  CHECK(x.refuge(-50) == -1);  // it goes away
  CHECK(x.refuge(0) == -1);    // it stands
  CHECK(x.refuge(5) == -1);    // a long way off yet
  x.g.movers[0].dmg = 2;
  CHECK(x.refuge(50) == -1);
}

TEST(a_ferry_whose_top_comes_in_at_his_feet_is_no_wall) {
  Hall x;
  CHECK(x.refuge(50, -17, 1) == -1);   // its top a unit over his floor, as the game links its box
  CHECK(x.refuge(50, -17, 16) == -1);  // a step
  CHECK(x.refuge(50, -17, 40) == 4);   // over what he steps up on
}

TEST(a_plan_goes_for_nothing_behind_the_wall_nor_steps_before_it) {
  Hall x;
  // 0 -> 1 past the wall, 1 -> 2 behind it, 4 -> 3 far ahead of it, 2 -> 0 (out, then before it).
  const int32_t ends[][2] = {{0, 1}, {1, 2}, {2, 0}, {4, 3}};
  const auto shut_of = [&](float vy) {
    x.refuge(vy);
    std::vector<int32_t> shut, from;
    sb::way_wall_links(x.g, sb::BotView(*x.view), shut, from);
    return shut;
  };
  for (const auto& e : ends) {
    sb::NavLink l;
    l.to = e[1];
    x.g.links.push_back(l);
  }
  const int32_t first[] = {0, 1, 2, 4, 3}, links[] = {1, 1, 1, 0, 1};
  for (size_t k = 0; k < x.g.nodes.size(); k++) {
    x.g.nodes[k].first_link = first[k];
    x.g.nodes[k].links = links[k];
  }
  CHECK((shut_of(50) == std::vector<int32_t>{0}));      // four seconds off node 0 yet
  CHECK((shut_of(100) == std::vector<int32_t>{0, 2}));  // two: not stepped before either
  CHECK(shut_of(0).empty());
  // Its own top (fact1's ram, ridden to the way out) is no place it runs him down.
  x.g.nodes[1].mover = x.wall;
  CHECK((shut_of(100) == std::vector<int32_t>{2}));
}
