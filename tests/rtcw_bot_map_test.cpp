// Return to Castle Wolfenstein's bot maps: how the map's walls that may go are read, and what the
// bots make of a way one of them shuts.
//
// ge:summary Test: Return to Castle Wolfenstein's bot maps, shut ways, walls blown up and gates
// ge:keywords test rtcw match bots bot-map wall gate barbed-wire lever marker shut-area
// ge:skill bots shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using Deed = sv::RtcwBotDeed;

constexpr std::string_view kSpots = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "700 0 24"
}
{
"classname" "team_CTF_redspawn"
"spawnflags" "2"
"origin" "700 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-700 0 24"
}
{
"classname" "team_CTF_bluespawn"
"spawnflags" "2"
"origin" "-700 0 24"
}
{
"classname" "team_CTF_redflag"
"origin" "500 100 20"
}
)";
// A wall of wire across the only way, with what hurts in it.
constexpr std::string_view kWire = R"({
"classname" "func_explosive"
"model" "*1"
"spawnflags" "36"
"target" "barbs"
}
{
"classname" "trigger_hurt"
"model" "*2"
"targetname" "barbs"
"spawnflags" "16"
"dmg" "10"
}
)";
// A gate there, and a lever that lifts it.
constexpr std::string_view kGate = R"({
"classname" "script_mover"
"model" "*1"
"spawnflags" "2"
"scriptname" "gate"
"targetname" "gate"
}
{
"classname" "info_notnull"
"targetname" "up"
"origin" "0 0 160"
}
{
"classname" "func_invisible_user"
"model" "*3"
"target" "pull"
}
{
"classname" "target_script_trigger"
"targetname" "pull"
"scriptname" "puller"
"target" "pulled"
}
)";
constexpr std::string_view kGateScript = R"(gate
{
	spawn
	{
		wait 100
	}
	trigger open
	{
		gotomarker up 400 wait
	}
}
puller
{
	spawn
	{
		wait 100
	}
	trigger pulled
	{
		trigger gate open
	}
}
)";

// Two halves of a hall and an opening between them, for the bots of one side.
struct Hall {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  std::unique_ptr<sv::RtcwMatchBots> bots = std::make_unique<sv::RtcwMatchBots>();
  int32_t now = 1000;

  explicit Hall(std::string_view between, std::string_view script = {}) {
    br::BrushWorld world;
    world.models.resize(4);
    const auto box = [&](size_t model, sh::Vec3f lo, sh::Vec3f hi) {
      const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
      world.models[model].push_back(br::box_brush(a, b));
    };
    box(0, {-900, -400, -32}, {900, 400, 0});
    box(0, {-900, -400, 400}, {900, 400, 416});
    for (const float side : {-1.0f, 1.0f}) {
      const float x = side * 892, y = side * 392, mid = side * 230;
      box(0, {x - 8, -400, 0}, {x + 8, 400, 400});
      box(0, {-900, y - 8, 0}, {900, y + 8, 400});
      box(0, {-16, mid - 154, 0}, {16, mid + 154, 400});
    }
    box(0, {-16, -76, 144}, {16, 76, 400});
    box(1, {-8, -76, 0}, {8, 76, 144});
    box(2, {-12, -76, 0}, {12, 76, 100});
    box(3, {-32, -140, 24}, {-16, -100, 80});
    const std::string entities = std::string(kSpots) + std::string(between);
    std::string fault;
    CHECK_MSG(br::parse_entities(entities, &world.entities, &fault), fault);
    world.entities.erase(world.entities.begin());
    std::vector<uint8_t> file;
    CHECK_MSG(br::write_brush_world(world, &file, &fault, br::Family::v46), fault);
    const sv::RtcwReadFile read = [&](const std::string& path, std::string& bytes) {
      if (path == "maps/hall.bsp")
        bytes.assign(file.begin(), file.end());
      else if (path == "maps/hall.script")
        bytes = script;
      else
        return false;
      return true;
    };
    auto aas = std::make_unique<ge::gen3::Aas>();
    std::vector<std::string> said;
    CHECK_MSG(
        sv::rtcw_bot_map_for("hall", read, {}, *aas, said, fault) != ge::gen3::BotMapFrom::none,
        fault);
    CHECK_MSG(br::read_bsp(file, &map, &fault), fault);
    tracer = std::make_unique<br::BrushTracer>(map);
    rules->set.release = gc::RtcwRelease::kMulti;
    rules->set.game_type = gc::kRtcwGameObjective;
    rules->set.max_clients = 4;
    rules->set.entity_script = script;
    CHECK(sv::rtcw_rules_start(*rules, entities, sv::rtcw_brush_collide(*tracer), now, 3));
    sv::rtcw_match_bots_level(*bots, std::move(aas));
  }
  void joins(int32_t slot, int32_t play_as) {
    CHECK(sv::rtcw_match_bot_joins(*rules, *bots, slot,
                                   {.name = "Bot", .side = "b", .play_as = play_as, .skill = 4}));
  }
  void plays(int32_t ms) {
    std::vector<sv::RtcwBotCommand> commands;
    for (const int32_t until = now + ms; now < until;) {
      rules->out.clear();
      commands.clear();
      sv::rtcw_rules_frame(*rules, now += 50);
      sv::rtcw_match_bots_think(*rules, *bots, commands);
      for (const sv::RtcwBotCommand& c : commands) sv::rtcw_rules_move(*rules, c.slot, c.command);
    }
  }
  int32_t flag() const {
    for (size_t i = 0; i < rules->game.sp.size(); ++i)
      if (rules->game.sp[i].class_name == "team_CTF_redflag") return int32_t(i);
    return -1;
  }
  int32_t way() { return sv::rtcw_bot_way(*rules, *bots, {-700, 0, 24}, flag()); }
  Deed deed(int32_t slot) const { return bots->all[size_t(slot)].goal.deed; }
  bool stolen() const { return rules->game.clients[2].powerups[gc::kRtcwMpPowerRedflag] != 0; }
};

}  // namespace

