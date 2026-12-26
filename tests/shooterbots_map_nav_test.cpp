// The crushers the nav avoids (bot/brain/map_nav.hpp `mark_crusher_harm`): a train that
// crushes and comes to rest for good pins whoever stands under it there, so the floor under that
// stop harms while its top stays the way on; one that only passes harms nothing. On e1m4 the
// crusher, shot down by two buttons, stays on its pit's floor and held a bot that cannot die
// there the rest of the map; e1m3's ceiling comes down and goes back up.
//
// ge:summary Tests for the crushers and killing triggers the nav avoids: the floor under a
// ge:summary crusher's last stop, a trigger_hurt pit, Dissolution of Eternity's plat
// ge:keywords test map_nav mark_crusher_harm crusher train dmg end_stop harm e1m4 e1m3
// ge:keywords mark_hurt_harm trigger_hurt rboss push_carries_into trigger_push cut_hurt_links
// ge:keywords pit-lip func_rotating wheel ladder ladder_climb_clear overhang boss2
// ge:keywords blade_sweep blade new_plat_ride func_new_plat dissolution
// ge:keywords sunk_step sunk_stair sinking-stair pillar e1m6 e1m3 wait-forever
// ge:keywords teleport_links leaps_into push_links updraft held_under fan-shaft hangar2
// ge:keywords clear_take_offs subway-tracks ware1 hung_bridge belt_car conveyor-belt
// ge:skill shooterbots testing
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/way_parts.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/hull.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"
#include "shooterbots/nav.hpp"

namespace {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

// The least a BotView reads.
struct TeleView {
  explicit TeleView(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// Node 0 on the pit's floor (origin 24 over it at 864), node 1 on the crusher's top where it
// rests (909), node 2 on the floor beside the pit.
sb::NavGraph pit() {
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {-250, 1600, 888};
  g.nodes[1].origin = {-250, 1600, 934};
  g.nodes[2].origin = {-100, 1600, 888};
  return g;
}

// A slab 28 high over the pit at 1317, its track down to 881 and back; `stays`: it stays at the
// bottom for good.
sb::NavMover crusher(bool stays) {
  sb::NavMover mv;
  mv.absmin = {-359, 1529, 1317};
  mv.absmax = {-153, 1743, 1345};
  mv.rest = {0, 0, 0};
  mv.stops = {{0, 0, 0}, {0, 0, -436}};
  mv.stop_wait_s = {0, 0};
  mv.dmg = 90;
  mv.end_stop = stays ? 1 : -1;
  return mv;
}

// A box of `contents` as a brush.
sh::Brush block_of(sh::Vec3f lo, sh::Vec3f hi, int contents) {
  sh::Brush b;
  b.contents = contents;
  b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
              {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
  return b;
}

// The links into and out of the floors marked `harm` cut, and with `walks` every jump and drop.
void cut_links(sb::NavGraph& g, const std::vector<uint8_t>& harm, bool walks) {
  std::vector<sb::NavLink> kept;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const int32_t first = static_cast<int32_t>(kept.size());
    for (int32_t k = 0; k < g.nodes[n].links; k++) {
      const sb::NavLink& l =
          g.links[static_cast<size_t>(g.nodes[n].first_link) + static_cast<size_t>(k)];
      if (!harm[n] && !harm[static_cast<size_t>(l.to)] && (!walks || l.kind == sb::NavKind::walk))
        kept.push_back(l);
    }
    g.nodes[n].first_link = first;
    g.nodes[n].links = static_cast<int32_t>(kept.size()) - first;
  }
  g.links = kept;
}

}  // namespace

TEST(the_floor_under_a_crusher_that_stays_down_harms_and_its_top_does_not) {
  const sb::NavGraph g = pit();
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  CHECK(sb::mark_crusher_harm(g, {crusher(true)}, harm) == 1);
  CHECK(harm[0] == 1);
  CHECK(harm[1] == 0);
  CHECK(harm[2] == 0);
}

TEST(a_crusher_that_moves_on_or_does_no_harm_marks_nothing) {
  const sb::NavGraph g = pit();
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  CHECK(sb::mark_crusher_harm(g, {crusher(false)}, harm) == 0);
  sb::NavMover soft = crusher(true);
  soft.dmg = 0;
  CHECK(sb::mark_crusher_harm(g, {soft}, harm) == 0);
  CHECK(harm[0] == 0 && harm[1] == 0 && harm[2] == 0);
}

// rboss's pit under its walkway (`trigger_hurt` *14: 10000 through any protection, 1040..1200 by
// -1536..-1408, 528..688, at a corridor's end): a node in it or at its edge harms, one well
// back or over it does not.
TEST(a_floor_node_in_or_at_the_edge_of_a_killing_trigger_harms_and_one_well_back_does_not) {
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {1149, -1437, 557};  // where the bot died
  g.nodes[1].origin = {1149, -1340, 557};  // the corridor well back from it
  g.nodes[2].origin = {1149, -1437, 820};  // well over its top
  g.nodes[3].origin = {1149, -1380, 557};  // at its edge, the floor sloping in
  const std::vector<sb::HurtBox> pits{{{1040, -1536, 528}, {1200, -1408, 688}}};
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  CHECK(sb::mark_hurt_harm(g, pits, harm) == 2);
  CHECK(harm[0] == 1);
  CHECK(harm[1] == 0);
  CHECK(harm[2] == 0);
  CHECK(harm[3] == 1);
  CHECK(sb::mark_hurt_harm(g, pits, harm) == 0);  // marked once
}

// rboss's currents: a `trigger_push` south (270) from -704 to -1408 ends at the pit's box, so it
// carries whoever steps in to his death; pushed north, or up, or with the pit off its line, it
// carries him into nothing.
// rboss's strip at the bottom of its pit (448..464): a node on the lip beside it (552, 9 units
// off its side) harms; one on a bridge high over it, or well back from the lip, does not.
TEST(a_node_on_a_killing_pits_lip_harms_and_one_on_a_bridge_over_it_does_not) {
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {-23, 880, 552};   // the lip
  g.nodes[1].origin = {-200, 880, 600};  // a bridge over the pit
  g.nodes[2].origin = {40, 880, 552};    // well back from the lip
  const std::vector<sb::HurtBox> strip{{{-368, 808, 448}, {-32, 984, 464}}};
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  CHECK(sb::mark_hurt_harm(g, strip, harm) == 1);
  CHECK(harm[0] == 1 && harm[1] == 0 && harm[2] == 0);
}

// rboss's grinder (`func_rotating` *27 turning from the start, 1840..2032 by 816..976, 368..528)
// over its pit's strip: a node standing on its top harms; one beside it, even close, does not.
TEST(a_node_on_a_turning_wheel_harms_and_one_beside_it_does_not) {
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {1928, 896, 552};   // on its top
  g.nodes[1].origin = {1928, 1000, 552};  // beside it
  const std::vector<sb::HurtBox> wheel{{{1840, 816, 368}, {2032, 976, 528}, false}};
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  CHECK(sb::mark_hurt_harm(g, wheel, harm) == 1);
  CHECK(harm[0] == 1 && harm[1] == 0);
}

TEST(a_push_that_runs_into_a_killing_box_kills_as_it_does) {
  const sb::HurtBox pit{{1040, -1536, 528}, {1200, -1408, 688}};
  const sb::HurtBox push{{1040, -1408, 528}, {1200, -704, 688}};
  CHECK(sb::push_carries_into(push, 270, pit));
  CHECK(!sb::push_carries_into(push, 90, pit));
  CHECK(!sb::push_carries_into(push, -1, pit));
  CHECK(!sb::push_carries_into(push, 45, pit));
  const sb::HurtBox aside{{1400, -1536, 528}, {1500, -1408, 688}};
  CHECK(!sb::push_carries_into(push, 270, aside));
}

// rboss's electric strip in a pit's floor (`trigger_hurt` *29, -368..-32 by 808..984, 448..464):
// the walk across it between floor nodes on either side is cut; the walk beside it, and a jump
// over it, stay.
TEST(a_walk_across_a_killing_strip_is_cut_and_one_beside_it_stays) {
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {-200, 720, 472};
  g.nodes[1].origin = {-200, 1072, 472};
  g.nodes[2].origin = {-500, 720, 472};
  g.nodes[3].origin = {-200, 1072, 560};
  sb::NavLink across{}, beside{}, over{};
  across.to = 1;
  across.kind = sb::NavKind::walk;
  beside.to = 2;
  beside.kind = sb::NavKind::walk;
  over.to = 3;  // its line at its top, 560: over the strip
  over.kind = sb::NavKind::jump;
  g.links = {across, beside, over};
  g.nodes[0].first_link = 0;
  g.nodes[0].links = 3;
  const std::vector<sb::HurtBox> strip{{{-368, 808, 448}, {-32, 984, 464}}};
  CHECK(sb::cut_hurt_links(g, strip) == 1);
  CHECK(g.nodes[0].links == 2);
  CHECK(g.links[0].to == 2);
  CHECK(g.links[1].to == 3);
  CHECK(sb::cut_hurt_links(g, {}) == 0);
  // The pit's floor round the strip, 60 off it at its own height, harms too; a floor at the lip's
  // height as far off does not.
  sb::NavGraph ring;
  ring.nodes.resize(2);
  ring.nodes[0].origin = {-200, 748, 504};
  ring.nodes[1].origin = {-200, 748, 616};
  std::vector<uint8_t> harm(2, 0);
  CHECK(sb::mark_hurt_harm(ring, strip, harm) == 1);
  CHECK(harm[0] == 1 && harm[1] == 0);
  // A drop from the lip over the strip to the pit's floor past it falls through the strip.
  sb::NavGraph pit;
  pit.nodes.resize(2);
  pit.nodes[0].origin = {-200, 700, 616};
  pit.nodes[1].origin = {-200, 1072, 472};
  sb::NavLink drop{};
  drop.to = 1;
  drop.kind = sb::NavKind::drop;
  pit.links = {drop};
  pit.nodes[0].links = 1;
  CHECK(sb::cut_hurt_links(pit, strip) == 1);
  // A drop off the lip to the pit's floor short of the strip lands in it: the fall carries on.
  pit.nodes[0].origin = {-200, 690, 624};
  pit.nodes[1].origin = {-200, 760, 472};
  pit.links = {drop};
  pit.nodes[0].links = 1;
  CHECK(sb::cut_hurt_links(pit, strip) == 1);
  // A jump over the strip's hall down to a floor under the strip comes down through it.
  pit.nodes[0].origin = {-200, 1400, 1100};
  pit.nodes[1].origin = {-200, 900, 200};
  sb::NavLink jump = drop;
  jump.kind = sb::NavKind::jump;
  pit.links = {jump};
  pit.nodes[0].links = 1;
  CHECK(sb::cut_hurt_links(pit, strip) == 1);
  pit.nodes[1].origin = {-200, 1300, 200};
  pit.links = {jump};
  pit.nodes[0].links = 1;
  CHECK(sb::cut_hurt_links(pit, strip) == 0);
  // Away from it, it does not.
  pit.nodes[0].origin = {-200, 690, 624};
  pit.nodes[1].origin = {-200, 620, 472};
  pit.links = {drop};
  pit.nodes[0].links = 1;
  CHECK(sb::cut_hurt_links(pit, strip) == 0);
}

// Dissolution of Eternity's plat ridden by touch (`new_plat_ride`): one resting at the bottom
// travels its height's size, its built height less 8 with none; one resting at the top, its other
// modes, and one with a name (no touch till a use that moves nothing) are no plat to the nav.
TEST(a_dissolution_plat_rides_its_heights_size_and_its_other_modes_do_not) {
  CHECK(sb::new_plat_ride("func_new_plat", "16", "-448", nullptr, 462) == 448);  // r1m7's shaft
  CHECK(sb::new_plat_ride("func_new_plat", "16", "149", nullptr, 166) == 0);     // r2m5's pillar
  CHECK(sb::new_plat_ride("func_new_plat", "48", nullptr, nullptr, 118) == 110);
  CHECK(sb::new_plat_ride("func_new_plat", "112", "-130", nullptr, 139) == 130);
  CHECK(sb::new_plat_ride("func_new_plat", "18", "296", nullptr, 310) == 0);  // the toggle
  CHECK(sb::new_plat_ride("func_new_plat", "4", "200", nullptr, 14) == 0);    // the elevator
  CHECK(sb::new_plat_ride("func_new_plat", "0", "200", nullptr, 14) == 0);    // never moves
  CHECK(sb::new_plat_ride("func_new_plat", "16", "-128", "steak", 30) == 0);  // r2m6's
  CHECK(sb::new_plat_ride("func_plat", "16", "-128", nullptr, 30) == 0);
}

// A ladder 4 deep on a wall's face at x 64, 256 high, climbed facing +x from a foot on the floor;
// a ledge out over its front at 150..170 (boss2's pit shaft, 3 units in from the wall below it)
// stops the climber's head: no ladder link from that foot.
TEST(a_ladder_under_an_overhang_is_not_climbed_and_one_clear_to_its_top_is) {
  namespace lb = ge::test::loop;
  const std::vector<ge::shooter::Brush> open = {lb::box({-512, -512, -64}, {512, 512, 0}),
                                                lb::box({64, -512, 0}, {512, 512, 400}),
                                                lb::box({60, -32, 0}, {64, 32, 256})};
  std::vector<ge::shooter::Brush> under = open;
  under.push_back(lb::box({56, -64, 150}, {64, 64, 170}));
  lb::Bench clear, shut;
  clear.start(open);
  shut.start(under);
  const ge::shooter::Vec3f foot{20, 0, 24};
  CHECK_MSG(sb::ladder_climb_clear(clear.sv, {60, -32, 0}, {64, 32, 256}, foot, 0.f),
            "a ladder clear to its top reads as blocked: read ladder_climb_clear in map_nav.cpp");
  CHECK_MSG(!sb::ladder_climb_clear(shut.sv, {60, -32, 0}, {64, 32, 256}, foot, 0.f),
            "a ladder under a ledge reads as clear: the climber's box is no longer swept up its "
            "face (ladder_climb_clear in map_nav.cpp)");
}

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "world"}, sounds{""};
  std::string map_name = "test";
};

}  // namespace

