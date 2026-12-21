// Tests: Return to Castle Wolfenstein's campaign step over the game
// (games/shooters_edge/rtcw/server/rtcw_campaign_frame.hpp). A small level started: the scripted
// entities' spawn events run, a wait lets a trigger through that reaches another entity and the
// player, a move the entity waits for arrives in later frames, and an objective is met.
//
// ge:summary Tests of Return to Castle Wolfenstein's campaign step: start, frames, moves, triggers
// ge:keywords rtcw campaign-frame gotomarker trigger objectivemet spawn-event followcast
// ge:keywords inspect-friendly inspectbodyend stand-idle2
// ge:skill shooter testing
#include <memory>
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

namespace {

const char* kCrowdScript = R"(player
{
	trigger hello
	{
		objectivemet 1
	}
}
hans
{
	spawn
	{
		trigger player hello
		noavoid
		followcast player
	}
}
)";

const std::vector<sv::RtcwSpawnPairs> kCrowd = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}, {"angle", "0"}},
    {{"classname", "ai_soldier"}, {"ainame", "fritz"}, {"origin", "0 300 0"}, {"spawnflags", "1"}},
    {{"classname", "info_player_start"}, {"origin", "200 0 0"}},
};

// A world with nothing in it: every line gets through, no place holds anything; the level's box
// is a cube of 8192 units.
struct Nothing {
  static void cube(void*, int32_t, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) {
    constexpr float kHalf = 4096;
    lo = {-kHalf, -kHalf, -kHalf};
    hi = {kHalf, kHalf, kHalf};
  }
  static sv::RtcwTrace clear(void*, ge::shooter::Vec3f, ge::shooter::Vec3f to, ge::shooter::Vec3f,
                             ge::shooter::Vec3f, int32_t, ge::shooter::Vec3f, ge::shooter::Vec3f,
                             int32_t) {
    return sv::RtcwTrace{.end = to, .normal = {}};
  }
  static int32_t empty(void*, ge::shooter::Vec3f, int32_t, ge::shooter::Vec3f, ge::shooter::Vec3f) {
    return 0;
  }
};

sv::RtcwCollide nothing_there() {
  using G = sv::RtcwSpaceGame;
  return sv::RtcwCollide{nullptr,         &Nothing::cube,
                         &Nothing::clear, &ge::gen3::sweep_box<G>,
                         &Nothing::empty, &ge::gen3::box_contents<G>};
}

}  // namespace

