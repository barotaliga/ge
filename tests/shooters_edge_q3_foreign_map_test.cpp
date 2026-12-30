// Quake's and Quake II's maps rewritten for Quake III Arena's rules (q3/server/q3_foreign_map.hpp):
// a pad aimed at the top of its flight, doors that touch opening as one, a landing raised to where
// a player stands, a teleporter that is a thing given the box it takes players in, movers' own
// defaults, and what a match leaves out gone.
//
// ge:summary Test: another game's map's entities as Quake III Arena's rules read them
// ge:keywords test q3 foreign-map remix q3_foreign_entities pad door-team teleporter
// ge:skill shooter testing
#include "shooters_edge/q3/server/q3_foreign_map.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "check.hpp"
#include "progs/entity_text.hpp"

namespace {

namespace sv = shooters_edge::server;
using ge::progs::EntityBlock;

// A map of boxes: model 0 the world, then one a box.
struct Box {
  float lo[3], hi[3];
};
ge::brush::Map map_of(std::string text, std::vector<Box> boxes) {
  ge::brush::Map map;
  map.entity_text = std::move(text);
  map.models.resize(boxes.size() + 1);
  for (size_t i = 0; i < boxes.size(); i++)
    for (int k = 0; k < 3; k++) {
      map.models[i + 1].mins[k] = boxes[i].lo[k];
      map.models[i + 1].maxs[k] = boxes[i].hi[k];
    }
  return map;
}

std::vector<EntityBlock> rewritten(const ge::brush::Map& map, std::string_view game) {
  std::string text, error;
  CHECK_MSG(sv::q3_foreign_entities(map, game, text, error), error);
  std::vector<EntityBlock> out;
  CHECK_MSG(ge::progs::parse_entity_text(text.c_str(), out, error), error);
  return out;
}

std::string value_of(const EntityBlock& b, std::string_view key) {
  for (const auto& [k, v] : b.pairs)
    if (k == key) return v;
  return "";
}

std::vector<EntityBlock> of_class(const std::vector<EntityBlock>& all, std::string_view cls) {
  std::vector<EntityBlock> out;
  for (const EntityBlock& b : all)
    if (value_of(b, "classname") == cls) out.push_back(b);
  return out;
}

float height_of(const EntityBlock& b) {
  float at[3] = {0, 0, 0};
  std::sscanf(value_of(b, "origin").c_str(), "%f %f %f", &at[0], &at[1], &at[2]);
  return at[2];
}

}  // namespace

TEST(a_pad_is_aimed_at_the_top_of_the_flight_its_push_starts) {
  const ge::brush::Map map = map_of(
      R"({"classname" "worldspawn"}
         {"classname" "trigger_push" "model" "*1" "angle" "-1" "speed" "80"}
         {"classname" "trigger_push" "model" "*1" "angle" "90" "speed" "40"})",
      {{{0, 0, 0}, {64, 64, 32}}});
  const std::vector<EntityBlock> all = rewritten(map, "q1");
  const std::vector<EntityBlock> pads = of_class(all, "trigger_push");
  const std::vector<EntityBlock> tops = of_class(all, "target_position");
  CHECK(pads.size() == 1);  // a wind along the floor is no pad
  CHECK(tops.size() == 1);
  CHECK(value_of(pads[0], "target") == value_of(tops[0], "targetname"));
  CHECK(value_of(pads[0], "angle").empty());
  // 800 a second straight up under a gravity of 800: 400 over the box.
  CHECK(value_of(tops[0], "origin") == "32 32 432");
}

TEST(quake_s_doors_that_touch_open_as_one) {
  const ge::brush::Map map = map_of(
      R"({"classname" "worldspawn"}
         {"classname" "func_door" "model" "*1" "targetname" "gate"}
         {"classname" "func_door" "model" "*2"}
         {"classname" "func_door" "model" "*3" "speed" "300"}
         {"classname" "func_door" "model" "*2" "spawnflags" "4"})",
      {{{0, 0, 0}, {64, 8, 96}}, {{64, 0, 0}, {128, 8, 96}}, {{500, 0, 0}, {564, 8, 96}}});
  const std::vector<EntityBlock> doors = of_class(rewritten(map, "q1"), "func_door");
  CHECK(doors.size() == 4);
  CHECK(!value_of(doors[0], "team").empty());
  CHECK(value_of(doors[0], "team") == value_of(doors[1], "team"));
  CHECK(value_of(doors[1], "targetname") == "gate");
  CHECK(value_of(doors[2], "team").empty() && value_of(doors[3], "team").empty());
  CHECK(value_of(doors[0], "speed") == "100" && value_of(doors[0], "wait") == "3");
  CHECK(value_of(doors[2], "speed") == "300");
}