// mine3's ladder out of the water: a leaf that turns lies shut over it. The climb is kept apart
// with the leaf's door, for when it has turned; under anything else that is shut there is none.
TEST(a_climb_under_a_turning_leaf_waits_for_the_leaf) {
  namespace lb = ge::test::loop;
  constexpr int kLadder = 0x20000000;
  ge::brush::BrushWorld world;
  world.models.resize(1);
  const auto add = [&](sh::Vec3f lo, sh::Vec3f hi, int contents) {
    const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
    world.models[0].push_back(ge::brush::box_brush(a, b, contents, "world/wall"));
  };
  add({-512, -512, -64}, {512, 512, 0}, 1);
  add({64, -512, 0}, {512, 512, 256}, 1);
  add({60, -32, 0}, {64, 32, 256}, kLadder);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::brush::write_brush_world(world, &bytes, &error), error);
  ge::brush::Map map;
  CHECK_MSG(ge::brush::read_bsp(bytes, &map, &error), error);

  lb::Bench bench;
  bench.start({lb::box({-512, -512, -64}, {512, 512, 0}), lb::box({64, -512, 0}, {512, 512, 256})},
              {{lb::box({-40, -40, 180}, {60, 40, 190})}});
  const int leaf = sh::spawn_edict(bench.sv);
  sh::Edict& d = bench.ent(leaf);
  d.solid = sh::kSolidBsp;
  d.movetype = sh::kMovetypePush;
  d.modelindex = 2;
  sh::set_size(bench.sv, leaf, {-40, -40, 180}, {60, 40, 190});
  sh::set_origin(bench.sv, leaf, {0, 0, 0});
  View view(bench.sv);
  view.models.push_back("*1");

  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {20, 0, 24};
  g.nodes[1].origin = {96, 0, 280};
  const auto climbs = [&](const char* classname, std::vector<sb::MapNav::LidClimb>& lids) {
    std::vector<sb::EntityBlock> blocks(1);
    blocks[0].pairs = {{"classname", classname}, {"model", "*1"}, {"targetname", "lever"}};
    std::vector<int32_t> doors;
    return sb::map_nav_parts::ladder_links(sb::BotView(view), g, map, blocks, doors, lids);
  };
  std::vector<sb::MapNav::LidClimb> lids;
  CHECK(climbs("func_door_rotating", lids).empty());
  CHECK_MSG(lids.size() == 1, "the climb under the leaf is lost: " + std::to_string(lids.size()));
  if (lids.size() == 1)
    CHECK(lids[0].door == leaf && lids[0].link.from == 0 && lids[0].link.to == 1 &&
          lids[0].link.ladder);
  lids.clear();
  CHECK(climbs("func_wall", lids).empty() && lids.empty());
  // Out of the way, it is a climb like any other.
  sh::set_origin(bench.sv, leaf, {-300, 0, 0});
  CHECK(climbs("func_door_rotating", lids).size() == 1 && lids.empty());
}

