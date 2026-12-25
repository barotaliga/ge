// Back the way he came (bot/brain/way_fallback.hpp): the newest place of his trail that no monster
// has a clear line to and that is a short walk off, not the one they look straight at and not one
// there is no way back to.
//
// ge:summary Tests the place he steps back to: out of the monsters' sight, near, and reachable
// ge:keywords test way_fall_back fall_back_place trail corner retreat
// ge:skill shooterbots bots testing
#include "bot/brain/way_fallback.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// He came north through a door in the wall at y = 0 and stands beyond it at (0, 300); the trail:
// behind the wall to the side of the door, in the door, and on this side of it.
struct Rooms {
  lb::Bench bench;
  sb::NavGraph g;
  std::vector<int32_t> trail{0, 1, 2};
  Rooms() {
    bench.start({lb::box({-1024, -1024, -64}, {1024, 1024, 0}),
                 lb::box({-1024, -8, 0}, {-48, 8, 256}), lb::box({48, -8, 0}, {1024, 8, 256})});
    for (const sh::Vec3f at : {sh::Vec3f{-160, -100, 24}, {0, 0, 24}, {0, 160, 24}}) {
      sb::NavNode n;
      n.origin = at;
      g.nodes.push_back(n);
    }
  }
  int32_t place(std::vector<sh::Vec3f> foes, double cost = 1) {
    View v(bench.sv);
    return sb::fall_back_place(g, sb::BotView(v), trail, {0, 300, 24}, foes,
                               [cost](int32_t) { return cost; });
  }
};

}  // namespace

TEST(he_steps_back_round_the_door_out_of_their_sight) {
  Rooms r;
  CHECK(r.place({{0, 700, 46}}) == 0);  // it sees the door and the floor before it
}

TEST(no_further_back_than_he_must) {
  Rooms r;
  CHECK(r.place({{900, -20, 46}}) == 2);  // it stands behind the wall: this side of it will do
}

TEST(a_place_with_no_short_way_back_is_none) {
  Rooms r;
  CHECK(r.place({{0, 700, 46}}, 30) == -1);
}

// ware1's tracks: a walk of 100, then a jump over a pit that kills.
TEST(a_jump_over_a_pit_that_kills_is_found_on_the_way_when_it_is_near) {
  sb::NavGraph g;
  const std::vector<sh::Vec3f> at{{0, 0, 24}, {100, 0, 24}, {260, 0, 24}};
  for (size_t i = 0; i < at.size(); i++) {
    sb::NavNode n;
    n.origin = at[i];
    n.first_link = static_cast<int32_t>(g.links.size());
    if (i + 1 < at.size()) {
      sb::NavLink l;
      l.to = static_cast<int32_t>(i + 1);
      l.kind = i == 1 ? sb::NavKind::jump : sb::NavKind::walk;
      g.links.push_back(l);
      n.links = 1;
    }
    g.nodes.push_back(n);
  }
  g.harm.assign(at.size(), 0);
  g.set.spacing = 32;
  g.cols = g.rows = 1;
  g.col_first = {0};
  g.col_n = {0};
  const std::vector<int32_t> path{0, 1, 2};
  CHECK(sb::harm_leap(g, path, 400) == -1);  // a gap over a floor
  sb::NavBox pit;
  pit.mins = {140, -200, -300};
  pit.maxs = {220, 200, -200};
  g.hurt_boxes.push_back(pit);
  CHECK(sb::harm_leap(g, path, 400) == 1);
  CHECK(sb::harm_leap(g, path, 50) == -1);  // too far off to think of yet
}
