// RETURN TO CASTLE WOLFENSTEIN'S GUNS AS THE STANDALONE BOTS READ THEM. The brain knows a weapon by
// a number from 1 to 10 and a bit; the game's own ids run to 46, and the two sides carry different
// guns that do the same job. So a number here is a JOB (`RtcwBotGun`): the pistol is the Luger or
// the Colt, whichever its class was handed.
//
// The class tools (dynamite, pliers, syringe, packs, binoculars) and the grenades are no jobs: the
// brain never fights with them. The seat takes them in hand for its side's work (work_rtcw.hpp).
//
// THE PANZERFAUST fires once a charge, like a class tool: until the charge is full it reads as
// empty, so the brain fights with the pistol meanwhile.
//
// ge:summary Return to Castle Wolfenstein's guns by the job they do, as the bots' brain reads them
// ge:keywords sebot-rtcw arsenal rtcw-arsenal rtcwbotgun weapon-number panzerfaust-charge
// ge:keywords rtcw_bot_rounds rtcw_gun_for smg pistol
// ge:skill bots shooter
// ge:test tests/rtcw_sebot_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooterbots/bot_arsenal.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::bots {

struct RtcwBotGun {
  int number = 0;
  const char* name = "";
  int32_t ids[2] = {};  // the game's weapons that do the job; 0: only one does
};

std::span<const RtcwBotGun> rtcw_bot_guns();

bool rtcw_bot_has(const ge::classic::RtcwPlayerState& ps, int32_t weapon);
// The rounds in its clip and beside it; a Panzerfaust's none until `charge_ms` after the last.
int32_t rtcw_bot_rounds(const ge::classic::RtcwPlayerState& ps, int32_t weapon, int32_t charge_ms);
// The weapon `ps` carries for job `number`; 0 when it carries none.
int32_t rtcw_gun_for(const ge::classic::RtcwPlayerState& ps, int number);
// The job `weapon` does; 0 for a tool or a grenade.
int rtcw_job_of(int32_t weapon);

const ge::shooterbots::BotArsenal& rtcw_arsenal();

}  // namespace shooters_edge::bots