// A ladder that begins in mid water, its foot far over the pool's floor: nobody stands beside it,
// so it is climbed from the water, from the highest place beside it.
TEST(a_ladder_that_begins_in_mid_water_is_climbed_by_a_swimmer) {
  namespace lb = ge::test::loop;
  constexpr int kLadder = 0x20000000;
  ge::brush::BrushWorld world;
  world.models.resize(1);
  const float a[3] = {60, -32, -200}, b[3] = {64, 32, 256};
  world.models[0].push_back(ge::brush::box_brush(a, b, kLadder, "world/wall"));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::brush::write_brush_world(world, &bytes, &error), error);
  ge::brush::Map map;
  CHECK_MSG(ge::brush::read_bsp(bytes, &map, &error), error);
  lb::Bench bench;
  bench.start(
      {lb::box({-512, -512, -464}, {512, 512, -400}), lb::box({64, -512, -400}, {512, 512, 256})});
  View view(bench.sv);
  sb::NavGraph g;
  g.nodes.resize(4);
  g.nodes[0].origin = {20, 0, -376};  // the floor, too far under its foot
  g.nodes[1].origin = {30, 0, -48};
  g.nodes[2].origin = {30, 0, -16};
  g.nodes[1].swim = g.nodes[2].swim = true;
  g.nodes[3].origin = {96, 0, 280};
  std::vector<int32_t> doors;
  std::vector<sb::MapNav::LidClimb> lids;
  const std::vector<sb::NavExtraLink> up =
      sb::map_nav_parts::ladder_links(sb::BotView(view), g, map, {}, doors, lids, true);
  CHECK_MSG(up.size() == 1, "climbs out of the water: " + std::to_string(up.size()));
  if (up.size() == 1) CHECK(up[0].from == 2 && up[0].to == 3 && up[0].ladder);
}

// Walls that stand for good in a version 46 map, func_static and a wall only explosives
// break, are walls to the nav; dynamite's objective stays a way on, and a named one is the way's.
TEST(a_wall_for_good_is_told_from_a_way_that_opens) {
  const auto wall = [](std::vector<std::pair<std::string, std::string>> pairs, bool v46) {
    sb::EntityBlock b;
    b.pairs = std::move(pairs);
    return sb::map_nav_parts::plain_wall(b, v46);
  };
  CHECK(wall({{"classname", "func_wall"}}, false));
  CHECK(!wall({{"classname", "func_wall"}, {"targetname", "t1"}}, false));
  CHECK(wall({{"classname", "func_static"}}, true));
  CHECK(!wall({{"classname", "func_static"}, {"targetname", "t1"}}, true));
  CHECK(!wall({{"classname", "func_static"}}, false));
  CHECK(wall({{"classname", "func_explosive"}, {"spawnflags", "32"}}, true));
  CHECK(!wall({{"classname", "func_explosive"}, {"spawnflags", "96"}}, true));
  CHECK(!wall({{"classname", "func_explosive"}}, true));
  CHECK(!wall({{"classname", "func_explosive"}, {"spawnflags", "32"}}, false));
}

// A version 46 map's ladder is told by a surface flag on its side; the contents bit that means a
// ladder in a version 38 one only lets light through there, so a grate with it is climbed by
// nobody.
TEST(a_version_46_ladder_is_told_by_its_side_and_not_by_its_contents) {
  namespace lb = ge::test::loop;
  lb::Bench bench;
  bench.start({lb::box({-512, -512, -64}, {512, 512, 0}), lb::box({64, -512, 0}, {512, 512, 256})});
  View view(bench.sv);
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {20, 0, 24};
  g.nodes[1].origin = {96, 0, 280};
  const auto climbs = [&](int32_t contents, int32_t side) {
    ge::brush::BrushWorld world;
    world.models.resize(1);
    const auto add = [&](sh::Vec3f lo, sh::Vec3f hi, int32_t c, int32_t flags) {
      const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
      auto brush = ge::brush::box_brush(a, b, c, "world/wall" + std::to_string(flags));
      for (auto& s : brush.sides) s.flags = flags;
      world.models[0].push_back(brush);
    };
    add({-512, -512, -64}, {512, 512, 0}, 1, 0);
    add({64, -512, 0}, {512, 512, 256}, 1, 0);
    add({60, -32, 0}, {64, 32, 256}, contents, side);
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(ge::brush::write_brush_world(world, &bytes, &error, ge::brush::Family::v46), error);
    ge::brush::Map map;
    CHECK_MSG(ge::brush::read_bsp(bytes, &map, &error), error);
    std::vector<int32_t> doors;
    std::vector<sb::MapNav::LidClimb> lids;
    return sb::map_nav_parts::ladder_links(sb::BotView(view), g, map, {}, doors, lids).size();
  };
  CHECK(climbs(1, 0x8) == 1);
  CHECK(climbs(1 | 0x20000000, 0) == 0);
}

// A door 48 wide leaves a player's middle 16 of room, half the grid's 32: wherever it stands
// against the grid's columns, a version 46 map's nav walks through it.
TEST(a_door_narrower_than_the_grid_is_walked_through_in_a_version_46_map) {
  namespace lb = ge::test::loop;
  for (const float at : {0.f, 8.f, 16.f, 24.f}) {
    ge::brush::BrushWorld world;
    world.models.resize(1);
    const auto add = [&](sh::Vec3f lo, sh::Vec3f hi) {
      const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
      world.models[0].push_back(ge::brush::box_brush(a, b));
    };
    add({-256, -256, -16}, {256, 256, 0});
    add({-8, -256, 0}, {8, at - 24, 256});
    add({-8, at + 24, 0}, {8, 256, 256});
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(ge::brush::write_brush_world(world, &bytes, &error, ge::brush::Family::v46), error);
    const auto map = std::make_shared<ge::brush::Map>();
    CHECK_MSG(ge::brush::read_bsp(bytes, map.get(), &error), error);
    sh::MapSpec spec;
    spec.brushes = map;
    lb::Bench bench;
    bench.start({lb::box({-256, -256, -16}, {256, 256, 0})});
    View view(bench.sv);
    const auto nav = std::make_unique<sb::MapNav>();
    CHECK_MSG(sb::build_map_nav(sb::BotView(view), spec, sb::MapBook{}, "info_player_deathmatch",
                                *nav, error),
              error);
    const sb::NavGraph& g = nav->graph;
    std::vector<int32_t> open{sb::nav_nearest(g, {-128, 0, 24})};
    std::vector<bool> seen(g.nodes.size(), false);
    bool east = false;
    while (!open.empty()) {
      const int32_t n = open.back();
      open.pop_back();
      if (n < 0 || seen[static_cast<size_t>(n)]) continue;
      seen[static_cast<size_t>(n)] = true;
      const sb::NavNode& node = g.nodes[static_cast<size_t>(n)];
      east |= node.origin.x > 64;
      for (int32_t k = 0; k < node.links; k++)
        open.push_back(g.links[static_cast<size_t>(node.first_link) + static_cast<size_t>(k)].to);
    }
    CHECK_MSG(east, "no way through the door at y " + std::to_string(at));
  }
}

// mine3's lift out: a floor, a rail along its west side and a post at a corner. He goes in by its
// open side, not over the rail. A plain door that rises has no floor of its own: the way through
// where it stands is the way through it once it is open, and stays.
TEST(a_lift_cars_railing_is_no_way_in_and_its_open_side_is) {
  namespace br = ge::brush;
  const auto box = [](sh::Vec3f a, sh::Vec3f b) {
    const float lo[3] = {a.x, a.y, a.z}, hi[3] = {b.x, b.y, b.z};
    return br::box_brush(lo, hi, 1, "world/floor");
  };
  const auto links_left = [&](const std::vector<br::WorldBrush>& car, uint8_t in_wall) {
    br::BrushWorld w;
    w.models.resize(2);
    w.models[0].push_back(box({-512, -512, -64}, {512, 512, 0}));
    w.models[1] = car;
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map map;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    br::BrushTracer tracer(map);
    const int e = 7;
    sb::NavGraph g;
    g.nodes.resize(4);
    g.nodes[3].origin = {-56, 56, 24};  // in its corner post
    g.nodes[0].origin = {-82, 0, 24};   // beside the rail
    g.nodes[1].origin = {0, 0, 26};     // in the car
    g.nodes[2].origin = {0, -82, 24};   // before its open side
    for (sb::NavNode& n : g.nodes) n.mover = e;
    const auto link = [](int32_t to) {
      sb::NavLink l;
      l.to = to;
      l.kind = sb::NavKind::walk;
      return l;
    };
    g.links = {link(1), link(0), link(2), link(1)};
    g.nodes[0].links = 1;
    g.nodes[1].first_link = 1;
    g.nodes[1].links = 2;
    g.nodes[2].first_link = 3;
    g.nodes[2].links = 1;
    const sb::LiftCar cars[] = {
        {e, sh::brushes_solid(tracer, 1, {}, {-64, -64, 0}, {64, 64, 200})}};
    std::vector<uint8_t> walled;
    const int64_t cut = sb::cut_car_walls(g, cars, walled);
    CHECK(walled == (std::vector<uint8_t>{0, 0, 0, in_wall}));
    CHECK(cut + static_cast<int64_t>(g.links.size()) == 4);
    std::vector<int32_t> left;
    left.reserve(g.nodes.size());
    for (const sb::NavNode& n : g.nodes) left.push_back(n.links);
    return left;
  };
  const std::vector<int32_t> car =
      links_left({box({-64, -64, 0}, {64, 64, 2}), box({-64, -64, 18}, {-48, 48, 34}),
                  box({-64, 48, 2}, {-48, 64, 200})},
                 1);
  CHECK_MSG(car == (std::vector<int32_t>{0, 1, 1, 0}),
            "the rail is walked through, or the open side shut (cut_car_walls)");
  CHECK(links_left({box({-64, -8, 0}, {64, 8, 200})}, 0) == (std::vector<int32_t>{1, 2, 1, 0}));
}

