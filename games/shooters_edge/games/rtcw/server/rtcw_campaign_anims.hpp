// THE CAMPAIGN'S CHARACTERS' BODIES PLAYED: what the campaign has their animation scripts play
// (rtcw_body_anims.hpp over `RtcwGame::anims`), what it tells those scripts, and what a clip does
// to the character while it plays. With no figure worn every clip answers "not played", and the
// character goes on at once.
//
// - **Told each think** (`rtcw_campaign_body_begins`): its alert state, whether it has died once,
//   its health's level (0; 1 from half its first health down; 2 from a quarter), whether its enemy
//   is in front of it or behind.
// - **Pain** (`rtcw_campaign_shows_pain`): no pain while a clip holds its legs or torso, while its
//   weapon is about to fire, or too soon after the last; else rtcw_cast_pain.hpp says whether it
//   shows. Its script then picks the clip by the attacker's weapon, the part struck and whether it
//   is stunned. While the clip plays on its legs, and 250 ms more, it does not think, its view
//   stays and its trigger is let go; one that crouched stays down half a second past that.
// - **Death** (`rtcw_campaign_shows_death`): its script picks the clip by the weapon that struck
//   and the side it struck from.
// - **What its level's script orders** (`rtcw_campaign_anim_order`): `playanim <clip>
//   <legs|torso|both> [holdframe] [times|forever] [target]` plays a clip, facing the target;
//   the script goes on once it is over, and while its legs play the character stays where it is
//   and keeps its view. `forever` never goes on; `holdframe` keeps the last frame until the next
//   order. A clip on the torso alone does not hold the script. `clearanim` stops both clips.
//   `anim_condition <condition> <value>` tells its animation script. `resetscript` (on its second
//   frame) stops the clip its script had it play and what it follows, and lets it move.
//
// ge:summary Return to Castle Wolfenstein's campaign animations: pain, death and scripted clips
// ge:keywords rtcw campaign animation pain death playanim clearanim anim_condition resetscript
// ge:keywords holdframe view-lock health-level enemy-position
// ge:skill shooter
// ge:test tests/rtcw_campaign_anims_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"

namespace shooters_edge::server {

void rtcw_campaign_body_begins(const RtcwThinker& t);

void rtcw_campaign_shows_pain(const RtcwThinker& t, const RtcwHurt& hurt);
void rtcw_campaign_shows_death(RtcwGame& game, const RtcwHurt& hurt);

// The order carried out when it is one of the four above (rtcw_campaign_order's answer).
bool rtcw_campaign_anim_order(const RtcwOrder& o, bool& done, std::string& fault);

// Its view kept by a clip its script plays: `ideal` set to it while the clip has its legs.
void rtcw_campaign_clip_view(RtcwActing& acting, const gc::RtcwPlayerState& ps, int32_t now,
                             ge::shooter::Vec3f& ideal);

}  // namespace shooters_edge::server
