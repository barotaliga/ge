// A Return to Castle Wolfenstein map's entities in the words of the other games of its family
// (classic/rtcw_map.hpp): its starts, doors, breakable things, what its script takes away, what a
// hand is laid on, and the items a match map gets.
//
// ge:summary Test: a Return to Castle Wolfenstein map's entities rewritten for the other games
// ge:keywords test rtcw_map_entities starts doors breakable map-script laid-items campaign posts
// ge:skill classic testing
#include "shooters_edge/classic/rtcw_map.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "check.hpp"
#include "progs/entity_text.hpp"
#include "shooterbots_way_halls.hpp"
#include "shooters_edge/classic/rtcw_laid_items.hpp"

namespace {

namespace gc = ge::classic;
using ge::progs::EntityBlock;

// Model 0 the world; 1 a thick block, 2 a pane 4 thick.
ge::brush::Map boxes() {
  ge::brush::Map map;
  map.models.resize(3);
  const float thick[3] = {64, 64, 64}, pane[3] = {64, 4, 64};
  for (int k = 0; k < 3; k++) {
    map.models[1].maxs[k] = thick[k];
    map.models[2].maxs[k] = pane[k];
  }
  return map;
}

struct Rewritten {
  std::vector<EntityBlock> all;

  Rewritten(const ge::brush::Map& map, std::string_view text, std::string_view host,
            std::string_view script = {}, std::string_view name = "yard") {
    std::string out, error;
    CHECK_MSG(gc::rtcw_map_entities({name, text, script}, map, host, out, error), error);
    CHECK_MSG(ge::progs::parse_entity_text(out.c_str(), all, error), error);
  }
  static std::string value(const EntityBlock& b, std::string_view key) {
    for (const auto& [k, v] : b.pairs)
      if (k == key) return v;
    return "";
  }
  size_t count(std::string_view cls) const {
    return size_t(std::count_if(all.begin(), all.end(), [&](const EntityBlock& b) {
      return value(b, "classname") == cls;
    }));
  }
  // `key` of the first thing of class `cls`, "none" when there is none.
  std::string first(std::string_view cls, std::string_view key) const {
    for (const EntityBlock& b : all)
      if (value(b, "classname") == cls) return value(b, key);
    return "none";
  }
};

}  // namespace

TEST(both_sides_starts_are_everyones_and_one_spot_is_one_start) {
  const Rewritten r(boxes(), R"({"classname" "worldspawn"}
    {"classname" "info_player_start" "origin" "0 0 500"}
    {"classname" "team_CTF_redspawn" "origin" "0 0 24"}
    {"classname" "team_CTF_redplayer" "origin" "8 0 24"}
    {"classname" "team_CTF_bluespawn" "origin" "400 0 24" "angle" "90"})",
                    "q3");
  CHECK(r.count("info_player_deathmatch") == 2);
  CHECK(r.count("info_player_start") == 0);  // the watchers', up in the air
}

TEST(a_door_keeps_its_name_only_while_something_left_calls_it) {
  constexpr std::string_view kDoors = R"({"classname" "worldspawn"}
    {"classname" "func_door" "model" "*1" "targetname" "a" "key" "2"}
    {"classname" "func_door" "model" "*1" "targetname" "b" "speed" "60"}
    {"classname" "func_button" "model" "*2" "target" "b"}
    {"classname" "func_door_rotating" "model" "*1" "targetname" "c"}
    {"classname" "func_invisible_user" "model" "*2" "target" "c"})";
  const Rewritten r(boxes(), kDoors, "q3");
  CHECK(r.count("func_door") == 2 && r.first("func_door", "targetname").empty());
  CHECK(r.first("func_door", "speed") == "100");
  CHECK(r.first("func_door", "key").empty());
  CHECK(Rewritten::value(r.all.at(2), "targetname") == "b" &&
        Rewritten::value(r.all.at(2), "speed") == "60");
  // On hinges: open for good, so what called it has nothing left to call.
  CHECK(r.count("func_door_rotating") == 0 && r.count("trigger_multiple") == 0);
  const Rewritten two(boxes(), kDoors, "q2");
  CHECK(two.first("func_door_rotating", "distance") == "90" &&
        two.first("func_door_rotating", "targetname") == "c");
  CHECK(two.first("trigger_multiple", "target") == "c");  // laid a hand on: touched
}

