// What a map keeps out of a bot's plain walks: a hole in a floor hardly wider than he is, and a
// door that opens only from its other side.
//
// ge:summary Tests the drop down a narrow hole in a floor, one-way doors
// ge:keywords test floor_slits narrow-hole one_way_links one-way-door
// ge:skill shooterbots testing
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "check.hpp"
#include "shooter/map_spec.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/nav.hpp"

namespace {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

}  // namespace

// q3dm13's red armour lies in a pocket under a floor, the only way in a hole 36 units wide.
TEST(a_hole_hardly_wider_than_a_player_leads_down_to_what_nothing_else_does) {
  const auto holes = [](float half) {
    const std::vector<sh::Brush> brushes = {
        lb::box({-512, -512, -320}, {512, 512, -256}),  // the pocket's floor
        lb::box({-544, -512, -320}, {-512, 512, 256}),  // a wall, for the map's height
        lb::box({-512, -512, -64}, {512, 9 - half, 0}),
        lb::box({-512, 9 + half, -64}, {512, 512, 0}),
        lb::box({-512, 9 - half, -64}, {9 - half, 9 + half, 0}),
        lb::box({9 + half, 9 - half, -64}, {512, 9 + half, 0})};
    const sh::ModelData map = sh::build_brush_model(brushes);
    const sh::BrushModel model = map.model();
    sh::MoveWorld world;
    sb::map_world(model, world);
    sb::NavGraph g;
    sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
    std::vector<uint8_t> main(g.nodes.size(), 0);
    for (size_t n = 0; n < main.size(); n++) main[n] = g.nodes[n].origin.z > 0 ? 1 : 0;
    const std::vector<uint8_t> harm(g.nodes.size(), 0);
    const std::vector<sb::NavExtraLink> out = sb::map_nav_parts::floor_slits(g, world, main, harm);
    for (const sb::NavExtraLink& l : out)
      CHECK(g.nodes[static_cast<size_t>(l.from)].origin.z > 0 &&
            g.nodes[static_cast<size_t>(l.to)].origin.z < -200);
    return out.size();
  };
  CHECK(holes(18) > 0);
  CHECK(holes(12) == 0);  // narrower than he is
  CHECK(holes(64) == 0);  // wide: the graph's own drops are down it
}

// q3dm7's door by the hall of the red armour: a trigger in the hall opens it for four seconds, and
// nothing opens it from outside.
TEST(a_door_only_its_far_side_opens_is_no_way_in) {
  sh::MapSpec spec;
  spec.models.resize(4);
  spec.models[1].mins = {-32, -6, 0};  // the door, across the way along y
  spec.models[1].maxs = {32, 6, 100};
  spec.models[2].mins = {-64, 40, 0};  // the trigger in the hall
  spec.models[2].maxs = {64, 200, 100};
  spec.models[3].mins = {-64, -200, 0};  // one outside
  spec.models[3].maxs = {64, -40, 100};
  sb::NavGraph g;
  g.nodes.resize(3);  // outside, in the doorway, in the hall
  g.nodes[0].origin = {0, -32, 24};
  g.nodes[1].origin = {0, 0, 24};
  g.nodes[2].origin = {0, 32, 24};
  g.links.resize(4);
  const int32_t to[4] = {1, 0, 2, 1};
  for (size_t k = 0; k < g.links.size(); k++) {
    g.links[k].to = to[k];
    g.links[k].mover = 7;
  }
  g.nodes[0].first_link = 0, g.nodes[0].links = 1;
  g.nodes[1].first_link = 1, g.nodes[1].links = 2;
  g.nodes[2].first_link = 3, g.nodes[2].links = 1;
  sb::NavMover door;
  door.ent = 7;
  door.absmin = {-33, -7, -1};  // as the server links it: a unit wider
  door.absmax = {33, 7, 101};
  g.movers = {door};
  const auto shut = [&](const std::string& more, const std::string& keys = "") {
    std::vector<sb::EntityBlock> blocks;
    std::string error;
    const std::string text =
        "{\"classname\" \"func_door\" \"model\" \"*1\" \"targetname\" \"t1\" " + keys +
        "}{\"classname\" \"trigger_multiple\" \"model\" \"*2\" \"target\" \"t1\"}" + more;
    CHECK_MSG(sb::parse_entity_text(text.c_str(), blocks, error), error);
    return sb::map_nav_parts::one_way_links(g, spec, blocks);
  };
  const std::vector<sb::NavExtraLink> in = shut("");
  CHECK(in.size() == 1 && in[0].from == 0 && in[0].to == 1);
  CHECK(shut("{\"classname\" \"trigger_multiple\" \"model\" \"*3\" \"target\" \"t1\"}").empty());
  CHECK(shut("{\"classname\" \"func_button\" \"model\" \"*3\" \"target\" \"t1\"}").empty());
  CHECK(shut("", "\"wait\" \"-1\"").empty());  // opened once it is a way for good
}