// Characters join a frame at a time into client slots, the awake one's spawn event runs, and once
// in it sees the player and goes into combat.
TEST(casts_join_and_look) {
  sv::RtcwGame game;
  sv::rtcw_game_begin(game, gc::kRtcwGameSingle, 1);
  auto space = std::make_unique<sv::RtcwSpace>();
  ge::gen3::space_clear(*space, nothing_there());
  game.space = space.get();
  const sv::RtcwSpLevel level = sv::rtcw_sp_spawn_level(kCrowd, gc::kRtcwGameSingle);
  CHECK(level.fault.empty());
  for (const sv::RtcwSpEntity& e : level.entities) game.sp[static_cast<size_t>(e.number)] = e;
  sv::RtcwEnt& player = game.ents[0];
  player.s.type = gc::kRtcwTypePlayer;
  player.r.origin = {200, 0, 0};
  player.r.mins = {-18, -18, -24};
  player.r.maxs = {18, 18, 48};
  game.clients[0].view_height = 40;
  game.clients[0].view_angles[1] = 180;
  game.clients[0].stats[gc::kRtcwStatHealth] = 100;
  const sv::RtcwScriptFile entities(sv::RtcwScriptKind::kEntity, "maps/t.script", "");
  const sv::RtcwScriptFile casts(sv::RtcwScriptKind::kCast, "maps/t.ai", kCrowdScript);
  sv::RtcwCampaign c;
  sv::rtcw_campaign_start(game, c, level, entities, casts);
  CHECK(c.faults.empty());
  CHECK(c.casts.size() == size_t{2});
  const int32_t spawner = c.casts[0].spawner;
  struct Step {
    int32_t time;
    int32_t hans_slot, fritz_slot;
    uint32_t met;
  };
  const Step steps[] = {{100, -1, -1, 0}, {350, -1, -1, 0}, {400, 1, 2, 1}};
  for (const Step& s : steps) {
    game.previous_time = game.level_time;
    game.level_time = s.time;
    sv::rtcw_campaign_frame(game, c);
    CHECK(c.casts[0].slot == s.hans_slot);
    CHECK(c.casts[1].slot == s.fritz_slot);
    CHECK(c.mission.met == s.met);  // hans's spawn event reached the player's script
  }
  const sv::RtcwEnt& hans = game.ents[1];
  CHECK(hans.s.number == 1 && hans.s.type == gc::kRtcwTypePlayer);
  CHECK(hans.r.origin.z == 9.0f && hans.r.linked);
  CHECK(game.ents[2].r.linked);  // fritz waits asleep for his script, standing there solid
  CHECK(c.blocks[1].keeps_place && !c.blocks[2].keeps_place);      // hans is asked to step aside
  CHECK(game.ents[static_cast<size_t>(spawner)].r.contents == 0);  // the spawner is gone
  CHECK(game.clients[1].stats[gc::kRtcwStatHealth] > 0);
  // The next frame's pass: the player sees hans, hans (looking the player's way) sees the player.
  game.previous_time = game.level_time;
  game.level_time = 450;
  sv::rtcw_campaign_frame(game, c);
  CHECK(c.minds[1].seen[0].seen_at == 450);
  CHECK(c.minds[0].seen[1].seen_at == 450);
  CHECK(c.minds[1].seen[2].seen_at == 0);  // fritz is asleep
  // Hans holds the player as an enemy from the first sighting and looks out: into combat.
  CHECK(c.minds[1].state == gc::RtcwCastState::kCombat);
  // Holding an enemy he leaves his second idle and his head stops looking round; fritz keeps his.
  CHECK((game.clients[1].entity_flags & (sv::kRtcwFlagStandIdleTwo | sv::kRtcwFlagHeadLook)) == 0);
  CHECK((game.clients[2].entity_flags & sv::kRtcwFlagStandIdleTwo) != 0);
  // The player's move touches the world and hans: hans sees the player at once, nothing to use.
  game.level_time = 470;
  const int32_t touched[] = {gc::kRtcwEntityWorld, 1};
  sv::rtcw_campaign_moved(game, c, 0, touched);
  CHECK(c.minds[1].seen[0].seen_at == 470);
  CHECK(c.uses.empty());
  CHECK(c.moods[1].enemy == 0 && c.moods[1].last_enemy == 0);
  CHECK(c.minds[2].state == gc::RtcwCastState::kRelaxed);
  // Hans has a command for the frame; fritz, asleep, none.
  CHECK(c.cast_fresh[1] && c.cast_commands[1].server_time == 450);
  CHECK(!c.cast_fresh[2] && !c.cast_fresh[0]);
  // Hans's script had him follow the player: a slowing chase to 64. Once he stands within it on
  // the ground he stands by, and faces the player when he has no enemy.
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kChase && c.thinks[1].follow == 0);
  CHECK(c.thinks[1].slow && c.thinks[1].reach == 64);
  game.clients[0].origin[0] = 40;
  player.r.origin = {40, 0, 0};
  game.clients[1].ground_entity = gc::kRtcwEntityWorld;
  game.previous_time = game.level_time;
  game.level_time = 500;
  sv::rtcw_campaign_frame(game, c);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kChaseIdle && c.thinks[1].changed_at == 500);
  // Gone past the reach again: he chases once more.
  game.clients[0].origin[0] = 200;
  player.r.origin = {200, 0, 0};
  game.previous_time = game.level_time;
  game.level_time = 550;
  sv::rtcw_campaign_frame(game, c);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kChase && c.thinks[1].follow == 0);
}

namespace {

const char* kFriendScript = R"(hans
{
	inspectbodyend karl
	{
		objectivemet 1
	}
}
)";

const std::vector<sv::RtcwSpawnPairs> kFriends = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}, {"angle", "0"}},
    {{"classname", "ai_soldier"}, {"ainame", "karl"}, {"origin", "100 0 0"}, {"angle", "180"}},
    {{"classname", "info_player_start"}, {"origin", "-500 0 0"}},
};

}  // namespace

