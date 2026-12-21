// RETURN TO CASTLE WOLFENSTEIN'S CAMPAIGN STEP: the single player half of a level's frame, run
// over the game's state (rtcw_game.hpp) after the level's time has advanced and before the
// entities think.
//
// - **The start** (`rtcw_campaign_start`): every scripted entity's block from the map's entity
//   script and every cast's (and the player's) block from its cast script become scripts, each
//   entity action read once into its command (rtcw_script_entity.hpp) with its names found; the
//   level's secrets and treasure are counted; then every scripted entity gets its `spawn` event,
//   in entity number order, at the level's time.
// - **A frame** (`rtcw_campaign_frame`): the mission's play time ages and its leaving mark moves
//   on; then each scripted entity, in number order, keeps what its run stood at as the frame
//   began, carries on a move under way, and runs on (rtcw_script_run.hpp). Nothing runs while the
//   mission's figures are on the screen. An event that runs to its end at once (most `spawn`
//   events) puts the run back as it was, flags and all, so a move it started beside the script
//   goes on as the entity's path alone, with nothing waiting on its arrival.
// - **The entity commands it does**: `gotomarker` (rtcw_script_mover.hpp: a brush mover or any
//   other entity; beside the script, or held until it arrives), `trigger` (the named cast, the
//   player, or the scripted entity gets the event; the trigger holds when it changed its own
//   run), `missionsuccess`, `missionfailed` and the run's own actions. A cast's `trigger`,
//   `objectivemet`, `missionfailed` and `changelevel` too. Every other command finishes at once
//   and is counted in `waiting` until the step that does it lands (the cast's moves and fights,
//   sounds, animations, cameras).
//
// ge:summary Return to Castle Wolfenstein's campaign step over the game: scripts started and run
// ge:keywords rtcw campaign campaign-frame rtcw_campaign_frame rtcw_campaign_start level-script
// ge:keywords gotomarker trigger missionsuccess missionfailed spawn-event script-frame
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign.hpp"
#include "shooters_edge/rtcw/server/rtcw_game.hpp"
#include "shooters_edge/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_run.hpp"

namespace shooters_edge::server {

// One script and what the campaign keeps beside it.
struct RtcwCampaignScript {
  RtcwScript script;
  int32_t number = -1;  // its entity (the player: slot 0)
  // An entity script's commands, one per action, in order; `first[e]` is event e's first.
  std::vector<RtcwEntityCommand> commands;
  std::vector<int32_t> first;
};

struct RtcwCampaign {
  RtcwMission mission;
  std::vector<RtcwCampaignScript> scripts;      // the entities' (by number), then the casts'
  std::vector<int32_t> script_of;               // by entity number: its script, -1 for none
  std::vector<int32_t> number_of;               // by the level's entity index: its number
  int32_t entity_scripts = 0;                   // the first scripts are the entities'
  RtcwLeaveNow leave = RtcwLeaveNow::kNothing;  // what the last frame's mission tick said
  int32_t waiting = 0;                          // commands finished at once, their step not in yet
  std::vector<std::string> faults;              // scripts that could not go on
  ge::core::Rng rng = ge::core::make_rng(1);
};

// The level's scripts set up from its spawned entities (`level`, already in `game.sp`) and its two
// script files, and every scripted entity sent its `spawn` event.
void rtcw_campaign_start(RtcwGame& game, RtcwCampaign& campaign, const RtcwSpLevel& level,
                         const RtcwScriptFile& entity_file, const RtcwScriptFile& cast_file);

// One frame of the campaign at `game.level_time`.
void rtcw_campaign_frame(RtcwGame& game, RtcwCampaign& campaign);

}  // namespace shooters_edge::server
