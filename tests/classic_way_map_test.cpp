// A CLASSIC MAP FILE AS A LEVEL TO FIND WAYS IN (games/shooters_edge/classic/way_map.hpp): a Quake
// map (version 29) compiled from a plan and a Quake II map (38) of boxes with a door, a barred
// door, a lift, a teleporter and a brush that kills; ways found in both, and played by each game's
// own move.
//
// ge:summary Tests: ways found and played on a version 29 and a version 38 map file, entities
// ge:summary and all
// ge:keywords test way way-map way_map func_door func_plat misc_teleporter trigger_hurt barred
// ge:keywords version-29 version-38 no-bot-map
// ge:skill classic shooterbots testing
#include <string>
#include <vector>

#include "bsp/compile/compile.hpp"
#include "bsp/compile/plan.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/brush_contents.hpp"
#include "shooterbots/way_play.hpp"
#include "shooters_edge/classic/way_map.hpp"
#include "shooters_edge/games/q1/defs/q1_move.hpp"
#include "shooters_edge/games/q2/defs/q2_step.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// Two halls at two heights, stairs in one, a pool between them crossed by a jump or swum.
constexpr const char* kPlan = R"(
room west z=0..320 box 0,0 512,512
room pool z=-160..320 box 512,0 640,512
room east z=0..320 box 640,0 1152,512
liquid z=-160..-24 box 512,0 640,512 kind=water tex=*water1
solid ledge z=0..128 box 896,0 1152,256
stairs z=0..128 box 896,256 1152,512 up=-y steps=8
spawn 64,64,24 class=info_player_start
entity item_armor2 1024,96,152
entity item_health 160,400,24
light 256,256,200 300
)";

bool ends_by(const sb::Way& w, sb::WayGait g) {
  for (const sb::WayPace& s : w.steps)
    if (s.gait == g) return true;
  return false;
}

gc::WayMap::Spot spot(const gc::WayMap& m, const std::string& name) {
  for (const gc::WayMap::Spot& s : m.spots)
    if (s.name == name) return s;
  ge::test::fail(__FILE__, __LINE__, "no " + name);
  return m.spots.front();
}

sh::Vec3f stand(const gc::WayMap::Spot& s) {
  return {(s.lo.x + s.hi.x) * 0.5f, (s.lo.y + s.hi.y) * 0.5f, s.lo.z + 24.5f};
}

sb::WayPlayed played(const gc::WayMap& m, const sh::MoveSettings& set, sh::Vec3f from,
                     const gc::WayMap::Spot& to) {
  sb::WayMemory memory(m.way.body);
  sb::WaySearch search(memory);
  sb::WayPlaySettings how;
  how.limit_s = 40;
  how.asks = 3;
  return sb::way_play(search, m.level(), m.way.body, m.world, set, from,
                      sb::way_to_box(to.lo, to.hi), how);
}

struct Boxes {
  br::BrushWorld w;
  void box(size_t model, float x0, float y0, float z0, float x1, float y1, float z1) {
    if (w.models.size() <= model) w.models.resize(model + 1);
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    w.models[model].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  }
  void put(std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    w.entities.push_back(e);
  }
};

}  // namespace

