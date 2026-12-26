// Out of a pit a mover has flooded (bot/brain/way_flood.hpp): water over a dry map is told from the
// map's own, the nearest floor beside its top is swum to, and one behind a wall or far under it is
// not.
//
// ge:summary Tests the way out of a flooded pit: whose water it is, the shore, the keys
// ge:keywords test way_flood way_flooded way_flood_shore way_flood_out pit pool climb-out
// ge:skill shooterbots bots testing
#include "bot/brain/way_flood.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/way_through.hpp"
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

// Waste 3's pit: its water, drawn up at the brim and sunk till the pumps have run, is the way
// from one side to the other.
TEST(water_that_rises_to_the_brim_is_a_way_across_shut_till_then) {
  Pit pit(0);
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK(sb::parse_entity_text(
      "{ \"classname\" \"func_water\" \"model\" \"*1\" \"targetname\" \"t3\" \"spawnflags\" \"1\" "
      "\"angle\" \"-2\" }",
      blocks, error));
  sh::MapSpec spec;
  spec.models.resize(2);
  spec.models[1].mins = {-128, -128, -256};
  spec.models[1].maxs = {128, 128, -8};
  pit.view.models = {"", "world", "*1"};
  const int water = pit.bench.spawn_box({0, 0, -240}, {0, 0, 0}, {0, 0, 0}, sh::kSolidNot, 0);
  pit.bench.sv.edicts[static_cast<size_t>(water)].modelindex = 2;
  sh::MoveWorld world;
  const sh::BrushModel floor = pit.bench.data[0].model();
  sb::map_world(floor, world);
  sb::NavGraph& g = pit.nav.graph;
  g.nodes[0].origin = {144, 0, 24};
  g.nodes[1].origin = {-144, 0, 24};
  const auto across = [&] {
    ge::ai::Search search;
    sb::nav_reach(g, 0, search);
    return search.reached(1);
  };
  CHECK(!across());
  const auto floods = sb::map_nav_parts::flood_nodes(pit.view, spec, world, blocks, g);
  CHECK(floods.size() == 1 && floods[0].ent == water && floods[0].drawn_up);
  CHECK(across());
  for (const sb::NavLink& l : g.links) CHECK(l.mover == water);
  // A swimmer at its top knows where he is there, and one over the edge is on the floor.
  const int32_t afloat = sb::nav_nearest(g, {20, 10, -25});
  CHECK(afloat >= g.flood_first && g.nodes[static_cast<size_t>(afloat)].swim);
  CHECK(sb::nav_nearest(g, {20, 10, -200}) < 0);  // far under it
  // Water with no name never rises.
  CHECK(
      sb::parse_entity_text("{ \"classname\" \"func_water\" \"model\" \"*1\" \"spawnflags\" "
                            "\"1\" \"angle\" \"-2\" }",
                            blocks, error));
  CHECK(sb::map_nav_parts::flood_nodes(pit.view, spec, world, blocks, g).empty());
}

// Fact 1's pool of lava, let down by a button: none of the map's own contents, so its bed read as a
// floor and he walked it.
TEST(the_bed_of_a_pool_of_lava_that_sinks_is_shut_until_it_is_down) {
  Pit pit(0);
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  sh::Brush drop = lb::box({-128, -128, -256}, {128, 128, -8});
  drop.contents = sh::kContentsLava;
  const sh::ModelData data = sh::build_brush_model({drop});
  const auto pools = [&](const char* name) {
    const std::string text = std::string("{ \"classname\" \"func_water\" \"model\" \"*1\" ") +
                             name + " \"angle\" \"-2\" }";
    CHECK(sb::parse_entity_text(text.c_str(), blocks, error));
    sh::MapSpec spec;
    spec.models.resize(2);
    spec.models[1].hulls[0] = data.model().hulls[0];
    spec.models[1].mins = {-128, -128, -256};
    spec.models[1].maxs = {128, 128, -8};
    return sb::map_nav_parts::sinking_pools(pit.view, spec, nullptr, blocks, pit.nav.graph);
  };
  pit.view.models = {"", "world", "*1"};
  const int lava = pit.bench.spawn_box({0, 0, 0}, {-128, -128, -256}, {128, 128, -8}, sh::kSolidBsp,
                                       sh::kMovetypePush);
  pit.bench.ent(lava).modelindex = 2;
  const auto found = pools("\"targetname\" \"t77\"");
  CHECK(found.size() == 1 && found[0].ent == lava && found[0].sinks == 240);
  CHECK(found[0].nodes == (std::vector<int32_t>{2}));  // the pit's bed, not the floor round it
  CHECK(pools("").empty());  // nothing ever lets it down: harm like any other
}

// Fact 1 come back to: its pool lies at its bed and the killing field over it is gone, so neither
// box may be looked for where it is now; both go by the pool from there on.
TEST(a_pool_found_sunk_takes_its_box_and_its_killing_field_off_with_it) {
  Pit pit(0);
  sh::MapSpec spec;
  spec.entities =
      "{ \"classname\" \"func_water\" \"model\" \"*1\" \"targetname\" \"t77\" \"angle\" \"-2\" } "
      "{ \"classname\" \"trigger_hurt\" \"model\" \"*2\" \"targetname\" \"t77\" \"dmg\" \"200\" "
      "\"spawnflags\" \"2\" } "
      "{ \"classname\" \"trigger_relay\" \"target\" \"t77\" \"targetname\" \"t1\" }";
  spec.models.resize(3);
  spec.models[1].mins = {-128, -128, -256};
  spec.models[1].maxs = {128, 128, -8};
  spec.models[2].mins = {-128, -128, 0};
  spec.models[2].maxs = {128, 128, 8};
  pit.view.models = {"", "world", "*1"};
  const int lava = pit.bench.spawn_box({0, 0, -240}, {-128, -128, -256}, {128, 128, -8},
                                       sh::kSolidBsp, sh::kMovetypePush);
  pit.bench.ent(lava).modelindex = 2;
  sb::MapNav::Flood pool;
  pool.ent = lava;
  pool.box = {spec.models[1].mins, spec.models[1].maxs};
  pool.sinks = 240;
  pit.nav.floods = {pool};
  pit.nav.graph.hurt_boxes = {{spec.models[2].mins, spec.models[2].maxs}, pool.box};
  const auto f = std::make_unique<sb::Fighter>();
  sb::way_init(pit.way, *f, pit.nav, sb::BotView(pit.view), spec);
  CHECK(pit.way.fields == (std::vector<int32_t>{lava, lava}));
  CHECK(pit.way.field_boxes == (std::vector<int32_t>{1, 0}));
}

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
