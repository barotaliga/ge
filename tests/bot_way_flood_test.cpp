// Out of a pit a mover has flooded (bot/brain/way_flood.hpp): water over a dry map is told from the
// map's own, the nearest floor beside its top is swum to, and one behind a wall or far under it is
// not.
//
// ge:summary Tests the way out of a flooded pit: whose water it is, the shore, the keys
// ge:keywords test way_flood way_flooded way_flood_shore way_flood_out pit pool climb-out
// ge:skill shooterbots bots testing
#include "bot/brain/way_flood.hpp"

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

// A pit 256 across and 256 deep in a floor at 0, him in the middle of it at `z`, up to the eyes in
// a mover's water; the floor's nodes 64 back from its east rim and 160 back from its west one.
struct Pit {
  lb::Bench bench;
  View view{bench.sv};
  sb::MapNav nav;
  sb::WayThrough way;
  explicit Pit(float z, bool east_walled = false) {
    std::vector<sh::Brush> solids{
        lb::box({-512, -512, -320}, {512, 512, -256}), lb::box({-512, -512, -256}, {-128, 512, 0}),
        lb::box({128, -512, -256}, {512, 512, 0}), lb::box({-128, -512, -256}, {128, -128, 0}),
        lb::box({-128, 128, -256}, {128, 512, 0})};
    if (east_walled) solids.push_back(lb::box({128, -512, 0}, {144, 512, 256}));
    bench.start(solids);
    view.world.entities.resize(2);
    view.world.entities[1].origin = {0, 0, z};
    view.world.entities[1].waterlevel = 3;
    nav.graph.nodes.resize(3);
    nav.graph.nodes[0].origin = {192, 0, 24};
    nav.graph.nodes[1].origin = {-288, 0, 24};
    nav.graph.nodes[2].origin = {0, 0, -232};  // the pit's bed
    way.kind = sb::WayKind::explore;
  }
  int32_t shore() const {
    return sb::way_flood_shore(nav.graph, sb::BotView(view), 1, view.world.entities[1].origin);
  }
};

}  // namespace

TEST(water_over_a_dry_map_is_a_movers) {
  Pit pit(0);
  CHECK(sb::way_flooded(sb::BotView(pit.view), 1));
  pit.view.world.entities[1].waterlevel = 1;  // on his feet in it
  CHECK(!sb::way_flooded(sb::BotView(pit.view), 1));
}

TEST(the_nearest_floor_beside_the_waters_top_is_the_shore) {
  CHECK(Pit(0).shore() == 0);
  CHECK(Pit(0, true).shore() == 1);  // the near one is behind a wall
  CHECK(Pit(-100).shore() == -1);    // still too deep for either
}

TEST(he_rises_then_swims_to_the_shore) {
  Pit deep(-100);
  sh::MoveCmd cmd;
  CHECK(sb::way_flood_out(deep.way, deep.nav, sb::BotView(deep.view), 1, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0 && cmd.forward == 0);
  Pit up(0, true);
  CHECK(sb::way_flood_out(up.way, up.nav, sb::BotView(up.view), 1, cmd));
  CHECK(cmd.forward > 0 && cmd.angles.y > 179 && cmd.angles.y < 181);
  up.way.kind = sb::WayKind::button;  // something to do here: his route has the keys
  CHECK(!sb::way_flood_out(up.way, up.nav, sb::BotView(up.view), 1, cmd));
}