TEST(ways_are_found_and_played_on_a_quake_map_file) {
  br::mapc::Source src;
  std::string error;
  std::vector<uint8_t> bytes;
  br::mapc::CompileReport rep;
  CHECK_MSG(br::mapc::read_plan(kPlan, &src, &error), error);
  CHECK_MSG(br::mapc::compile_map(src, {}, &bytes, &rep, &error), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  sh::MoveSettings set;
  gc::q1_plays(set);
  gc::WayMap m;
  CHECK_MSG(gc::way_map(map, sb::way_walker(set), &m, &error), error);
  CHECK(m.spots.size() == 3);
  const sh::Vec3f start = stand(spot(m, "info_player_start"));
  const sb::WayPlayed armour = played(m, set, start, spot(m, "item_armor2"));
  CHECK(armour.found && armour.reached);
  CHECK(ends_by(armour.first, sb::WayGait::leap));
  const sb::WayPlayed back = played(m, set, {1024, 96, 152}, spot(m, "item_health"));
  CHECK(back.found && back.reached);
  // Fallen in, he swims to the side and climbs out.
  const sb::WayPlayed wet = played(m, set, {576, 256, -60}, spot(m, "item_health"));
  CHECK(wet.found && wet.reached && ends_by(wet.first, sb::WayGait::swim));
}

TEST(doors_lifts_and_teleporters_are_read_off_a_quake_2_map_file) {
  Boxes b;
  b.box(0, -528, -272, -16, 1040, 272, 0);  // floor, roof, four walls
  b.box(0, -528, -272, 512, 1040, 272, 528);
  b.box(0, -528, -272, 0, -512, 272, 512);
  b.box(0, 1024, -272, 0, 1040, 272, 512);
  b.box(0, -512, -272, 0, 1024, -256, 512);
  b.box(0, -512, 256, 0, 1024, 272, 512);
  for (const float x : {0.f, 512.f}) {  // two walls with a doorway each
    b.box(0, x, -256, 0, x + 16, -32, 512);
    b.box(0, x, 32, 0, x + 16, 256, 512);
    b.box(0, x, -32, 112, x + 16, 32, 512);
  }
  b.box(0, 256, 128, 0, 496, 256, 200);    // a shelf 200 up in the middle room, beside the lift
  b.box(1, 0, -32, 0, 16, 32, 112);        // *1: opens to a touch
  b.box(2, 512, -32, 0, 528, 32, 112);     // *2: opened from elsewhere
  b.box(3, 128, 128, 188, 256, 256, 200);  // *3: the lift, at its top
  b.put({{"classname", "info_player_start"}, {"origin", "-400 0 24"}});
  b.put({{"classname", "func_door"}, {"model", "*1"}});
  b.put({{"classname", "func_door"}, {"model", "*2"}, {"targetname", "gate"}});
  b.put({{"classname", "func_plat"}, {"model", "*3"}, {"height", "190"}});
  b.put({{"classname", "item_armor_body"}, {"origin", "400 200 216"}});
  b.put({{"classname", "item_quad"}, {"origin", "900 0 16"}});
  b.put({{"classname", "misc_teleporter"}, {"origin", "-400 200 16"}, {"target", "far"}});
  b.put({{"classname", "misc_teleporter_dest"}, {"origin", "700 -200 16"}, {"targetname", "far"}});
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(b.w, &bytes, &error), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  sh::MoveSettings set;
  gc::q2_plays(set);
  gc::WayMap m;
  CHECK_MSG(gc::way_map(map, sb::way_walker(set), &m, &error), error);
  CHECK(m.doors.size() == 1 && m.doors[0].thing.id == 3);
  CHECK(m.carries.size() == 2);
  const sh::Vec3f start = stand(spot(m, "info_player_start"));  // entity 0 is the world

  // Through the door and up the lift to the shelf.
  const sb::WayPlayed shelf = played(m, set, start, spot(m, "item_armor_body"));
  CHECK(shelf.found && shelf.reached && ends_by(shelf.first, sb::WayGait::ride));
  int by_door = 0;
  for (const sb::WayPace& s : shelf.first.steps) by_door += s.thing == 2 ? 1 : 0;
  CHECK(by_door >= 1);

  // The far room, past a door no touch opens: by the teleporter.
  const sb::WayPlayed far = played(m, set, start, spot(m, "item_quad"));
  CHECK(far.found && far.reached && ends_by(far.first, sb::WayGait::ride));

  // Without the teleporter that door is what shuts it off; opened, he walks.
  std::erase_if(m.carries, [](const sb::WayCarry& c) { return c.thing < 0; });
  const gc::WayMap::Spot quad = spot(m, "item_quad");
  CHECK(!played(m, set, start, quad).found);
  const sb::WayBars bars =
      sb::way_barred(m.level(), m.way.body, start, sb::way_to_box(quad.lo, quad.hi));
  CHECK(bars.reached && bars.things == std::vector<int32_t>{3});
  gc::way_map_door(m, 3, true);
  CHECK(played(m, set, start, quad).reached);
}

TEST(a_third_generation_map_file_is_read_with_its_ladders_and_placed_models) {
  Boxes b;
  b.box(0, -528, -272, -16, 528, 272, 0);  // floor, roof, four walls
  b.box(0, -528, -272, 512, 528, 272, 528);
  b.box(0, -528, -272, 0, -512, 272, 512);
  b.box(0, 512, -272, 0, 528, 272, 512);
  b.box(0, -512, -272, 0, 512, -256, 512);
  b.box(0, -512, 256, 0, 512, 272, 512);
  b.box(0, 0, -256, 0, 16, -32, 512);  // a wall with a doorway
  b.box(0, 0, 32, 0, 16, 256, 512);
  b.box(0, 0, -32, 112, 16, 32, 512);
  b.box(0, 256, 0, 0, 512, 256, 200);  // a shelf 200 up
  b.box(0, 248, 100, 0, 256, 140, 200);
  for (br::WorldSide& s : b.w.models[0].back().sides) s.flags = 8;  // its ladder
  b.box(1, -8, -32, 0, 8, 32, 112);                                 // *1, about its own origin
  b.box(2, -480, 160, 0, -416, 240, 96);                            // *2: a field that sends him
  b.put({{"classname", "info_player_deathmatch"}, {"origin", "-400 0 24"}});
  b.put({{"classname", "func_door"}, {"model", "*1"}, {"origin", "8 0 0"}, {"targetname", "g"}});
  b.put({{"classname", "weapon_railgun"}, {"origin", "400 200 216"}});
  b.put({{"classname", "trigger_teleport"}, {"model", "*2"}, {"target", "far"}});
  b.put({{"classname", "misc_teleporter_dest"}, {"origin", "200 -200 24"}, {"targetname", "far"}});
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(b.w, &bytes, &error, br::Family::v46), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  gc::WayMap m;
  CHECK_MSG(gc::way_map(map, sb::WayWalker{}, &m, &error), error);
  CHECK(m.doors.size() == 1 && m.doors[0].thing.lo.x < 1 && m.doors[0].thing.hi.x > 15);
  CHECK(m.carries.size() == 1);
  const sh::Vec3f start = stand(spot(m, "info_player_deathmatch"));
  const gc::WayMap::Spot gun = spot(m, "weapon_railgun");
  const sb::WayGoal goal = sb::way_to_box(gun.lo, gun.hi);
  sb::WayMemory memory(m.way.body);
  sb::WaySearch search(memory);
  const sb::Way by_field = search.find(m.level(), start, goal);
  CHECK(by_field.found && ends_by(by_field, sb::WayGait::ride));
  CHECK(ends_by(by_field, sb::WayGait::climb));
  m.carries.clear();
  sb::WayMemory anew(m.way.body);
  sb::WaySearch without(anew);
  CHECK(!without.find(m.level(), start, goal).found);
  gc::way_map_door(m, 2, true);
  const sb::Way by_door = without.find(m.level(), start, goal);
  CHECK(by_door.found && !ends_by(by_door, sb::WayGait::ride));
}

TEST(a_version_47_door_is_shut_by_what_calls_it_and_by_its_own_lock) {
  using Pairs = std::vector<std::pair<std::string, std::string>>;
  const Pairs button{{"classname", "target_relay"}, {"target", "gate"}};
  const Pairs helper{{"classname", "trigger_aidoor"}, {"target", "gate"}};
  const auto shut = [](int version, const std::vector<Pairs>& doors, const Pairs& call) {
    Boxes b;
    b.box(0, -64, -64, -16, 64, 64, 0);
    b.put({{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}});
    for (size_t i = 0; i < doors.size(); i++) {
      b.box(i + 1, 32, 0, 0, 40, 32, 96);
      Pairs p = doors[i];
      p.emplace_back("model", "*" + std::to_string(i + 1));
      b.put(p);
    }
    b.put(call);
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_brush_world(b.w, &bytes, &error, br::Family::v46), error);
    br::Map map;
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    map.version = version;
    gc::WayMap m;
    CHECK_MSG(gc::way_map(map, sb::WayWalker{}, &m, &error), error);
    return m.doors.size();
  };
  for (const char* kind : {"func_door", "func_door_rotating"}) {
    const Pairs named{{"classname", kind}, {"targetname", "gate"}};
    CHECK(shut(46, {named}, helper) == 1);  // there a name alone shuts it
    CHECK(shut(47, {named}, button) == 1);
    CHECK(shut(47, {named}, helper) == 0);
    // A lock of its own that says none: its name is not asked about.
    CHECK(shut(47, {{{"classname", kind}, {"targetname", "gate"}, {"key", "0"}}}, button) == 0);
    CHECK(shut(47, {{{"classname", kind}, {"targetname", "GATE"}}}, button) == 1);
    const auto keyed = [&](const char* key) {
      return shut(47, {{{"classname", kind}, {"key", key}}}, helper);
    };
    CHECK(keyed("-1") == 1 && keyed("2") == 1 && keyed("0") == 0);
  }
  // A team keeps its first door's lock.
  const Pairs locked{{"classname", "func_door"}, {"team", "t"}, {"key", "-1"}};
  const Pairs open{{"classname", "func_door"}, {"team", "t"}};
  CHECK(shut(47, {locked, open}, helper) == 2);
  CHECK(shut(47, {open, locked}, helper) == 0);
}