// A character that sees a friend lying dead goes to see it, its script waiting meanwhile; coming
// within reach its script hears `inspectbodyend`.
TEST(cast_goes_to_see_a_dead_friend) {
  sv::RtcwGame game;
  sv::rtcw_game_begin(game, gc::kRtcwGameSingle, 1);
  auto space = std::make_unique<sv::RtcwSpace>();
  ge::gen3::space_clear(*space, nothing_there());
  game.space = space.get();
  const sv::RtcwSpLevel level = sv::rtcw_sp_spawn_level(kFriends, gc::kRtcwGameSingle);
  for (const sv::RtcwSpEntity& e : level.entities) game.sp[static_cast<size_t>(e.number)] = e;
  sv::RtcwEnt& player = game.ents[0];
  player.s.type = gc::kRtcwTypePlayer;
  player.r.origin = {-500, 0, 0};
  game.clients[0].stats[gc::kRtcwStatHealth] = 100;
  const sv::RtcwScriptFile entities(sv::RtcwScriptKind::kEntity, "maps/t.script", "");
  const sv::RtcwScriptFile casts(sv::RtcwScriptKind::kCast, "maps/t.ai", kFriendScript);
  sv::RtcwCampaign c;
  sv::rtcw_campaign_start(game, c, level, entities, casts);
  CHECK(c.faults.empty());
  const auto frame = [&](int32_t time) {
    game.previous_time = game.level_time;
    game.level_time = time;
    sv::rtcw_campaign_frame(game, c);
  };
  for (const int32_t t : {100, 350, 400}) frame(t);
  CHECK(c.casts[0].slot == 1 && c.casts[1].slot == 2);
  // Soldiers stand in their second idle from the start.
  CHECK((game.clients[1].entity_flags & sv::kRtcwFlagStandIdleTwo) != 0);
  game.clients[2].stats[gc::kRtcwStatHealth] = 0;
  game.clients[1].ground_entity = gc::kRtcwEntityWorld;
  int32_t time = 400;
  while (c.thinks[1].func != sv::RtcwCastFunc::kInspectFriend && time < 3000) frame(time += 50);
  CHECK_MSG(c.thinks[1].func == sv::RtcwCastFunc::kInspectFriend, std::to_string(time));
  CHECK(c.idles[1].inspect == 2 && c.thinks[1].follow == 2);
  CHECK(c.minds[1].state == gc::RtcwCastState::kAlert);
  CHECK((c.minds[1].seen[2].marks & sv::kRtcwSeenInspected) != 0);
  CHECK(c.scripts[static_cast<size_t>(c.casts[0].script)].script.pause_until == time + 4000);
  CHECK(c.mission.met == 0u);
  // Its move brings it within reach on the ground: its script hears it reached the body.
  frame(time += 50);
  CHECK(c.idles[1].on_way);
  game.clients[1].origin[0] = 50;
  frame(time + 50);
  CHECK(c.mission.met == 1u);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kInspectFriend && !c.idles[1].on_way);
}

namespace {

const char* kEarScript = R"(hans
{
	inspectsoundstart hans
	{
		objectivemet 1
	}
	bulletimpactsound
	{
		objectivemet 2
	}
	bulletimpact
	{
		objectivemet 3
	}
}
)";

const std::vector<sv::RtcwSpawnPairs> kListener = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}, {"angle", "0"}},
    {{"classname", "info_player_start"}, {"origin", "-1500 0 0"}},
};

}  // namespace

