// WHAT THE CAMPAIGN'S CHARACTERS SAY OF THEMSELVES: each kind's own sounds (`RtcwCastRow::sounds`)
// put among the sounds the game plays (`game.anims.sounds`), nothing for a kind that has none.
//
// - **An enemy sighted**: its call, when its script hears `enemysight` of it and does not deny it.
// - **Pain**, each time it shows any, unless the clip it plays spoke for it.
// - **Death**, unless it bursts: a quiet one for a shot in the head, a knife in the back or a
//   scoped rifle's round, a scream in the flame, else its cry.
//
// ge:summary Return to Castle Wolfenstein's campaign voices: sighting, pain and death sounds
// ge:keywords rtcw campaign voice sound-script sight-sound pain-sound death-sound quiet-death
// ge:skill shooter
// ge:test tests/rtcw_campaign_scene_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"

namespace shooters_edge::server {

// The character in `slot` makes its kind's `sound`, heard from `from` (itself unless given).
void rtcw_campaign_voice(RtcwGame& game, const RtcwCampaign& c, int32_t slot,
                         gc::RtcwCastSound sound, int32_t from = -1);
// The one `hurt` killed dies aloud.
void rtcw_campaign_dying_voice(RtcwGame& game, const RtcwCampaign& c, const RtcwHurt& hurt);

}  // namespace shooters_edge::server
