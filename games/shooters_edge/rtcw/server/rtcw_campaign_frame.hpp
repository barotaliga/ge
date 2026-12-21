// RETURN TO CASTLE WOLFENSTEIN'S CAMPAIGN STEP: the single player half of a level's frame, run
// over the game's state (rtcw_game.hpp) after the level's time has advanced and before the
// entities think.
//
// - **The start** (`rtcw_campaign_start`): every scripted entity's block from the map's entity
//   script and the player's block from the cast script become scripts, each entity action read
//   once into its command (rtcw_script_entity.hpp) with its names found; every character is set
//   up from its spawner and its block (rtcw_cast.hpp) and queued to join (rtcw_cast_join.hpp);
//   the level's secrets and treasure are counted; then every scripted entity gets its `spawn`
//   event, in entity number order, at the level's time.
// - **A frame** (`rtcw_campaign_frame`): the mission's play time ages and its leaving mark moves
//   on; the sight pass runs over the player and the joined characters in the entity space
//   (rtcw_cast_watch.hpp: its script events go to the scripts at once, a friend's alarm changes
//   the mood); each awake living character looks out (rtcw_cast_mood.hpp: a query runs on, or the
//   look-out changes its mood and holds the nearest enemy it is aware of; leaving combat with none
//   it goes alert); each living joined character's script runs on, then each scripted entity's,
//   in number order: each keeps what its run stood at as the frame began, carries on a move under
//   way, and runs on (rtcw_script_run.hpp). Nothing runs while the mission's figures are on the
//   screen. An event that runs to its end at once (most `spawn` events) puts the run back as it
//   was, flags and all, so a move it started beside the script goes on as the entity's path alone,
//   with nothing waiting on its arrival. Last, the characters due join: each is seated in its
//   client slot (`rtcw_cast_seat`), its script made, and, unless it waits asleep, sent `spawn`.
// - **The characters' commands**: last, every awake living joined character turns its view
//   towards where it wants to look and makes its client's command (rtcw_cast_hands.hpp), left in
//   `cast_commands` for the game's move to run; the commands stand still until the characters'
//   moves land.
// - **The entity commands it does**: `gotomarker` (rtcw_script_mover.hpp: a brush mover or any
//   other entity; beside the script, or held until it arrives), `trigger` (the named cast, the
//   player, or the scripted entity gets the event; the trigger holds when it changed its own
//   run), `missionsuccess`, `missionfailed` and the run's own actions. A cast's `trigger`,
//   `objectivemet`, `missionfailed`, `changelevel` and `deny` (the event that asked is denied)
//   too. Every other command finishes at once
//   and is counted in `waiting` until the step that does it lands (the cast's moves and fights,
//   sounds, animations, cameras).
//
// ge:summary Return to Castle Wolfenstein's campaign step over the game: scripts started and run
// ge:keywords rtcw campaign campaign-frame rtcw_campaign_frame rtcw_campaign_start level-script
// ge:keywords gotomarker trigger missionsuccess missionfailed spawn-event script-frame cast-join
// ge:keywords sight-pass
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_hands.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_join.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_mood.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_watch.hpp"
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

// What a joined character's hands keep between frames.
struct RtcwCastDrive {
  ge::shooter::Vec3f view, ideal;  // where it looks, where it wants to
  RtcwPace pace;
  ge::gen3::BotHands hands;
};

// One character of the level, from its spawner to its slot.
struct RtcwCampaignCast {
  int32_t spawner = -1;  // the spawner's entity number
  int32_t slot = -1;     // its client slot once joined
  int32_t script = -1;   // its script once joined (none: no block)
  std::string name;      // its `ainame`
  RtcwCastSetup setup;
  RtcwScriptRead read;  // its block in the cast script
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
  std::vector<RtcwCampaignCast> casts;             // in spawn order
  std::vector<int32_t> cast_of;                    // by spawner number: its cast, -1 for none
  std::array<int32_t, kRtcwWatchSlots> cast_in{};  // by client slot: its cast, -1 for none
  RtcwCastQueue queue;
  std::array<RtcwWatchMind, kRtcwWatchSlots> minds{};
  RtcwWatchCursor watch;
  std::array<RtcwMood, kRtcwWatchSlots> moods{};
  std::array<bool, kRtcwWatchSlots> denied{};  // the slot's script denied the last action asked
  std::array<RtcwCastDrive, kRtcwWatchSlots> drives{};
  // Each joined character's command this frame, by client slot, for the game's move to run;
  // `cast_fresh` marks the slots given one this frame.
  std::array<gc::RtcwCommand, kRtcwGameClients> cast_commands{};
  std::array<bool, kRtcwGameClients> cast_fresh{};
};

// The level's scripts set up from its spawned entities (`level`, already in `game.sp`) and its two
// script files, and every scripted entity sent its `spawn` event.
void rtcw_campaign_start(RtcwGame& game, RtcwCampaign& campaign, const RtcwSpLevel& level,
                         const RtcwScriptFile& entity_file, const RtcwScriptFile& cast_file);

// One frame of the campaign at `game.level_time`.
void rtcw_campaign_frame(RtcwGame& game, RtcwCampaign& campaign);

}  // namespace shooters_edge::server