// The way is shut while the wire stands: a bot throws its grenades at it, and goes for the
// objective behind it once it is gone.
TEST(rtcw_bot_map_wire_is_blown_up) {
  Hall h(kWire);
  h.joins(2, gc::kRtcwMpEngineer);
  h.plays(700);
  CHECK(h.way() == -1);
  h.plays(700);
  CHECK(h.deed(2) == Deed::kClear);
  for (int i = 0; i < 60 && h.way() < 0; ++i) h.plays(500);
  CHECK(h.bots->all[2].tossed > 0);
  CHECK(h.way() > 0);
  for (int i = 0; i < 40 && !h.stolen(); ++i) h.plays(250);
  CHECK(h.stolen());
}

// A gate shuts it: a bot pulls the lever.
TEST(rtcw_bot_map_gate_is_opened) {
  Hall h(kGate, kGateScript);
  h.joins(2, gc::kRtcwMpMedic);
  h.plays(700);
  CHECK(h.way() == -1);
  for (int i = 0; i < 60 && h.way() < 0; ++i) h.plays(500);
  CHECK(h.bots->all[2].pulled == 1);
  CHECK(h.way() > 0);
  for (int i = 0; i < 40 && !h.stolen(); ++i) h.plays(250);
  CHECK(h.stolen());
}

// A leap that ends further from its goal than it began is remembered: the second time it lets the
// thing be, as there is no way round.
TEST(rtcw_bot_map_leap_missed_twice) {
  Hall h("");
  h.joins(2, gc::kRtcwMpMedic);
  h.plays(1400);
  const sv::RtcwBot& bot = h.bots->all[2];
  CHECK(h.deed(2) == Deed::kSteal);
  const int32_t opening = sv::rtcw_bot_ground(*h.bots->aas, {0, 0, 24}).area;
  for (int missed = 1; missed <= 2; ++missed) {
    CHECK(bot.gave_up == 0);
    // From where it never was, with no way left to go.
    h.bots->all[2].leap.forget();
    h.bots->all[2].leap.see(
        {.on_feet = true, .place = -1, .leap_to = opening, .left = 0, .goal = h.flag()});
    h.plays(50);
  }
  CHECK(bot.gave_up == 1 && !h.bots->bad_ways.barred(opening));
  h.plays(1000);
  CHECK(h.deed(2) != Deed::kSteal);
}

// Which blocks are walls that may go: by what takes them away, not by what a shot breaks.
TEST(rtcw_bot_map_blocks_read) {
  struct Row {
    const char *block, *becomes;
  };
  static constexpr Row kRows[] = {
      {R"({ "classname" "func_explosive" "health" "10" })", "func_explosive"},
      {R"({ "classname" "func_explosive" "health" "10" "spawnflags" "32" })", "func_door"},
      {R"({ "classname" "func_explosive" "target" "rubble" })", "func_door"},
      {R"({ "classname" "script_mover" })", "script_mover"},
      {R"({ "classname" "script_mover" "spawnflags" "2" })", "func_door"},
      {R"({ "classname" "func_static" })", "func_static"},
      {R"({ "classname" "func_static" "scriptname" "junk" })", "func_door"},
      // Low enough to step on; and what a wall leaves behind.
      {R"({ "classname" "func_static" "scriptname" "base" "model" "*1" })", "func_static"},
      {R"({ "classname" "func_static" "targetname" "rubble" "spawnflags" "1" })", "func_static"},
  };
  std::string text, fault;
  for (const Row& row : kRows) text.append(row.block).append("\n");
  std::vector<br::Entity> blocks;
  CHECK_MSG(br::parse_entities(text, &blocks, &fault), fault);
  sv::rtcw_bot_map_blocks(blocks, {4096, 16});
  CHECK(blocks.size() == std::size(kRows));
  for (size_t i = 0; i < blocks.size(); ++i)
    CHECK_MSG(blocks[i].get("classname") == kRows[i].becomes, kRows[i].block);
}

TEST(rtcw_bot_map_markers_of_a_script) {
  constexpr std::string_view kScript = R"(gate // the big one
{
	trigger open
	{
		gotomarker up 400 wait
		//gotomarker gone 10
	}
	trigger close
	{
		gotomarker down 400
		gotomarker up 10
	}
}
other
{
	spawn
	{
		gotomarker aside 10
	}
}
)";
  CHECK(sv::rtcw_bot_map_markers(kScript, "gate") == (std::vector<std::string>{"up", "down"}));
  CHECK(sv::rtcw_bot_map_markers(kScript, "nobody").empty());
}