// cool1's ladder out of the bottom of its shaft: it runs on up a blank wall past a ledge beside it.
// The climb ends on that ledge, let go of over it; walled off from the ladder there is none.
TEST(a_ladder_with_no_floor_at_its_top_is_left_onto_the_ledge_beside_it) {
  namespace lb = ge::test::loop;
  constexpr int kLadder = 0x20000000;
  ge::brush::BrushWorld world;
  world.models.resize(1);
  const auto add = [&](sh::Vec3f lo, sh::Vec3f hi, int contents) {
    const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
    world.models[0].push_back(ge::brush::box_brush(a, b, contents, "world/wall"));
  };
  add({-512, -512, -64}, {512, 512, 0}, 1);
  add({64, -512, 0}, {512, 512, 512}, 1);
  add({60, -20, 0}, {64, 20, 256}, kLadder);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::brush::write_brush_world(world, &bytes, &error), error);
  ge::brush::Map map;
  CHECK_MSG(ge::brush::read_bsp(bytes, &map, &error), error);

  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {40, 0, 24};
  g.nodes[1].origin = {40, 40, 212};
  const auto climbs = [&](bool walled) {
    std::vector<sh::Brush> solid = {lb::box({-512, -512, -64}, {512, 512, 0}),
                                    lb::box({64, -512, 0}, {512, 512, 512}),
                                    lb::box({-64, 32, 0}, {64, 300, 188})};
    if (walled) solid.push_back(lb::box({-64, 18, 188}, {64, 22, 400}));
    lb::Bench bench;
    bench.start(solid);
    View view(bench.sv);
    std::vector<int32_t> doors;
    std::vector<sb::MapNav::LidClimb> lids;
    return sb::map_nav_parts::ladder_links(sb::BotView(view), g, map, {}, doors, lids);
  };
  const std::vector<sb::NavExtraLink> up = climbs(false);
  CHECK_MSG(up.size() == 1, std::to_string(up.size()) + " climbs, one onto the ledge wanted");
  if (up.size() == 1)
    CHECK(up[0].from == 0 && up[0].to == 1 && up[0].ladder && up[0].face == 0 &&
          up[0].leave_z == 256);
  CHECK(climbs(true).empty());
}

// boss2's gallery blade: 128 across and 8 deep, turned round z at its middle; its model built
// round the origin (a box off it) is moved there first.
TEST(a_blades_sweep_is_the_disc_round_its_axis_and_a_node_in_it_harms) {
  const ge::shooter::Vec3f at{-2064, -556, 92};
  const sb::HurtBox h = sb::blade_sweep({-64, -4, -52}, {64, 4, 76}, &at, 0);
  CHECK(h.mins.z == 40 && h.maxs.z == 168);
  CHECK(h.mins.x < -2127 && h.mins.x > -2130 && h.mins.y < -619 && h.maxs.y > -493);
  CHECK(!h.near);
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {-2080, -570, 56};  // in the doorway, in the turn
  g.nodes[1].origin = {-2064, -700, 56};  // past the plate, clear of it
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  CHECK(sb::mark_hurt_harm(g, {h}, harm) == 1);
  CHECK_MSG(harm[0] == 1 && harm[1] == 0,
            "a blade's sweep marks the wrong nodes: read blade_sweep in map_nav.cpp");
}

namespace {

// A world of `brushes`, their hulls kept in `keep`; `points` with its liquids too.
sh::MoveWorld hulls_world(const std::vector<sh::Brush>& points,
                          const std::vector<sh::Brush>& brushes, std::vector<sh::HullData>& keep) {
  keep = {sh::build_point_hull(points),
          sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs)};
  sh::MoveWorld world;
  world.solids[0].point_hull = keep[0].hull();
  world.solids[0].clip_hull = keep[1].hull();
  world.solids[0].mins = {-512, -512, -320};
  world.solids[0].maxs = {512, 512, 240};
  world.count = 1;
  return world;
}

// A floor (its top at 0) with a slot 32 wide down to -256 for one pillar of a sinking stair;
// `lintel`: a wall over the slot from 40 up, as over a gate's doorway; `lava`: up to -100 in it.
sh::MoveWorld stair_slot(bool lintel, std::vector<sh::HullData>& keep, bool lava = false) {
  using ge::test::loop::box;
  std::vector<sh::Brush> brushes = {
      box({-512, -512, -320}, {-16, 512, 0}), box({16, -512, -320}, {512, 512, 0}),
      box({-16, -512, -320}, {16, -64, 0}), box({-16, 64, -320}, {16, 512, 0}),
      box({-16, -64, -320}, {16, 64, -256})};
  if (lintel) brushes.push_back(box({-64, -64, 40}, {64, 64, 200}));
  std::vector<sh::Brush> points = brushes;
  if (lava) {
    points.push_back(box({-16, -64, -256}, {16, 64, -100}));
    points.back().contents = sh::kContentsLava;
  }
  return hulls_world(points, brushes, keep);
}

sb::EntityBlock pillar(const char* wait, const char* angle) {
  sb::EntityBlock b;
  b.pairs = {{"classname", "func_door"}, {"targetname", "t5"}, {"lip", "64"},
             {"spawnflags", "4"},        {"angle", angle},     {"wait", wait}};
  return b;
}

}  // namespace

TEST(a_pillar_flush_in_a_floor_that_sinks_for_good_is_a_step_where_it_sinks_to) {
  // e1m6's staircase: pillars 174 tall flush with the floor, each sinking for good by its height
  // less its lip; taken as movers, the nav stood their nodes under them and the bot waited there.
  std::vector<sh::HullData> keep;
  const sh::MoveWorld world = stair_slot(false, keep);
  const sh::Vec3f lo{-15, -63, -174}, hi{15, 63, 0};
  float way = 0;
  CHECK(sb::sunk_step(pillar("-1", "-2"), lo, hi, world, way));
  CHECK(way == 110);                                              // 174 less its lip, 64
  CHECK(!sb::sunk_step(pillar("3", "-2"), lo, hi, world, way));   // comes back: a mover
  CHECK(!sb::sunk_step(pillar("-1", "-1"), lo, hi, world, way));  // rises
  // Too narrow to stand on.
  CHECK(!sb::sunk_step(pillar("-1", "-2"), {-8, -63, -174}, {8, 63, 0}, world, way));
}

TEST(a_door_that_starts_open_found_shut_lies_open_where_it_sinks_to) {
  // city3's barrier, 336 tall, its lip 128: raised behind him on the visit before.
  sb::EntityBlock b;
  b.pairs = {{"classname", "func_door"}, {"spawnflags", "33"}, {"angle", "-2"}, {"lip", "128"}};
  const sh::Vec3f lo{553, 704, 48}, hi{631, 768, 384};
  const sh::Vec3f down{0, 0, -210};  // its height and the 2 the game adds, less its lip
  CHECK(sb::map_nav_parts::door_open_place(b, lo, hi, {}, 2) == down);
  CHECK(sb::map_nav_parts::door_open_place(b, lo, hi, down, 2) == down);  // open as he came
  b.pairs[1].second = "32";  // starts shut: where it stands
  CHECK(sb::map_nav_parts::door_open_place(b, lo, hi, {}, 2) == sh::Vec3f{});
}