TEST(quake_s_secret_door_stands_in_the_map) {
  const ge::brush::Map map = map_of(
      R"({"classname" "worldspawn"}
         {"classname" "func_door_secret" "model" "*1" "angle" "180" "spawnflags" "4"})",
      {{{0, 0, 0}, {128, 128, 16}}});
  const std::vector<EntityBlock> doors = of_class(rewritten(map, "q1"), "func_door_secret");
  CHECK(doors.size() == 1);
  CHECK(value_of(doors[0], "spawnflags") == "4" && value_of(doors[0], "angle") == "180");
}

TEST(a_landing_is_where_the_player_stands_in_either_game) {
  const std::vector<EntityBlock> one = rewritten(map_of(
                                                     R"({"classname" "worldspawn"}
         {"classname" "trigger_teleport" "model" "*1" "target" "a"}
         {"classname" "info_teleport_destination" "targetname" "a" "origin" "0 0 0"})",
                                                     {{{0, 0, 0}, {64, 64, 64}}}),
                                                 "q1");
  CHECK(of_class(one, "trigger_teleport").size() == 1);
  const std::vector<EntityBlock> landing = of_class(one, "misc_teleporter_dest");
  CHECK(landing.size() == 1);
  CHECK(height_of(landing[0]) == 26);

  // Quake II's teleporter is a thing with a small box over it.
  const std::vector<EntityBlock> two = rewritten(map_of(
                                                     R"({"classname" "worldspawn"}
         {"classname" "misc_teleporter" "target" "a" "origin" "100 0 0"}
         {"classname" "misc_teleporter" "origin" "200 0 0"}
         {"classname" "misc_teleporter_dest" "targetname" "a" "origin" "0 0 0"})",
                                                     {}),
                                                 "q2");
  const std::vector<EntityBlock> ways = of_class(two, "trigger_teleport");
  CHECK(ways.size() == 1);  // one that leads nowhere is left out
  CHECK(value_of(ways[0], "volume_mins") == "-8 -8 8");
  CHECK(value_of(ways[0], "volume_maxs") == "8 8 24");
  CHECK(height_of(of_class(two, "misc_teleporter_dest")[0]) == 9);
}

TEST(what_a_match_leaves_out_and_what_the_rules_do_not_know_is_gone) {
  const std::vector<EntityBlock> all = rewritten(map_of(
                                                     R"({"classname" "worldspawn"}
         {"classname" "monster_ogre" "origin" "0 0 0"}
         {"classname" "func_door" "model" "*1" "spawnflags" "2048"}
         {"classname" "weapon_rocketlauncher" "origin" "0 0 0" "spawnflags" "2048"}
         {"classname" "weapon_nailgun" "origin" "0 0 64"}
         {"classname" "func_wall" "model" "*1" "targetname" "w"}
         {"classname" "trigger_once" "model" "*1" "target" "w"}
         {"classname" "trigger_relay" "targetname" "r"})",
                                                     {{{0, 0, 0}, {64, 64, 64}}}),
                                                 "q1");
  CHECK(of_class(all, "monster_ogre").empty());
  CHECK(of_class(all, "func_door").empty());
  CHECK(of_class(all, "weapon_rocketlauncher").empty());
  CHECK(of_class(all, "weapon_nailgun").empty());  // it is one of this game's own by now
  CHECK(of_class(all, "func_static").size() == 1);
  CHECK(of_class(all, "target_relay").size() == 1);
  const std::vector<EntityBlock> once = of_class(all, "trigger_multiple");
  CHECK(once.size() == 1 && value_of(once[0], "wait") == "-1");
  size_t items = 0;
  for (const EntityBlock& b : all) items += value_of(b, "classname").starts_with("weapon_") ? 1 : 0;
  CHECK(items == 1);
}

TEST(the_world_stays_whatever_its_flags_say) {
  const ge::brush::Map map = map_of(
      R"({"nextmap" "strike" "classname" "worldspawn" "message" "Launch Command" "spawnflags" "2049"}
         {"classname" "path_corner" "targetname" "t1" "spawnflags" "2048"})",
      {});
  const std::vector<EntityBlock> all = rewritten(map, "q2");
  CHECK(all.size() == 1);
  CHECK(!all.empty() && value_of(all[0], "classname") == "worldspawn");
}
