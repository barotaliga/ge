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