TEST(a_thin_wall_set_slantwise_has_no_room_on_its_top_and_a_slab_has) {
  using ge::test::loop::box;
  const sh::Vec3f lo{0, 0, 0}, hi{128, 128, 64};
  const sh::HullData slab = sh::build_point_hull({box(lo, hi)});
  CHECK(sb::room_on_top(slab.hull(), lo, hi));
  // The same box filled by a wall from corner to corner, 16 thick, in steps of 8.
  std::vector<sh::Brush> steps;
  for (int i = 0; i < 16; ++i) {
    const auto at = static_cast<float>(i * 8);
    steps.push_back(box({at, at, 0}, {at + 8, std::fmin(at + 16, 128.f), 64}));
  }
  const sh::HullData wall = sh::build_point_hull(steps);
  CHECK(!sb::room_on_top(wall.hull(), lo, hi));
}

TEST(a_gate_that_sinks_into_the_floor_under_a_lintel_is_no_step) {
  std::vector<sh::HullData> keep;
  const sh::MoveWorld world = stair_slot(true, keep);
  float way = 0;
  CHECK(!sb::sunk_step(pillar("-1", "-2"), {-15, -63, -174}, {15, 63, 40}, world, way));
}

TEST(a_door_raised_out_of_the_lava_to_be_stood_on_is_a_step_and_a_dry_one_is_not) {
  // e3m3's stair up to the ledge: four doors under the lava's surface, each raised by its height
  // less its lip; the nav took them for shut doors and knew no way up.
  std::vector<sh::HullData> keep;
  const sh::MoveWorld world = stair_slot(false, keep, true);  // lava in the slot up to -100
  sb::EntityBlock b = pillar("3", "-1");
  b.pairs[2].second = "8";
  b.pairs[3].second = "0";
  sh::Vec3f move{};
  CHECK(sb::raised_step(b, {-15, -63, -180}, {15, 63, -110}, world, move));
  CHECK(move.z == 62);                                                        // 70 less its lip
  CHECK(!sb::raised_step(b, {-15, -63, -160}, {15, 63, -90}, world, move));   // its top dry
  CHECK(!sb::raised_step(b, {-15, -63, -230}, {15, 63, -190}, world, move));  // raised, still under
  b.pairs[4].second = "-2";
  CHECK(!sb::raised_step(b, {-15, -63, -180}, {15, 63, -110}, world, move));  // sinks
}

TEST(a_floor_let_down_over_a_gap_is_a_span_and_one_that_sinks_flush_is_not) {
  // e4m5's drawbridge: a slab under the ceiling let down between two floors, a pit under it.
  std::vector<sh::HullData> keep;
  const std::vector<sh::Brush> brushes = {
      ge::test::loop::box({-512, -512, -320}, {-128, 512, 0}),
      ge::test::loop::box({128, -512, -320}, {512, 512, 0}),
      ge::test::loop::box({-128, -512, -320}, {128, 512, -256})};
  const sh::MoveWorld world = hulls_world(brushes, brushes, keep);
  sb::EntityBlock b = pillar("-1", "-2");
  b.pairs[2].second = "-120";
  b.pairs[3].second = "0";
  sh::Vec3f move{};
  CHECK(sb::lowered_span(b, {-128, -64, 120}, {128, 64, 136}, world, move));
  CHECK(move.z == -136);  // its thickness less its lip
  CHECK(!sb::lowered_span(b, {-128, -64, 120}, {-100, 64, 136}, world, move));  // too narrow
  CHECK(!sb::lowered_span(b, {-128, -64, 120}, {128, 64, 200}, world, move));  // a gate, not a slab
  CHECK(!sb::lowered_span(b, {200, -64, 120}, {400, 64, 136}, world, move));   // onto the floor
  b.pairs[2].second = "8";
  CHECK(!sb::lowered_span(b, {-128, -64, 120}, {128, 64, 136}, world, move));  // hardly moves
}

TEST(a_slab_over_a_stair_that_climbs_through_it_covers_it_and_one_over_a_floor_does_not) {
  std::vector<sh::HullData> keep;
  std::vector<sh::Brush> brushes = {ge::test::loop::box({-512, -512, -320}, {512, 512, -128})};
  for (int i = 0; i < 6; i++) {
    const float x = -96 + 32 * static_cast<float>(i);
    brushes.push_back(
        ge::test::loop::box({x, -64, -128}, {x + 32, 64, -112 + 16 * static_cast<float>(i)}));
  }
  const sh::MoveWorld world = hulls_world(brushes, brushes, keep);
  CHECK(sb::covers_stair({-96, -64, -120}, {96, 64, 0}, world));
  CHECK(!sb::covers_stair({-400, -400, -120}, {-200, -200, 0}, world));
}

TEST(a_floor_door_gone_for_good_loses_its_steps_out_and_gives_jumps) {
  // e4m5's trench: a slab flush in it is walked over up a step; slid away for good, the trench's
  // own floor lies 24 lower, too deep to step out of and shallow enough to jump out of.
  using ge::test::loop::box;
  std::vector<sh::HullData> keep, slab;
  const std::vector<sh::Brush> brushes = {
      box({-256, -256, -64}, {256, 0, 0}),    box({-256, 0, -64}, {256, 64, -24}),
      box({-256, 64, -64}, {256, 256, 0}),    box({-288, -288, -64}, {-256, 288, 256}),
      box({256, -288, -64}, {288, 288, 256}), box({-288, -288, -64}, {288, -256, 256}),
      box({-288, 256, -64}, {288, 288, 256})};
  sh::MoveWorld world = hulls_world(brushes, brushes, keep);
  const std::vector<sh::Brush> plate = {box({-256, 0, -8}, {256, 64, 0})};
  const sh::MoveWorld alone = hulls_world(plate, plate, slab);
  world.solids[1] = alone.solids[0];
  world.solids[1].mins = {-256, 0, -8};
  world.solids[1].maxs = {256, 64, 0};
  world.count = 2;
  sb::NavSettings set;
  set.spacing = 16;
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, set, g);
  sb::NavBridge br;
  br.floor = br.for_good = true;
  br.floor_solid = 1;
  for (size_t n = 0; n < g.nodes.size(); n++)
    if (const sh::Vec3f o = g.nodes[n].origin; o.y > 0 && o.y < 64)
      br.nodes.push_back(static_cast<int32_t>(n));
  std::vector<sb::NavBridge> bridges = {br};
  CHECK(sb::nav_floor_gone(world, sh::MoveSettings{}, set, bridges, g) > 0);
  CHECK(!bridges[0].lost.empty() && !bridges[0].gone.empty());
  const auto y = [&](int32_t n) { return g.nodes[static_cast<size_t>(n)].origin.y; };
  for (const sb::NavExtraLink& l : bridges[0].lost)
    CHECK(y(l.from) > 0 && y(l.from) < 64);  // the ways up out of it
  bool north = false;
  for (const sb::NavExtraLink& l : bridges[0].gone) {
    CHECK(l.kind == sb::NavKind::jump);
    north = north || (y(l.from) < 64 && y(l.to) > 64);
  }
  CHECK(north);
}

TEST(three_doors_of_one_name_sinking_by_different_lips_are_a_stair_and_one_alone_is_a_gate) {
  const auto door = [](const char* name, const char* lip) {
    sb::EntityBlock b;
    b.pairs = {{"classname", "func_door"}, {"targetname", name}, {"lip", lip}};
    return b;
  };
  // e1m3's stair (t12), then a door sinking alone (hip2m1's bars before the key), then two of
  // one name sinking alike.
  const std::vector<sb::EntityBlock> doors = {door("t12", "2"),  door("t12", "16"),
                                              door("t12", "32"), door("t30", "16"),
                                              door("t7", "8"),   door("t7", "8")};
  std::vector<const sb::EntityBlock*> steps;
  steps.reserve(doors.size());
  for (const sb::EntityBlock& b : doors) steps.push_back(&b);
  const std::vector<uint8_t> stair = sb::sunk_stair(steps);
  CHECK(stair.size() == doors.size());
  CHECK(stair[0] && stair[1] && stair[2]);
  CHECK(!stair[3]);
  CHECK(!stair[4] && !stair[5]);
}

