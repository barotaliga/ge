// Tests: Return to Castle Wolfenstein's single player spawn
// (games/shooters_edge/games/rtcw/server/rtcw_spawn.hpp). The world must come first and sets the
// level's music, message and gravity; keys set fields in any case and the last one wins, while a
// class's own lookup takes the first; `\n` breaks a line; blocks left out by game type; items
// before the class table, flags only in flag games; a block with no class is noted; numbers start
// past the clients; only non-items carry a level script.
//
// ge:summary Tests of Return to Castle Wolfenstein's single player spawn:
// ge:summary world, fields, filters, classes, numbers
// ge:keywords rtcw spawn spawn-table classname spawn-fields notsingle worldspawn
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace {

namespace sv = shooters_edge::server;
using sv::RtcwSpawnPairs;

RtcwSpawnPairs world() {
  return {{"classname", "worldspawn"}, {"music", "sound/music/x.wav"}, {"gravity", "600"}};
}

}  // namespace

TEST(rtcw_spawn_fields_take_the_last_key_and_lookups_the_first) {
  const RtcwSpawnPairs block = {{"classname", "func_door"},
                                {"SPEED", "100"},
                                {"speed", "250"},
                                {"angle", "90"},
                                {"origin", "1\t-2.5 .5"},
                                {"message", "two\\nlines\\x"},
                                {"light", "300"},
                                {"wait", "-1"},
                                {"time", "7"}};
  const sv::RtcwSpEntity e = sv::rtcw_sp_read_entity(block);
  CHECK(e.class_name == "func_door");
  CHECK(e.speed == 7.0f);  // "time" sets the speed too, and comes last
  CHECK(e.angles[0] == 0 && e.angles[1] == 90.0f && e.angles[2] == 0);
  CHECK(e.origin[0] == 1.0f && e.origin[1] == -2.5f && e.origin[2] == 0.5f);
  CHECK(e.message == "two\nlines\\");
  CHECK(e.wait == -1.0f);
  CHECK(sv::rtcw_sp_spawn_value(block, "Speed") == "100");
  CHECK(sv::rtcw_sp_spawn_value(block, "lip", "8") == "8");
  CHECK(e.pairs.size() == block.size());
}

TEST(rtcw_spawn_leaves_blocks_out_by_game_type) {
  const RtcwSpawnPairs single = {{"classname", "info_null"}, {"notsingle", "1"}};
  const RtcwSpawnPairs free_only = {{"classname", "info_null"}, {"notfree", "1"}};
  const RtcwSpawnPairs team = {{"classname", "info_null"}, {"notteam", "1"}};
  CHECK(sv::rtcw_sp_spawn_left_out(single, 2));
  CHECK(sv::rtcw_sp_spawn_left_out(free_only, 2));  // the campaign is not a team game
  CHECK(!sv::rtcw_sp_spawn_left_out(team, 2));
  CHECK(sv::rtcw_sp_spawn_left_out(team, 5));
  CHECK(!sv::rtcw_sp_spawn_left_out(single, 5));
}

TEST(rtcw_spawn_level_classes_items_and_numbers) {
  const std::vector<RtcwSpawnPairs> blocks = {
      world(),
      {{"classname", "weapon_mp40"}, {"scriptName", "gun"}},
      {{"classname", "info_null"}, {"notsingle", "1"}},
      {{"classname", "func_door"}, {"scriptName", "door1"}},
      {{"classname", "FUNC_DOOR"}},
      {{"classname", "team_CTF_redflag"}},
      {{"classname", "light"}, {"light", "300"}},
      {{"classname", "path_corner"}},
      {{"classname", "ai_soldier"}, {"ainame", "nazi1"}},
  };
  const sv::RtcwSpLevel level = sv::rtcw_sp_spawn_level(blocks, 2);
  CHECK(level.fault.empty());
  CHECK(level.music == "sound/music/x.wav" && level.gravity == 600.0f);
  CHECK(level.dropped == 1);
  CHECK(level.gone == 2);  // the light, and a path corner with no name
  CHECK(level.entities.size() == 3);
  CHECK(level.entities[0].item == 24 && level.entities[0].number == 64);
  CHECK(!level.entities[0].scripted);  // an item never runs a level script
  CHECK(level.entities[1].spawn == sv::kRtcwSpawnFuncDoor && level.entities[1].scripted);
  CHECK(level.entities[1].number == 65);
  CHECK(level.entities[2].spawn == sv::kRtcwSpawnAiSoldier && level.entities[2].ai_name == "nazi1");
  CHECK(level.notes.size() == 1 && level.notes[0] == "FUNC_DOOR has no spawn function");
  // in a flag game the flag spawns; the info_null the campaign leaves out spawns there too, then
  // frees itself like the light and the path corner
  const sv::RtcwSpLevel flags = sv::rtcw_sp_spawn_level(blocks, 4);
  CHECK(flags.entities.size() == 4 && flags.gone == 3);
  sv::RtcwSpEntity marker;
  marker.spawn = sv::kRtcwSpawnAiMarker;
  CHECK(!sv::rtcw_sp_spawn_goes(marker, 2) && sv::rtcw_sp_spawn_goes(marker, 5));
}

TEST(rtcw_spawn_reads_a_maps_text) {
  std::vector<RtcwSpawnPairs> blocks;
  std::string fault;
  CHECK(
      sv::rtcw_read_blocks("{ \"classname\" \"worldspawn\" } // the world\n"
                           "{\n\"classname\" \"light\"\n\"light\" \"300\" }\n",
                           blocks, fault));
  CHECK(blocks.size() == 2 && blocks[1].size() == 2 && blocks[1][1].second == "300");
  CHECK(!sv::rtcw_read_blocks("{ \"classname\" }", blocks, fault) && !fault.empty());
  // A block holds no more than 2048 bytes, each key and value with its end.
  const std::string half(1024 - sizeof "a" - 1, 'x');
  const std::string block = "{ \"a\" \"" + half + "\" \"b\" \"" + half;
  CHECK(sv::rtcw_read_blocks(block + "\" }", blocks, fault));
  CHECK(!sv::rtcw_read_blocks(block + "x\" }", blocks, fault));
}

TEST(rtcw_spawn_needs_the_world_first) {
  CHECK(!sv::rtcw_sp_spawn_level({}, 2).fault.empty());
  CHECK(!sv::rtcw_sp_spawn_level({{{"classname", "info_null"}}}, 2).fault.empty());
  CHECK(sv::rtcw_sp_spawn_level({{{"classname", "WorldSpawn"}}}, 2).gravity == 800.0f);
}

TEST(rtcw_spawn_class_table) {
  CHECK(sv::rtcw_sp_spawn_class("info_player_start") == sv::kRtcwSpawnInfoPlayerStart);
  CHECK(sv::rtcw_sp_spawn_class("script_multiplayer") == sv::kRtcwSpawnScriptMultiplayer);
  CHECK(sv::kRtcwSpawnCount == 167);
  CHECK(sv::rtcw_sp_spawn_class("") == sv::kRtcwSpawnNone);
  for (int i = 1; i < sv::kRtcwSpawnCount; ++i) {
    const auto c = static_cast<sv::RtcwSpawnClass>(i);
    CHECK(sv::rtcw_sp_spawn_class(sv::rtcw_sp_spawn_class_name(c)) == c);
  }
}
