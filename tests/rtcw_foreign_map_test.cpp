// Another game's map rewritten for a match of Return to Castle Wolfenstein
// (games/rtcw/server/rtcw_foreign_map.hpp): the starts made two sides, items by role, doors, lifts,
// pads and chains said in this game's words, and what no match can be played on refused.
//
// ge:summary Tests of a Quake, Quake II or Quake III Arena map's entities as RtCW's
// ge:summary match reads them
// ge:keywords rtcw foreign-map remix entity-text sides item-roles lift jump-pad target_delay test
// ge:skill shooter classic
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_foreign_map.hpp"

namespace {

namespace br = ge::bsp;
namespace sv = shooters_edge::server;

constexpr std::string_view kWorld =
    "{\n\"classname\" \"worldspawn\"\n\"message\" \"The Yard\\nAgain\"\n}\n";
constexpr std::string_view kStarts = R"({
"classname" "info_player_deathmatch"
"origin" "-400 0 24"
}
{
"classname" "info_player_deathmatch"
"origin" "400 0 24"
"angle" "180"
}
{
"classname" "info_player_deathmatch"
"origin" "-300 50 24"
}
{
"classname" "info_player_deathmatch"
"origin" "300 50 24"
}
)";

// A floor, and one more brush model, 64 by 64 and 128 high, that things of the map may be.
struct Yard {
  br::Map map;
  sv::RtcwForeignLevel level;
  std::vector<br::Entity> all;
  std::string why;
  bool ok = false;

  Yard(std::string_view game, std::string_view things, std::string_view starts = kStarts) {
    br::BrushWorld world;
    world.models.resize(2);
    const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
    const float low[3] = {-32, -32, 0}, high[3] = {32, 32, 128};
    world.models[0].push_back(br::box_brush(lo, hi));
    world.models[1].push_back(br::box_brush(low, high));
    std::vector<uint8_t> bytes;
    std::string fault;
    CHECK_MSG(br::write_brush_world(world, &bytes, &fault, br::Family::v46), fault);
    CHECK_MSG(br::read_bsp(bytes, &map, &fault), fault);
    map.entity_text = std::string(kWorld) + std::string(starts) + std::string(things);
    CHECK_MSG(br::parse_entities(map.entity_text, &map.entities, &fault), fault);
    ok = sv::rtcw_foreign_level(map, game, "yard", level, why);
    if (ok) CHECK_MSG(br::parse_entities(level.entities, &all, &fault), fault);
  }
  int count(std::string_view kind) const {
    return int(std::ranges::count_if(
        all, [&](const br::Entity& e) { return e.get("classname") == kind; }));
  }
  const br::Entity& the(std::string_view kind) const {
    static const br::Entity none;
    const auto it =
        std::ranges::find_if(all, [&](const br::Entity& e) { return e.get("classname") == kind; });
    CHECK_MSG(it != all.end(), std::string(kind));
    return it != all.end() ? *it : none;
  }
};

}  // namespace

TEST(a_foreign_maps_starts_become_two_sides) {
  const Yard y("q1", "");
  CHECK_MSG(y.ok, y.why);
  // Each start serves the first body and every wave.
  for (const std::string_view kind :
       {"team_CTF_redplayer", "team_CTF_redspawn", "team_CTF_blueplayer", "team_CTF_bluespawn"})
    CHECK(y.count(kind) == 2);
  // The halves lie apart: no start of one side is nearer the other's end.
  for (const br::Entity& e : y.all) {
    const std::string& kind = e.get("classname");
    if (!kind.starts_with("team_CTF_")) continue;
    CHECK(kind.starts_with("team_CTF_red") == e.get("origin").starts_with("-"));
  }
  CHECK(y.count("info_player_deathmatch") == 0);
  CHECK(y.count("info_player_intermission") > 0);
  CHECK(y.the("script_multiplayer").get("scriptname") == "game_manager");
  // The script has the map's own title, with nothing in it that would end the words early.
  CHECK(y.level.script.find("The Yard Again") != std::string::npos);
  CHECK(std::ranges::count(y.level.script, '"') == 2);
  CHECK(y.level.script.find("wm_set_round_timelimit") != std::string::npos);
}

TEST(a_capture_maps_sides_stay_and_its_flags_go) {
  const Yard y("q3", R"({
"classname" "team_CTF_redplayer"
"origin" "0 -300 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "0 300 24"
}
{
"classname" "team_CTF_redflag"
"origin" "0 -400 24"
}
)");
  CHECK_MSG(y.ok, y.why);
  CHECK(y.count("team_CTF_redplayer") == 1);
  CHECK(y.the("team_CTF_redplayer").get("origin") == "0 -300 24");
  CHECK(y.the("team_CTF_bluespawn").get("origin") == "0 300 24");
  CHECK(y.count("team_CTF_redflag") == 0);
}