// A character hears a noise beside it: its script hears `inspectsoundstart`, it goes alert, looks
// round until its wait is over and faces as it spawned. Then a bullet strikes near it: its script
// hears `bulletimpact` and `bulletimpactsound`, it faces the strike, then where the shot came from.
TEST(cast_looks_into_a_noise_then_a_bullet) {
  sv::RtcwGame game;
  sv::rtcw_game_begin(game, gc::kRtcwGameSingle, 1);
  auto space = std::make_unique<sv::RtcwSpace>();
  ge::gen3::space_clear(*space, nothing_there());
  game.space = space.get();
  const sv::RtcwSpLevel level = sv::rtcw_sp_spawn_level(kListener, gc::kRtcwGameSingle);
  for (const sv::RtcwSpEntity& e : level.entities) game.sp[static_cast<size_t>(e.number)] = e;
  sv::RtcwEnt& player = game.ents[0];
  player.s.type = gc::kRtcwTypePlayer;
  player.r.origin = {-1500, 0, 0};
  game.clients[0].stats[gc::kRtcwStatHealth] = 100;
  const sv::RtcwScriptFile entities(sv::RtcwScriptKind::kEntity, "maps/t.script", "");
  const sv::RtcwScriptFile casts(sv::RtcwScriptKind::kCast, "maps/t.ai", kEarScript);
  sv::RtcwCampaign c;
  sv::rtcw_campaign_start(game, c, level, entities, casts);
  CHECK(c.faults.empty());
  int32_t time = 0;
  const auto frame = [&](int32_t t) {
    time = t;
    game.previous_time = game.level_time;
    game.level_time = t;
    sv::rtcw_campaign_frame(game, c);
  };
  for (const int32_t t : {100, 350, 400}) frame(t);
  CHECK(c.casts[0].slot == 1);
  game.clients[1].ground_entity = gc::kRtcwEntityWorld;
  // A noise from the player beside hans: heard, looked into 200 to 499 ms later.
  sv::rtcw_campaign_noise(game, c, {0, {40, 0, 0}, 512, false});
  CHECK(c.moods[1].heard_at >= 600 && c.moods[1].heard_at <= 899);
  while (c.thinks[1].func != sv::RtcwCastFunc::kInspectNoise && time < 1500) frame(time + 50);
  CHECK_MSG(c.thinks[1].func == sv::RtcwCastFunc::kInspectNoise, std::to_string(time));
  CHECK(c.mission.met == 1u && c.moods[1].heard_at == 0);
  CHECK(c.minds[1].state == gc::RtcwCastState::kAlert);
  const int32_t until = time + 4000;
  CHECK(c.hearings[1].wait_until == until);
  CHECK(c.scripts[static_cast<size_t>(c.casts[0].script)].script.pause_until == until);
  // Already there: it looks round.
  frame(time + 50);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kInspectNoise && c.drives[1].ideal.y != 0.0f);
  CHECK(c.hearings[1].hunt_look_at > time);
  while (time <= until) frame(time + 50);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kIdle && c.drives[1].ideal.y == 0.0f);
  // A shot from the player strikes beside hans.
  sv::rtcw_campaign_bullet(game, c, {0, {-1500, 0, 0}, {100, 30, 0}});
  CHECK(c.mission.met == 5u);  // bulletimpact
  CHECK(c.moods[1].impact_at >= time + 100 && c.moods[1].impact_at <= time + 299);
  const int32_t shot = time;
  while (c.thinks[1].func != sv::RtcwCastFunc::kInspectImpact && time < shot + 1000)
    frame(time + 50);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kInspectImpact);
  CHECK(c.mission.met == 7u);                              // bulletimpactsound
  CHECK(c.hearings[1].impact_ignore_until == time + 800);  // its first frame ran at once
  // It turns its view to the strike (renewing its wait), then turns back to where the shot came
  // from and waits 3.5 s.
  while (c.hearings[1].turning && time < shot + 3000) {
    CHECK(c.hearings[1].wait_until == time + 1000);
    frame(time + 50);
  }
  CHECK_MSG(!c.hearings[1].turning, std::to_string(c.drives[1].view.y));
  if (c.hearings[1].look_back) frame(time + 50);
  CHECK(!c.hearings[1].look_back);
  CHECK(c.drives[1].ideal.y == 180.0f);
  CHECK(c.hearings[1].wait_until == time + 3500);
  // A second shot meanwhile goes unheeded.
  sv::rtcw_campaign_bullet(game, c, {0, {-1500, 0, 0}, {100, 30, 0}});
  CHECK(c.mission.met == 7u);
  const int32_t wait = c.hearings[1].wait_until;
  while (time <= wait) frame(time + 50);
  CHECK(c.thinks[1].func == sv::RtcwCastFunc::kIdle && c.drives[1].ideal.y == 0.0f);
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
