// Tests: Return to Castle Wolfenstein's campaign step over the game
// (games/shooters_edge/rtcw/server/rtcw_campaign_frame.hpp). A small level started: the scripted
// entities' spawn events run, a wait lets a trigger through that reaches another entity and the
// player, a move the entity waits for arrives in later frames, and an objective is met.
//
// ge:summary Tests of Return to Castle Wolfenstein's campaign step: start, frames, moves, triggers
// ge:keywords rtcw campaign-frame gotomarker trigger objectivemet spawn-event
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_frame.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

const char* kEntityScript = R"(lift
{
	spawn
	{
		gotomarker top 100
		accum 0 set 5
	}
	trigger up
	{
		gotomarker top 100 wait
		accum 1 set 7
	}
}
switch
{
	spawn
	{
		wait 500
		trigger lift up
		trigger player go
	}
}
)";

const char* kCastScript = R"(player
{
	trigger go
	{
		objectivemet 1
	}
}
)";

const std::vector<sv::RtcwSpawnPairs> kBlocks = {
    {{"classname", "worldspawn"}},
    {{"classname", "script_mover"}, {"scriptname", "lift"}, {"model", "*1"}, {"origin", "0 0 0"}},
    {{"classname", "path_corner"}, {"targetname", "top"}, {"origin", "0 0 100"}},
    {{"classname", "script_mover"}, {"scriptname", "switch"}, {"model", "*2"}},
    {{"classname", "info_player_start"}, {"origin", "0 0 0"}},
};

// The game a server would set up for the level: the single player half, places from the keys.
struct Fixture {
  sv::RtcwGame game;
  sv::RtcwSpLevel level;
  sv::RtcwCampaign campaign;

  Fixture() {
    sv::rtcw_game_begin(game, gc::kRtcwGameSingle, 1);
    level = sv::rtcw_sp_spawn_level(kBlocks, gc::kRtcwGameSingle);
    for (const sv::RtcwSpEntity& e : level.entities) {
      game.sp[static_cast<size_t>(e.number)] = e;
      sv::RtcwEnt& ent = game.ents[static_cast<size_t>(e.number)];
      ent.r.origin = {e.origin[0], e.origin[1], e.origin[2]};
    }
    game.clients[0].stats[gc::kRtcwStatHealth] = 100;
  }

  const sv::RtcwScript& script(const char* name) const {
    for (const sv::RtcwCampaignScript& cs : campaign.scripts) {
      if (cs.script.name == name) return cs.script;
    }
    return campaign.scripts.front().script;
  }
  int32_t number(const char* script_name) const {
    for (const sv::RtcwSpEntity& e : level.entities) {
      if (e.script_name == script_name) return e.number;
    }
    return -1;
  }
  void frame(int32_t time) {
    game.previous_time = game.level_time;
    game.level_time = time;
    sv::rtcw_campaign_frame(game, campaign);
  }
};

}  // namespace

TEST(level_runs) {
  Fixture f;
  CHECK(f.level.fault.empty());
  const sv::RtcwScriptFile entities(sv::RtcwScriptKind::kEntity, "maps/t.script", kEntityScript);
  const sv::RtcwScriptFile casts(sv::RtcwScriptKind::kCast, "maps/t.ai", kCastScript);
  sv::rtcw_campaign_start(f.game, f.campaign, f.level, entities, casts);
  CHECK(f.campaign.faults.empty());
  CHECK(f.campaign.entity_scripts == 2);
  CHECK(f.campaign.scripts.size() == size_t{3});  // and the player's
  // the lift's spawn ran to its end at once, so its run went back to what it was (no event and
  // no flags: the move it started goes on as the entity's path alone)
  const sv::RtcwScript& lift = f.script("lift");
  CHECK(lift.status.flags == 0u && lift.status.run.event == -1);
  CHECK(lift.counters[0] == 5);
  const sv::RtcwEnt& car = f.game.ents[static_cast<size_t>(f.number("lift"))];
  CHECK(car.s.pos.kind == gc::kRtcwTrLinearStop && car.s.pos.duration == 1000);
  f.frame(500);
  CHECK(lift.status.run.event == -1);  // the switch's wait is not over at 500
  f.frame(550);
  // the switch's trigger reached the lift (whose move waits) and the player's objective
  CHECK(lift.status.run.event == 1 && lift.counters[1] == 0);
  CHECK(f.campaign.mission.met == 1u);
  f.frame(1050);
  CHECK(car.r.origin.z == 50.0f);  // half way up, still held
  CHECK(lift.counters[1] == 0);
  f.frame(1600);
  CHECK(car.r.origin.z == 100.0f);
  CHECK(car.s.pos.kind == gc::kRtcwTrStationary);
  CHECK(lift.counters[1] == 7);
  CHECK(lift.status.run.event == -1);
}

// Out of single player the step does nothing.
TEST(team_game_skips) {
  sv::RtcwGame game;
  sv::rtcw_game_begin(game, 5, 0);
  sv::RtcwCampaign campaign;
  game.level_time = 100;
  sv::rtcw_campaign_frame(game, campaign);
  CHECK(campaign.mission.play_ms == 0);
}
