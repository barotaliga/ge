// HEINRICH, THE LAST OF THE CAMPAIGN'S CHARACTERS: his three attacks (rtcw_campaign_blows.hpp
// starts them with the others' own moves), his pace, and his end.
//
// - **The sword**: against an enemy within 60 units always, up to 140 one time in two, one of four
//   strokes. Each lands once, along his view from his hand, at its moment of the clip; all but the
//   straight lunge throw his enemy aside. During the lunge and the side stroke he steps closer.
// - **The stomp**: against an enemy farther off, 12 s apart. 900 ms into the clip his foot comes
//   down: it hurts an enemy under it, his script hears `trigger quake`, and until the clip runs out
//   an enemy on the ground within 1024 units is thrown up and towards him, again each time it
//   lands. An enemy near him by then gets the sword at once.
// - **The dead**: with fewer than three warrior zombies about and some still asleep he raises what
//   is missing, one every 1.2 s, the nearest to his enemy first, each seeing that enemy at once.
// - **The spirits**: with nobody to raise, or by his third attack, he lets the level's spirit
//   spawners loose (`RtcwHeinrich::spirits_loose`, for the game to run them), and makes the raising
//   gesture when the player is out of their circle.
// - **His pace**: he walks when little health is left, for 6 s after a blow, and in turns
//   besides; he runs while a clip has his arms alone.
// - **His end**: Helga and he burst as their fall is over (`RtcwCampaign::bursts`). Shortly before
//   his, every warrior zombie still up is killed.
//
// His script goes nowhere while he does any of the attacks.
//
// ge:summary Return to Castle Wolfenstein's Heinrich: sword, stomp, the dead raised, his end
// ge:keywords rtcw cast boss heinrich sword lunge knockback stomp earthquake raise-dead spirits
// ge:keywords func_bats warrior-zombie own-move burst
// ge:skill shooter
// ge:test tests/rtcw_campaign_heinrich_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// Whether `move` is one of his.
bool rtcw_campaign_is_heinrichs(gc::RtcwCastAttack move);
// It begun: false when it cannot be now.
bool rtcw_campaign_heinrich_start(const RtcwThinker& t, gc::RtcwCastAttack move);
// One think of it.
void rtcw_campaign_heinrich(const RtcwThinker& t);

// Whether the character in `slot` is he and walks now.
bool rtcw_campaign_heinrich_walks(const RtcwGame& game, const RtcwCampaign& c, int32_t slot);

// A frame of a boss lying dead in `slot`.
void rtcw_campaign_boss_lies(RtcwGame& game, RtcwCampaign& c, int32_t slot);

}  // namespace shooters_edge::server