TEST(what_breaks_is_broken_or_breaks_by_the_played_rules) {
  constexpr std::string_view kWalls = R"({"classname" "worldspawn"}
    {"classname" "func_explosive" "model" "*1" "health" "50"}
    {"classname" "func_explosive" "model" "*2" "health" "5"}
    {"classname" "func_explosive" "model" "*1" "health" "50" "spawnflags" "64"})";
  const Rewritten three(boxes(), kWalls, "q3");
  CHECK(three.count("func_explosive") == 0 && three.count("func_static") == 1);
  CHECK(three.first("func_static", "model") == "*1");  // the crate stands, the pane is gone
  const Rewritten two(boxes(), kWalls, "q2");
  CHECK(two.count("func_explosive") == 2 && two.count("func_static") == 0);  // a charge's is open
}

TEST(what_the_script_moves_or_takes_away_is_not_there) {
  const Rewritten r(boxes(), R"({"classname" "worldspawn"}
    {"classname" "script_mover" "model" "*1" "scriptname" "gate" "spawnflags" "2"}
    {"classname" "script_mover" "model" "*1" "scriptname" "wall" "spawnflags" "2"}
    {"classname" "script_mover" "model" "*1" "spawnflags" "0"}
    {"classname" "func_static" "model" "*2" "scriptname" "wreck"}
    {"classname" "func_static" "model" "*2" "spawnflags" "1"})",
                    "q1", R"(
    // the gate { remove }
    gate { spawn { wait 50 } trigger open { gotomarker up 40 } }
    wall { spawn { wait 50 } }
    wreck { spawn { remove } })");
  CHECK(r.count("func_static") == 1 && r.first("func_static", "model") == "*1");
}

TEST(a_match_map_gets_the_set_laid_for_it_and_an_unknown_one_a_thing_at_every_other_start) {
  std::string text = R"({"classname" "worldspawn"})";
  for (int i = 0; i < 6; i++)
    text +=
        R"({"classname" "team_CTF_redspawn" "origin" ")" + std::to_string(i * 200) + R"( 0 24"})";
  const Rewritten yard(boxes(), text, "q3");
  CHECK(yard.count("info_player_deathmatch") == 3);
  CHECK(yard.all.size() == 1 + 3 + 3);
  CHECK(yard.first(gc::kRtcwLaidKinds[0].class_name, "origin") == "200 0 15");
  const Rewritten beach(boxes(), text, "q3", {}, "mp_beach");
  CHECK(beach.count("info_player_deathmatch") == 6);
  CHECK(beach.all.size() == 1 + 6 + std::size(gc::kRtcwLaidKinds));
  // Every match map has a whole set, no two things of it on one spot.
  for (const char* map : {"mp_assault", "mp_base", "mp_beach", "mp_castle", "mp_depot",
                          "mp_destruction", "mp_sub", "mp_village"}) {
    std::vector<gc::RtcwLaidItem> set;
    for (const gc::RtcwLaidItem& i : gc::kRtcwLaidItems)
      if (i.map == map) set.push_back(i);
    CHECK(set.size() == std::size(gc::kRtcwLaidKinds));
    for (size_t i = 0; i < set.size(); i++)
      for (size_t k = 0; k < i; k++)
        CHECK(set[i].x != set[k].x || set[i].y != set[k].y || set[i].z != set[k].z);
  }
}

TEST(a_campaign_map_keeps_its_items_and_starts_players_where_its_soldiers_stood) {
  ge::tests::Hall h;
  h.room(0, 0, 0, 1024, 512, 192);
  h.solid(600, 0, 0, 700, 100, 192);
  h.build();
  const Rewritten r(h.map, R"({"classname" "worldspawn"}
    {"classname" "info_player_start" "origin" "64 64 24"}
    {"classname" "ai_soldier" "origin" "900 400 24"}
    {"classname" "ai_soldier" "origin" "70 64 24"}
    {"classname" "ai_soldier" "origin" "650 50 24"}
    {"classname" "ai_marker" "origin" "400 400 24"}
    {"classname" "weapon_mp40" "origin" "300 300 15"})",
                    "q2");
  CHECK(r.count("info_player_start") == 1);
  // The start, the far soldier's post; not the one beside the start, nor the one in the wall.
  CHECK(r.count("info_player_deathmatch") == 2);
  CHECK(r.first("weapon_mp40", "origin") == "300 300 15");
  CHECK(r.count("ai_soldier") == 0 && r.all.size() == 5);
}