TEST(steps_slid_out_from_under_a_plinth_are_a_stair_and_one_slab_alone_is_not) {
  // boss1's exit: three slabs one on another in a plinth 64 high, slid out by different lips.
  using ge::test::loop::box;
  std::vector<sh::HullData> keep;
  const std::vector<sh::Brush> brushes = {box({-512, -512, -64}, {512, 512, 0}),
                                          box({-512, 0, 48}, {512, 512, 64}),
                                          box({-512, 64, 0}, {512, 512, 48})};
  const sh::MoveWorld world = hulls_world(brushes, brushes, keep);
  const auto slab = [](const char* name, const char* lip) {
    sb::EntityBlock b;
    b.pairs = {{"classname", "func_door"},
               {"targetname", name},
               {"lip", lip},
               {"angle", "270"},
               {"wait", "-1"}};
    return b;
  };
  std::vector<sb::EntityBlock> doors = {slab("t9", "8"), slab("t9", "22"), slab("t9", "36"),
                                        slab("t4", "8")};
  const std::vector<sh::Vec3f> lo = {{-44, 1, 0}, {-44, 1, 16}, {-44, 1, 32}, {200, 1, 0}};
  const std::vector<sh::Vec3f> hi = {{44, 57, 16}, {44, 57, 32}, {44, 57, 48}, {288, 57, 16}};
  const auto stair_of = [&](std::vector<sh::Vec3f>& moves) {
    std::vector<const sb::EntityBlock*> of;
    of.reserve(doors.size());
    for (const sb::EntityBlock& b : doors) of.push_back(&b);
    return sb::folded_stair(of, lo, hi, world, moves);
  };
  std::vector<sh::Vec3f> moves;
  const std::vector<uint8_t> stair = stair_of(moves);
  CHECK(stair[0] && stair[1] && stair[2]);
  CHECK(!stair[3]);
  CHECK(moves[0].y == -48 && moves[1].y == -34 && moves[2].y == -20);
  // One that comes back after a while is no stair to count on.
  for (sb::EntityBlock& b : doors) b.pairs[4].second = "3";
  const std::vector<uint8_t> back = stair_of(moves);
  CHECK(!back[0] && !back[1] && !back[2]);
}

TEST(a_pit_of_slime_is_jumped_down_over_where_the_way_round_is_long_or_none) {
  // e2m5's: a ledge, slime far under it, and a platform 96 lower a run and a jump across.
  const std::vector<sh::Brush> brushes = {
      block_of({-160, -512, -320}, {-128, 512, 256}, sh::kContentsSolid),
      block_of({-128, 128, -320}, {128, 512, 0}, sh::kContentsSolid),
      block_of({-128, -512, -320}, {128, -96, -96}, sh::kContentsSolid),
      block_of({-128, -96, -320}, {128, 128, -192}, sh::kContentsSolid),
      block_of({-128, -96, -192}, {128, 128, -150}, sh::kContentsSlime)};
  const sh::ModelData map = sh::build_brush_model(brushes);
  const sh::BrushModel model = map.model();
  sh::MoveWorld world;
  sb::map_world(model, world);
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  const int32_t ledge = sb::nav_nearest(g, {0, 300, 24}), low = sb::nav_nearest(g, {0, -300, -72});
  ge::ai::Search search;
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  const auto over = [&](const sb::NavRoute& r) {
    bool pit = r.nodes.empty();
    for (const int32_t n : r.nodes) pit = pit || harm[static_cast<size_t>(n)];
    return !pit;
  };
  for (size_t n = 0; n < g.nodes.size(); n++) harm[n] = g.nodes[n].origin.z < -120 ? 1 : 0;
  // The pit's floor is no way: its links in and out are cut as harm's are.
  cut_links(g, harm, false);
  CHECK(!over(sb::nav_route(g, ledge, low, search)));
  CHECK(sb::nav_pit_jumps(world, sh::MoveSettings{}, sb::NavSettings{}, harm, g) == 1);
  CHECK(over(sb::nav_route(g, ledge, low, search)));
  // And it costs what any jump over harm does, and is known for one.
  int leaps = 0;
  for (const sb::NavLink& l : g.links)
    if (l.deadly) {
      leaps++;
      CHECK(l.kind == sb::NavKind::jump && l.time_s > sb::NavSettings{}.harm_jump_s);
    }
  CHECK(leaps == 1);
  // Once it is a link the others would save nothing.
  CHECK(sb::nav_pit_jumps(world, sh::MoveSettings{}, sb::NavSettings{}, harm, g) == 0);
}

// The hollow boss1's floor plates lie in: its rim is lower than a step, and its foot too steep to
// walk up. (Here a plain step, its walks up taken out of the graph west of `open_x`.)
TEST(a_low_ledge_no_walk_gets_up_is_hopped_unless_a_walk_does_close_by) {
  const std::vector<sh::Brush> brushes = {
      block_of({-160, -256, -64}, {-128, 256, 256}, sh::kContentsSolid),
      block_of({128, -256, -64}, {160, 256, 256}, sh::kContentsSolid),
      block_of({-128, -256, -64}, {128, 256, 0}, sh::kContentsSolid),
      block_of({-128, -256, -64}, {128, 0, 16}, sh::kContentsSolid)};
  const sh::ModelData map = sh::build_brush_model(brushes);
  const sh::BrushModel model = map.model();
  sh::MoveWorld world;
  sb::map_world(model, world);
  const sb::NavSettings set;
  const auto hops = [&](float open_x) {
    sb::NavGraph g;
    sb::build_nav(world, {}, sh::MoveSettings{}, set, g);
    const auto high = [&](size_t n) { return g.nodes[n].origin.z > 30; };
    std::vector<sb::NavLink> kept;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      sb::NavNode& from = g.nodes[n];
      const auto first = static_cast<int32_t>(kept.size());
      for (int32_t k = 0; k < from.links; k++) {
        sb::NavLink l = g.links[static_cast<size_t>(from.first_link) + static_cast<size_t>(k)];
        const bool up = !high(n) && high(static_cast<size_t>(l.to));
        if (up && from.origin.x < open_x) continue;
        // Down it every way is a walk, as down a slope.
        if (high(n) && !high(static_cast<size_t>(l.to))) l.kind = sb::NavKind::walk;
        kept.push_back(l);
      }
      from.first_link = first;
      from.links = static_cast<int32_t>(kept.size()) - first;
    }
    g.links = kept;
    const int64_t made = sb::nav_step_hops(world, sh::MoveSettings{}, set, g);
    ge::ai::Search search;
    const int32_t low = sb::nav_nearest(g, {0, 200, 24}), top = sb::nav_nearest(g, {0, -200, 40});
    CHECK_MSG(!sb::nav_route(g, low, top, search).nodes.empty(),
              "no way up out of the hollow: read nav_step_hops.cpp");
    return made;
  };
  CHECK(hops(1000) > 0);
  CHECK(hops(64) == 0);  // a few strides east there is a way up on foot
}

// lab's alcoves, a switch in each, over the slime beside its bridge: a run's jump comes down 20
// units past the node by their edge, between two, and the build kept none of them.
TEST(a_jump_over_slime_that_lands_between_two_nodes_leads_to_the_floor_past_it) {
  const std::vector<sh::Brush> brushes = {
      block_of({-160, -400, -320}, {-128, 400, 256}, sh::kContentsSolid),
      block_of({-128, 72, -320}, {128, 400, 0}, sh::kContentsSolid),
      block_of({-128, -400, -320}, {128, -72, 0}, sh::kContentsSolid),
      block_of({-128, -72, -320}, {128, 72, -192}, sh::kContentsSolid),
      block_of({-128, -72, -192}, {128, 72, -150}, sh::kContentsSlime)};
  const sh::ModelData map = sh::build_brush_model(brushes);
  const sh::BrushModel model = map.model();
  sh::MoveWorld world;
  sb::map_world(model, world);
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  for (size_t n = 0; n < g.nodes.size(); n++) harm[n] = g.nodes[n].origin.z < -120 ? 1 : 0;
  cut_links(g, harm, true);
  const int32_t north = sb::nav_nearest(g, {0, 300, 24}), south = sb::nav_nearest(g, {0, -300, 24});
  ge::ai::Search search;
  CHECK(sb::nav_route(g, north, south, search).nodes.empty());
  const sh::MoveSettings move{};
  CHECK(sb::nav_pocket_jumps(world, move, sb::NavSettings{}, harm, g) > 0);
  CHECK(!sb::nav_route(g, north, south, search).nodes.empty());
  CHECK(!sb::nav_route(g, south, north, search).nodes.empty());
  // Reached now, no more are wanted; and a floor too far for a run is left alone.
  CHECK(sb::nav_pocket_jumps(world, move, sb::NavSettings{}, harm, g) == 0);
  cut_links(g, harm, true);
  sh::MoveSettings slow{};
  slow.maxspeed = 160;
  CHECK(sb::nav_pocket_jumps(world, slow, sb::NavSettings{}, harm, g) == 0);
}