TEST(each_games_items_become_ours_by_role) {
  struct Row {
    std::string_view game, theirs, ours;  // "": left out
  };
  for (const Row& row :
       {Row{"q1", "weapon_rocketlauncher", "weapon_panzerfaust"},
        Row{"q1", "weapon_lightning", "weapon_flamethrower"},
        Row{"q1", "item_artifact_super_damage", ""},
        Row{"q2", "weapon_railgun", "weapon_mauserRifle"},
        Row{"q2", "weapon_chaingun", "weapon_venom"},
        Row{"q2", "weapon_hyperblaster", "weapon_flamethrower"},
        Row{"q3", "weapon_lightning", "weapon_flamethrower"},
        Row{"q3", "weapon_rocketlauncher", "weapon_panzerfaust"},
        Row{"q3", "item_armor_body", "item_armor_body"}, Row{"q3", "item_quad", ""}}) {
    const Yard y(row.game, "{\n\"classname\" \"" + std::string(row.theirs) +
                               "\"\n\"origin\" \"0 0 64\"\n}\n");
    CHECK_MSG(y.ok, y.why);
    if (!row.ours.empty()) CHECK(y.the(row.ours).get("classname") == std::string(row.ours));
    const auto items = std::ranges::count_if(y.all, [](const br::Entity& e) {
      const std::string& kind = e.get("classname");
      return kind.starts_with("weapon_") || kind.starts_with("item_") || kind.starts_with("ammo_");
    });
    CHECK(items == (row.ours.empty() ? 0 : 1));
  }
  // What its own game leaves out of a match is left out here.
  const Yard out("q1",
                 "{\n\"classname\" \"weapon_rocketlauncher\"\n\"spawnflags\" \"2048\"\n"
                 "\"origin\" \"0 0 64\"\n}\n");
  CHECK(out.count("weapon_panzerfaust") == 0);
}

TEST(a_lift_is_a_door_that_opens_upwards_to_who_stands_on_it) {
  const Yard y("q2", "{\n\"classname\" \"func_plat\"\n\"model\" \"*1\"\n\"lip\" \"8\"\n}\n");
  CHECK_MSG(y.ok, y.why);
  const br::Entity& lift = y.the("func_door");
  CHECK(lift.get("approach") == "lift");
  CHECK(lift.get("angle") == "-2");
  CHECK(lift.get("lip") == "8");  // it goes 120 of its 128 down
  CHECK(lift.get("model") == "*1");
}

TEST(a_door_nothing_calls_opens_to_who_comes) {
  constexpr std::string_view kDoor =
      "{\n\"classname\" \"func_door\"\n\"model\" \"*1\"\n\"targetname\" \"gate\"\n}\n";
  const Yard alone("q3", kDoor);
  CHECK_MSG(alone.ok, alone.why);
  CHECK(alone.the("func_door").get("approach") == "thin");
  CHECK(alone.the("func_door").get("targetname").empty());
  const Yard called("q3", std::string(kDoor) +
                              "{\n\"classname\" \"trigger_multiple\"\n\"model\" \"*1\"\n"
                              "\"target\" \"gate\"\n}\n");
  CHECK(called.the("func_door").get("approach").empty());
  CHECK(called.the("func_door").get("targetname") == "gate");
}

TEST(a_push_along_an_angle_aims_at_the_top_of_its_flight) {
  const Yard y("q1",
               "{\n\"classname\" \"trigger_push\"\n\"model\" \"*1\"\n\"angle\" \"-1\"\n"
               "\"speed\" \"80\"\n}\n");
  CHECK_MSG(y.ok, y.why);
  const br::Entity& aim = y.the("info_notnull");
  CHECK(y.the("trigger_push").get("target") == aim.get("targetname"));
  // 800 units a second against 800 a second each second: 400 up from the pad's middle at 64.
  CHECK(aim.get("origin") == "0 0 464");
}

TEST(a_wait_and_a_kill_become_a_chain) {
  const Yard y("q2",
               "{\n\"classname\" \"trigger_once\"\n\"model\" \"*1\"\n\"target\" \"gate\"\n"
               "\"delay\" \"2\"\n\"killtarget\" \"wall\"\n}\n");
  CHECK_MSG(y.ok, y.why);
  const br::Entity& later = y.the("target_delay");
  CHECK(y.the("trigger_once").get("target") == later.get("targetname"));
  CHECK(later.get("delay") == "2");
  CHECK(later.get("target") == y.the("target_kill").get("targetname"));
  CHECK(later.get("target") == y.the("target_relay").get("targetname"));
  CHECK(y.the("target_kill").get("target") == "wall");
  CHECK(y.the("target_relay").get("target") == "gate");
}

TEST(what_no_match_can_be_played_on_is_refused) {
  const Yard nowhere("q1", "", "");
  CHECK(!nowhere.ok);
  CHECK(nowhere.why.find("no place") != std::string::npos);
  const Yard unknown("doom", "");
  CHECK(!unknown.ok && !unknown.why.empty());
}
