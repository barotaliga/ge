// Tests: the doors that turn down into a floor in the bots' map nav (bot/brain/map_nav_ramps.cpp):
// a wall hinged at a pit's edge that falls across it once named is a bridge whose nodes stand on
// it where it lies turned, and the far side is reached over it; one too narrow to walk on is none.
// One that rests as a ramp is a floor where it rests. And a fan is harm where it turns, not where
// its model is drawn. And a wall a name puts up across a pit is a floor too, one standing on the
// pit's floor is not.
//
// ge:summary Test: a wall that turns down across a pit is a floor in the bots' nav
// ge:keywords test walls_put_up func_wall turned_floors turned_floor_nodes ramp drawbridge
// ge:keywords func_door_rotating map-nav q2
// ge:skill bots shooterbots testing
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/hull_world.hpp"
#include "shooter/world.hpp"
#include "shooter_loop_bench.hpp"
#include "shooters_edge/games/q1/bots/q1_maps.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace br = ge::bsp;
namespace lb = ge::test::loop;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// Two floors with a pit 384 wide (past any jump) and 200 deep between them, and at the pit's west
// edge a wall 368 high and `width` wide (model 1) hinged at its foot, that turns 90 degrees down to
// the east. With `ramp` it is a ramp instead that rests from the pit's floor up to the east floor's
// edge, its hinge, and swings up 33 degrees for `wait` seconds (-1: for good).
// With `trap` it is the floor over the pit, a leaf hinged along the south wall that falls when the
// trigger on it (model 3) is stepped in.
// With `hung` it is a bridge across the pit on four posts, let down for a time by its name.
// With `plate` it is drawn lying across the pit, and starts turned up.
// With `thick` it is that bridge 72 thick, let down for `wait` seconds.
// With `put_up` it is a slab across it that is not there until named, with `block` one as wide that
// stands on the pit's floor.
enum class Door : uint8_t { wall, ramp, trap, hung, plate, put_up, block, thick };
std::shared_ptr<const br::Map> pit(float width, Door door, const char* wait) {
  const bool ramp = door == Door::ramp, trap = door == Door::trap;
  const bool hung = door == Door::hung, thick = door == Door::thick;
  const bool plate = door == Door::plate || thick;
  const bool block = door == Door::block, put_up = door == Door::put_up || block;
  br::BrushWorld w;
  w.models.resize(trap ? 4 : 3);
  auto& m = w.models[0];
  m.push_back(box(-256, -128, -216, 0, 128, 0));       // the west floor
  m.push_back(box(384, -128, -216, 640, 128, 0));      // the east floor
  m.push_back(box(0, -128, -216, 384, 128, -200));     // the pit's
  m.push_back(box(-256, -128, 400, 640, 128, 416));    // ceiling
  m.push_back(box(-272, -128, -216, -256, 128, 400));  // walls round
  m.push_back(box(640, -128, -216, 656, 128, 400));
  m.push_back(box(-256, -144, -216, 640, -128, 400));
  m.push_back(box(-256, 128, -216, 640, 144, 400));
  // About its hinge, as a map's compiler leaves a door with an origin.
  if (ramp) {
    br::WorldBrush slab = box(-384, -width / 2, -208, 0, width / 2, 0);
    br::WorldSide top = slab.sides[0], under = slab.sides[0];
    top.n[0] = -0.462f, top.n[1] = 0, top.n[2] = 0.887f, top.d = 0;
    under.n[0] = 0.462f, under.n[1] = 0, under.n[2] = -0.887f, under.d = 16;
    slab.sides.push_back(top);
    slab.sides.push_back(under);
    w.models[1].push_back(slab);
  } else if (trap) {
    w.models[1].push_back(box(-192, -8, -16, 192, 248, 8));
    w.models[3].push_back(box(-32, -128, 0, 384, 128, 64));
    w.entities.push_back(
        entity({{"classname", "trigger_multiple"}, {"model", "*3"}, {"target", "down"}}));
  } else if (plate) {
    w.models[1].push_back(box(0, -width / 2, thick ? -64.0f : -8.0f, 376, width / 2, 8));
  } else if (put_up) {
    const float top = block ? -128.0f : 0.0f, under = block ? -200.0f : -72.0f;
    w.models[1].push_back(box(0, -width / 2, under, 384, width / 2, top));
  } else if (hung) {
    w.models[1].push_back(box(0, -width / 2, -16, 384, width / 2, 0));
    for (const float x : {8.f, 368.f})
      for (const float y : {-width / 2, width / 2 - 8})
        w.models[1].push_back(box(x, y, 0, x + 8, y + 8, 200));
  } else {
    w.models[1].push_back(box(-8, -width / 2, 0, 8, width / 2, 368));
  }
  w.entities.push_back(entity({{"classname", "info_player_start"}, {"origin", "-128 0 24"}}));
  w.entities.push_back(entity({{"classname", "info_player_deathmatch"}, {"origin", "-128 0 24"}}));
  if (hung)
    w.entities.push_back(entity({{"classname", "func_door"},
                                 {"model", "*1"},
                                 {"angle", "-2"},
                                 {"lip", "100"},
                                 {"wait", "4"},
                                 {"targetname", "down"}}));
  else if (put_up)
    w.entities.push_back(entity({{"classname", "func_wall"},
                                 {"model", "*1"},
                                 {"spawnflags", "3"},
                                 {"targetname", "down"}}));
  else
    w.entities.push_back(entity({{"classname", "func_door_rotating"},
                                 {"model", "*1"},
                                 {"origin", ramp   ? "384 0 0"
                                            : trap ? "192 -120 -8"
                                                   : "8 0 -8"},
                                 {"spawnflags", trap    ? "64"
                                                : plate ? "129"
                                                        : "128"},
                                 {"distance", ramp            ? "33"
                                              : trap || plate ? "-90"
                                                              : "90"},
                                 {"wait", wait},
                                 {"targetname", "down"}}));
  // A fan turning under the ceiling, its model drawn round its axis.
  w.models[2].push_back(box(-48, -48, 4, 48, 48, 20));
  w.entities.push_back(entity({{"classname", "func_rotating"},
                               {"model", "*2"},
                               {"origin", "-128 0 340"},
                               {"spawnflags", "1"}}));
  w.entities.push_back(entity({{"classname", "trigger_relay"}, {"target", "down"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

struct Built {
  sv::RulesRunner r = sv::q2_runner(sv::make_q2_server({}));
  sv::MapSpec spec;
  std::unique_ptr<sb::MapNav> nav = std::make_unique<sb::MapNav>();
  // `turned`: come back to with the door already turned (its angles as it lies).
  explicit Built(float width, Door kind = Door::wall, const char* wait = "-1",
                 const sh::Vec3f* turned = nullptr) {
    r.console("deathmatch 1");
    spec.name = "pit";
    spec.brushes = pit(width, kind, wait);
    nav->hatch_drops = true;  // as in a campaign
    std::string error;
    CHECK_MSG(r.start(spec, error), error);
    door = way_door();
    if (turned != nullptr) r->sv.edicts[static_cast<size_t>(door)].angles = *turned;
    CHECK_MSG(sb::build_map_nav(*r, spec, bt::quake_maps(), "info_player_deathmatch", *nav, error),
              error);
  }
  int door = -1;  // the turning door's entity
  int way_door() const {
    // (Past the world, whose model index is the first of its own list.)
    for (size_t e = 1; e < r->sv.edicts.size(); e++) {
      const sh::Edict& d = r->sv.edicts[e];
      if (!d.free && d.modelindex > 0 && r->models[static_cast<size_t>(d.modelindex)] == "*1")
        return static_cast<int>(e);
    }
    return -1;
  }
  // Whether bridge `b` is one the way takes for turned from where it started.
  bool moved(const sb::NavBridge& b) const {
    return length(r->sv.edicts[static_cast<size_t>(b.ent)].angles - b.spawn_angles) >= 1;
  }
  const sb::NavBridge* ramp() const {
    for (const sb::NavBridge& b : nav->bridges)
      if (b.ramp) return &b;
    return nullptr;
  }
};

}  // namespace

TEST(a_wall_that_turns_down_across_a_pit_is_walked_over) {
  const Built b(96);
  const sb::NavBridge* ramp = b.ramp();
  CHECK(ramp != nullptr);
  if (ramp == nullptr) return;
  CHECK(ramp->turns && ramp->ent > 0);
  CHECK(!ramp->nodes.empty());
  for (const int32_t n : ramp->nodes) {
    const sh::Vec3f o = b.nav->graph.nodes[static_cast<size_t>(n)].origin;
    CHECK(o.x > -16 && o.x < 400 && o.z > 0 && o.z < 32);
  }
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK(east >= 0 && b.nav->main.reached(east));
}

TEST(a_beam_too_narrow_to_walk_on_is_no_floor) {
  const Built b(24);
  CHECK(b.ramp() == nullptr);
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK(east < 0 || !b.nav->main.reached(east));
}

// train's ramp by the pools: the nav held it swung up, so the hall below it had no way out.
TEST(a_ramp_that_swings_up_when_used_is_walked_up_where_it_rests) {
  const Built b(96, Door::ramp, "6");
  CHECK_MSG(b.ramp() == nullptr && b.nav->rest_ramps.size() == 1,
            "a ramp lying in the way is shut until something turns it");
  const int32_t low = sb::nav_nearest(b.nav->graph, {60, 0, -176});
  const int32_t half = sb::nav_nearest(b.nav->graph, {192, 0, -72});
  CHECK(low >= 0 && b.nav->main.reached(low));
  CHECK_MSG(half >= 0 && b.nav->graph.nodes[static_cast<size_t>(half)].origin.z > -110 &&
                b.nav->main.reached(half),
            "no floor half way up the ramp");
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK_MSG(east >= 0 && b.nav->main.reached(east), "the floor at its top is not reached");
}

// train's again: the red key's room is walked to over it for the seconds a shot button holds it up.
TEST(a_ramp_swung_up_is_a_way_over_just_then) {
  const Built b(96, Door::ramp, "6");
  const auto& hatches = b.nav->hatches;
  const auto span = std::find_if(hatches.begin(), hatches.end(),
                                 [](const sb::MapNav::Hatch& h) { return h.span; });
  CHECK_MSG(span != hatches.end(), "no way over the ramp swung up");
  if (span == hatches.end()) return;
  CHECK(span->door == b.nav->rest_ramps.front() && span->rest.x == 33);
  const auto& g = b.nav->graph;
  CHECK(g.nodes[static_cast<size_t>(span->from)].origin.x > 350);
  CHECK(g.nodes[static_cast<size_t>(span->to)].origin.x < 0);
  CHECK(g.links[static_cast<size_t>(span->link)].to == span->to);
}

// bunk1's over the lava: read as a gate, with the button that drops it for the one that opens it.
TEST(a_bridge_hung_on_posts_is_a_floor_where_it_rests) {
  const Built b(192, Door::hung);
  const auto& bridges = b.nav->bridges;
  const auto hung =
      std::find_if(bridges.begin(), bridges.end(), [](const sb::NavBridge& br) { return br.hung; });
  CHECK_MSG(hung != bridges.end() && hung->floor && !hung->nodes.empty(), "no floor on the bridge");
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK_MSG(east >= 0 && b.nav->main.reached(east), "the floor past the bridge is not reached");
}

// city1's floor over the lava: both leaves fall as he steps on, and the way on is along the edge
// the open leaf leaves by the wall.
TEST(a_floor_that_falls_from_under_him_is_crossed_along_its_hinge) {
  const Built b(256, Door::trap);
  CHECK_MSG(b.nav->trap_lips.size() == 1, "the trapdoor is taken for a door that shuts the way");
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK_MSG(east >= 0 && b.nav->main.reached(east), "the floor past the trapdoor is not reached");
  int over = 0;
  for (const sb::NavNode& n : b.nav->graph.nodes) {
    if (n.origin.x < 32 || n.origin.x > 352 || n.origin.z < 16) continue;
    over++;
    CHECK_MSG(n.origin.y < -90, "a node over the open pit at y " + std::to_string(n.origin.y));
  }
  CHECK(over > 0);
}

// power2's ramp to the data disc, swung down for good as its guard dies: held as it rested, he took
// the disc and knew no way back up.
TEST(a_ramp_that_swings_for_good_is_walked_where_it_ends) {
  const Built b(96, Door::ramp, "-1");
  CHECK_MSG(b.ramp() != nullptr && b.nav->rest_ramps.empty(),
            "a ramp turned for good is kept where it rested before");
}

// fact1's over the lava, 68 thick: no plate to the nav, so no floor, and he stood at its button.
TEST(a_thick_bridge_let_down_for_a_moment_is_open_once_it_lies) {
  const Built b(96, Door::thick, "3");
  const sb::NavBridge* ramp = b.ramp();
  CHECK_MSG(ramp != nullptr && ramp->lies && !ramp->nodes.empty(), "no floor on the bridge");
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK_MSG(east >= 0 && b.nav->main.reached(east), "the floor past the bridge is not reached");
}

// bunk1's fans: harm was marked round the map's middle, where their models are drawn, and the floor
// before a button there led nowhere.
TEST(a_fan_under_the_roof_harms_no_floor_where_its_model_was_drawn) {
  const Built b(192);
  int by_the_middle = 0;
  for (const sb::NavNode& n : b.nav->graph.nodes) {
    const sh::Vec3f o = n.origin;
    if (o.x < -40 || o.x > -16 || o.y < -40 || o.y > 40 || o.z > 32) continue;
    by_the_middle++;
    CHECK(n.links > 0);
  }
  CHECK(by_the_middle > 0);
}

// jail3's bridge over the lava, turned down for good by its button: come back to, he took it for
// still up as it lay, and the way to the unit's fourth map was shut to him.
TEST(a_bridge_met_already_turned_down_on_a_map_come_back_to_is_open) {
  const sh::Vec3f as_drawn{0, 0, 0}, fallen{90, 0, 0};
  const Built up(96, Door::plate), down(96, Door::plate, "-1", &as_drawn);
  CHECK(up.nav->bridges.size() == 1 && down.nav->bridges.size() == 1);
  CHECK(!up.moved(up.nav->bridges[0]));
  CHECK(down.moved(down.nav->bridges[0]));
  // And the wall that falls across its pit.
  const Built wall(96), lies(96, Door::wall, "-1", &fallen);
  CHECK(wall.ramp() != nullptr && lies.ramp() != nullptr);
  CHECK(!wall.moved(*wall.ramp()));
  CHECK(lies.moved(*lies.ramp()));
}

// hangar1's bridge slides in under the landings at its ends, 8 units over its top.
TEST(a_landing_over_a_bridge_is_none_of_the_bridge) {
  const std::vector<sh::Brush> landing{lb::box({-256, -256, -64}, {0, 256, 8})};
  const sh::HullData clip = sh::build_box_hull(landing, sh::kPlayerMins, sh::kPlayerMaxs);
  sh::MoveWorld world;
  world.solids[0].clip_hull = clip.hull();
  world.solids[0].mins = {-256, -256, -64};
  world.solids[0].maxs = {0, 256, 8};
  world.count = 1;
  using sb::map_nav_parts::stands_over;
  CHECK(stands_over(world, {-64, 0, 33}, 0));
  CHECK_MSG(!stands_over(world, {64, 0, 33}, 0), "over the bridge alone nothing else holds him up");
  CHECK_MSG(!stands_over(world, {-64, 0, 33}, 8), "a floor flush with the bridge is its own");
}

// lab's maintenance bridge: not there until its button is pressed, it was no floor to the nav, and
// the two switches past it were out of his reach for the whole map.
TEST(a_wall_put_up_across_a_pit_is_a_floor_shut_till_then) {
  const Built b(176, Door::put_up);
  const auto& bridges = b.nav->bridges;
  const auto up = std::find_if(bridges.begin(), bridges.end(),
                               [](const sb::NavBridge& br) { return br.wall == 1; });
  CHECK_MSG(up != bridges.end() && up->lit && !up->own.empty(), "no floor on the wall put up");
  const int32_t east = sb::nav_nearest(b.nav->graph, {520, 0, 24});
  CHECK_MSG(east >= 0 && b.nav->main.reached(east), "the floor past it is not reached over it");
  const Built low(176, Door::block);
  CHECK_MSG(std::none_of(low.nav->bridges.begin(), low.nav->bridges.end(),
                         [](const sb::NavBridge& br) { return br.wall > 0; }),
            "a block on the pit's floor was taken for a bridge over it");
}