TEST(nobody_falls_down_the_shaft_of_a_plat_a_touch_calls) {
  sb::NavGraph g;
  for (const sh::Vec3f at : {sh::Vec3f{0, 0, 24}, {0, 0, 280}, {200, 0, 280}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  const sb::NavExtraLink links[] = {{1, 0, sb::NavKind::drop, 1}, {1, 2, sb::NavKind::walk, 1}};
  sb::nav_add_links(g, links);
  sb::NavMover plat;
  plat.absmin = {-64, -64, -16};
  plat.absmax = {64, 64, 0};
  plat.travel = {0, 0, 256};
  CHECK(sb::cut_lift_falls(g, {&plat, 1}) == 0);  // one a button calls
  plat.by_touch = true;
  CHECK(sb::cut_lift_falls(g, {&plat, 1}) == 1);
  CHECK(g.nodes[1].links == 1 && g.links[static_cast<size_t>(g.nodes[1].first_link)].to == 2);
}

// e4m4's: down at rest its slab is level with the ledge beside it, over a hole with a floor.
TEST(nobody_falls_into_the_hole_under_a_plat_through_its_slab) {
  sb::NavGraph g;
  for (const sh::Vec3f at : {sh::Vec3f{-48, 0, 136}, {-16, 0, 24}, {-112, 0, 24}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  const sb::NavExtraLink links[] = {
      {0, 1, sb::NavKind::drop, 1}, {0, 2, sb::NavKind::drop, 1}, {1, 2, sb::NavKind::walk, 1}};
  sb::nav_add_links(g, links);
  sb::NavMover plat;
  plat.absmin = {-47, -55, 105};
  plat.absmax = {47, 55, 119};
  plat.travel = {0, 0, 96};
  plat.by_touch = true;
  CHECK(sb::cut_lift_falls(g, {&plat, 1}) == 1);  // not the drop beside it, nor the walk under it
  CHECK(g.nodes[0].links == 1 && g.links[static_cast<size_t>(g.nodes[0].first_link)].to == 2);
  CHECK(g.nodes[1].links == 1);
}

TEST(a_lift_its_own_field_holds_down_takes_nobody_up) {
  // e3m4's by the ferries' room: a door that sinks 186, its field from its top to the pit's floor.
  sh::MapSpec spec;
  spec.models.resize(3);
  const auto box_of = [&](size_t m, sh::Vec3f lo, sh::Vec3f hi) {
    spec.models[m].mins = lo;
    spec.models[m].maxs = hi;
  };
  box_of(1, {209, -415, -79}, {303, -289, -65});
  box_of(2, {225, -415, -255}, {303, -289, 127});
  const sb::map_nav_parts::ModelBox car{true, {209, -415, -79}, {303, -289, -65}};
  const auto held = [&](const char* wait) {
    std::vector<sb::EntityBlock> blocks(2);
    blocks[0].pairs = {{"classname", "func_door"},
                       {"angle", "-2"},
                       {"lip", "-172"},
                       {"targetname", "t"},
                       {"model", "*1"}};
    blocks[1].pairs = {
        {"classname", "trigger_multiple"}, {"target", "t"}, {"model", "*2"}, {"wait", wait}};
    return sb::map_nav_parts::held_down(spec, blocks, blocks[0], car, 186);
  };
  CHECK(held("0"));
  CHECK(!held("5"));   // up again before its field calls it once more
  CHECK(!held("-1"));  // calls it once
  box_of(2, {225, -415, -60}, {303, -289, 127});
  CHECK(!held("0"));  // only over its top
  // Its ride up is cut, and no other's.
  sb::NavGraph g;
  g.nodes.resize(3);
  const sb::NavExtraLink links[] = {{0, 1, sb::NavKind::ride, 1}, {0, 2, sb::NavKind::ride, 1}};
  sb::nav_add_links(g, links);
  for (sb::NavLink& l : g.links) l.mover = l.to == 1 ? 5 : 6;
  sb::NavMover movers[2];
  movers[0].ent = 5;
  movers[1].ent = 6;
  CHECK(sb::cut_held_rides(g, movers) == 0);
  movers[0].held_down = true;
  CHECK(sb::cut_held_rides(g, movers) == 1);
  CHECK(g.nodes[0].links == 1 && g.links[static_cast<size_t>(g.nodes[0].first_link)].to == 2);
}

TEST(the_field_a_player_touches_to_call_a_floor_down_is_found) {
  sh::MapSpec spec;
  spec.models.resize(3);
  spec.models[2].mins = {-2047, 1041, 153};
  spec.models[2].maxs = {-2033, 1167, 167};
  std::vector<sb::EntityBlock> blocks(2);
  blocks[0].pairs = {{"classname", "func_door"}, {"targetname", "t"}, {"model", "*1"}};
  const auto field = {std::pair<const char*, const char*>{"classname", "trigger_multiple"},
                      {"target", "t"},
                      {"model", "*2"}};
  blocks[1].pairs.assign(field.begin(), field.end());
  sb::map_nav_parts::ModelBox box;
  CHECK(sb::map_nav_parts::call_field(spec, blocks, blocks[0], box) && box.mins.x == -2047);
  blocks[1].pairs.push_back({"spawnflags", "768"});  // left out of some skills
  CHECK(sb::map_nav_parts::call_field(spec, blocks, blocks[0], box));
  blocks[1].pairs.back() = {"spawnflags", "1"};  // shot at, not touched
  CHECK(!sb::map_nav_parts::call_field(spec, blocks, blocks[0], box));
  blocks[1].pairs.back() = {"health", "20"};
  CHECK(!sb::map_nav_parts::call_field(spec, blocks, blocks[0], box));
}

TEST(a_fall_through_a_pillar_that_sinks_waits_for_it) {
  // jail4's pillar *24: sunk its top is level with the floor below, raised it fills the fall.
  sb::NavGraph g;
  for (const sh::Vec3f at : {sh::Vec3f{0, 0, 280}, {0, 0, 24}, {200, 0, 24}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  const sb::NavExtraLink links[] = {{0, 1, sb::NavKind::drop, 1}, {1, 2, sb::NavKind::walk, 1}};
  sb::nav_add_links(g, links);
  sb::NavMover pillar;
  pillar.ent = 7;
  pillar.absmin = {-32, -32, -128};
  pillar.absmax = {32, 32, 0};
  pillar.travel = {0, 0, 128};
  CHECK(sb::tag_sunk_falls(g, {&pillar, 1}) == 0);  // a lift that rests down: ridden, not a pillar
  pillar.sinks = true;
  CHECK(sb::tag_sunk_falls(g, {&pillar, 1}) == 2);  // the fall, and the walk off where it stands
  CHECK(sb::way_parts::way_link_mover(g, 0, 1) == 7);
  CHECK(sb::way_parts::way_link_mover(g, 1, 0) == -1);  // no such link
  CHECK(sb::tag_sunk_falls(g, {&pillar, 1}) == 0);      // told once
  // A teleporter's link sets him down past it (e4m4's: he stood on the pad's edge for good).
  for (sb::NavLink& l : g.links) {
    l.mover = -1;
    l.teleport = true;
  }
  CHECK(sb::tag_sunk_falls(g, {&pillar, 1}) == 0);
}

TEST(a_lift_only_its_top_calls_is_barred_and_its_pits_floor_is_not) {
  // e3m2's *30: raised for good over the pit he fell into, and the way out a walk under it.
  sb::NavGraph g;
  for (const sh::Vec3f at : {sh::Vec3f{0, 0, 24}, {32, 0, 24}, {64, 0, 24}, {32, 0, 328}}) {
    sb::NavNode n;
    n.origin = at;
    g.nodes.push_back(n);
  }
  g.nodes[1].mover = g.nodes[3].mover = 7;
  const sb::NavExtraLink links[] = {{0, 1, sb::NavKind::walk, 0.1f},
                                    {1, 2, sb::NavKind::walk, 0.1f},
                                    {1, 3, sb::NavKind::ride, 2}};
  sb::nav_add_links(g, links);
  for (sb::NavLink& l : g.links) l.mover = 7;
  sb::NavMover lift;
  lift.ent = 7;
  lift.absmin = {0, -32, 0};
  lift.absmax = {64, 32, 176};
  lift.travel = {0, 0, 276};
  lift.sinks = true;
  g.movers = {lift};
  ge::ai::Search search;
  const int32_t barred[] = {7};
  CHECK(sb::nav_route(g, 0, 2, search, 1, barred).nodes.empty());  // one that comes back down
  g.movers[0].top_called = true;
  CHECK(sb::nav_route(g, 0, 2, search, 1, barred).nodes.size() == 3);
  CHECK(sb::nav_route(g, 0, 3, search, 1, barred).nodes.empty());  // its ride stays barred
  sb::Pilot p;
  CHECK(sb::pilot_parts::still_waits(p, &g.movers[0]) == 1);
  p.set.lip_walk = 0.5f;  // a campaign: nobody up there to call it
  CHECK(sb::pilot_parts::still_waits(p, &g.movers[0]) == 0);
  g.movers[0].top_called = false;
  CHECK(sb::pilot_parts::still_waits(p, &g.movers[0]) > 1);
}

TEST(a_subway_platforms_edge_is_jumped_from_and_its_tracks_still_harm) {
  // ware1's tracks, a killing box 72 under two platforms: the nodes at the edge the jump over them
  // leaves are no harm, the one at the edge nothing is jumped from and the one down there are.
  sb::NavGraph g;
  g.nodes.resize(5);
  g.nodes[0].origin = {-120, 0, 24};   // well back
  g.nodes[1].origin = {-60, 0, 24};    // the edge
  g.nodes[2].origin = {0, 0, -44};     // on the tracks
  g.nodes[3].origin = {160, 0, 24};    // the platform beyond
  g.nodes[4].origin = {-60, 200, 24};  // the edge, nowhere to jump to
  const std::vector<sb::HurtBox> tracks{{{-30, -512, -72}, {100, 512, -40}}};
  const auto link = [&](int32_t from, int32_t to, sb::NavKind kind) {
    sb::NavLink l;
    l.to = to;
    l.kind = kind;
    if (g.nodes[static_cast<size_t>(from)].links++ == 0)
      g.nodes[static_cast<size_t>(from)].first_link = static_cast<int32_t>(g.links.size());
    g.links.push_back(l);
  };
  link(1, 0, sb::NavKind::walk);
  link(1, 3, sb::NavKind::jump);
  link(4, 0, sb::NavKind::walk);
  std::vector<uint8_t> harm = {0, 1, 1, 0, 1};
  CHECK(sb::clear_take_offs(g, tracks, harm) == 1);
  CHECK(harm[1] == 0 && harm[2] == 1 && harm[4] == 1);
}

TEST(a_deck_hung_across_a_gap_is_a_bridge_and_a_block_let_down_or_one_in_a_shaft_a_lift) {
  // bunk1's gangway on its posts, floor past either end; jail1's lift floor, walls at its ends.
  const auto far_pit = ge::test::loop::box({-128, -512, -640}, {128, 512, -600});
  std::vector<sh::Brush> brushes = {ge::test::loop::box({-512, -512, -640}, {-128, 512, 0}),
                                    ge::test::loop::box({128, -512, -640}, {512, 512, 0}), far_pit};
  const std::vector<sh::Brush> plank = {ge::test::loop::box({-128, -48, -16}, {128, 48, 0})};
  std::vector<sh::HullData> keep, keep_deck, keep_shaft;
  const sh::MoveWorld deck = hulls_world(plank, plank, keep_deck);
  const sb::EntityBlock b = pillar("4", "-2");
  const sh::Vec3f lo{-128, -48, -16}, hi{128, 48, 120};  // the posts over it in its box
  CHECK(sb::hung_bridge(b, lo, hi, deck.solids[0], hulls_world(brushes, brushes, keep)));
  // e1m1's first floor: a block as tall as the drop its button lets it down.
  const std::vector<sh::Brush> thick = {ge::test::loop::box({-128, -48, -238}, {128, 48, 0})};
  std::vector<sh::HullData> keep_thick, keep_under;
  CHECK(!sb::hung_bridge(b, {-128, -48, -238}, {128, 48, 0},
                         hulls_world(thick, thick, keep_thick).solids[0],
                         hulls_world(brushes, brushes, keep_under)));
  brushes.push_back(ge::test::loop::box({-512, -512, 0}, {-128, 512, 256}));
  CHECK(!sb::hung_bridge(b, lo, hi, deck.solids[0], hulls_world(brushes, brushes, keep_shaft)));
}

// fact2's belt over the slime: its cars jump from its end back to its start.
TEST(a_level_ring_that_jumps_back_is_a_belt_and_a_ride_is_not) {
  const auto told = [](const char* back, const char* high) {
    const std::string text =
        std::string(R"({ "classname" "func_train" "target" "a" })") +
        R"({ "classname" "path_corner" "targetname" "a" "target" "b" "origin" "0 0 0" )" + back +
        R"( }{ "classname" "path_corner" "targetname" "b" "target" "a" "origin" "512 0 )" + high +
        R"(" })";
    std::vector<sb::EntityBlock> blocks;
    std::string error;
    CHECK_MSG(sb::parse_entity_text(text.c_str(), blocks, error), error);
    return sb::map_nav_parts::belt_car(blocks, blocks[0]);
  };
  constexpr const char* kJumps = R"("spawnflags" "1")";
  CHECK(told(kJumps, "0"));
  CHECK(!told("", "0"));       // rides back: a ferry
  CHECK(!told(kJumps, "96"));  // goes up: a lift
}

// hangar2's fan shaft: the draught lifts him straight up from where he steps in. Under the ceiling
// over its south side it held him at the ceiling's edge; the way up starts from the north side.
TEST(an_updraft_is_walked_into_from_where_no_ceiling_is_over_him) {
  using ge::test::loop::box;
  const sh::ModelData map = sh::build_brush_model({box({-256, -256, -16}, {256, 256, 0}),
                                                   box({-64, -128, 150}, {64, -20, 166}),
                                                   box({-64, 80, 380}, {64, 200, 400})});
  const sh::ModelData draught = sh::build_brush_model({box({-12, -12, 0}, {12, 12, 400})});
  sh::MapSpec spec;
  spec.models = {map.model(), draught.model()};
  sh::MoveWorld world;
  sb::map_world(spec.models[0], world);
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK(sb::parse_entity_text(
      "{\n\"classname\" \"trigger_push\"\n\"model\" \"*1\"\n\"angle\" \"-1\"\n\"speed\" \"75\"\n}",
      blocks, error));
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {0, -16, 24};  // under the ceiling
  g.nodes[1].origin = {0, 16, 24};
  g.nodes[2].origin = {0, 120, 424};  // the ledge up there
  const auto links = [&] { return sb::map_nav_parts::push_links(g, spec, blocks, world, {}); };
  const std::vector<sb::NavExtraLink> up = links();
  CHECK_MSG(up.size() == 1, std::to_string(up.size()));
  CHECK(!up.empty() && up[0].from == 1 && up[0].to == 2);
  g.nodes[1].origin = {0, 100, 24};  // no other place to step in: that side after all
  const std::vector<sb::NavExtraLink> only = links();
  CHECK(only.size() == 1 && only[0].from == 0);
}

// dm6's teleporter by its high spawn: people leap off the ledge into it. The way round and down
// took a second longer.
TEST(a_teleporter_under_a_ledge_is_leapt_into) {
  using ge::test::loop::box;
  const sh::ModelData map = sh::build_brush_model({box({-512, -256, -16}, {512, 256, 0}),
                                                   box({-512, -256, 0}, {0, 256, 168}),
                                                   box({296, -256, 0}, {312, 256, 256})});
  const sh::ModelData trigger = sh::build_brush_model({box({200, -24, 0}, {240, 24, 118})});
  sh::MapSpec spec;
  spec.models = {map.model(), trigger.model()};
  sh::MoveWorld world;
  sb::map_world(spec.models[0], world);
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK_MSG(sb::parse_entity_text("{ \"classname\" \"trigger_teleport\" \"model\" \"*1\" "
                                  "\"target\" \"t\" } { \"classname\" "
                                  "\"info_teleport_destination\" \"targetname\" \"t\" "
                                  "\"origin\" \"-400 0 192\" }",
                                  blocks, error),
            error);
  sb::NavGraph g;
  sb::build_nav(world, {}, sh::MoveSettings{}, sb::NavSettings{}, g);
  ge::test::loop::Bench bench;
  bench.start();
  const TeleView view{bench.sv};
  const std::vector<sb::NavExtraLink> links = sb::map_nav_parts::teleport_links(
      sb::BotView(view), g, spec, blocks, world, sh::MoveSettings{}, true);
  int leaps = 0;
  for (const sb::NavExtraLink& l : links) {
    if (l.teleport) continue;
    leaps++;
    const sh::Vec3f from = g.nodes[static_cast<size_t>(l.from)].origin;
    const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
    CHECK(from.z > 180 && to.z < 40);  // off the ledge, to the trigger's floor
    CHECK(l.time_s > 0 && l.time_s < 0.9f);
    CHECK(l.kind == sb::NavKind::drop || l.kind == sb::NavKind::jump);
  }
  CHECK_MSG(leaps > 0, std::to_string(leaps));
}
