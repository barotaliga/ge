// A SINGLE PLAYER CHARACTER OUT OF ITS ENEMY'S SIGHT, as the campaign step runs it over the
// game's state: where it hides, how it hides there, how it hunts an enemy it lost and how it waits
// for one in ambush, and the spots it attacks from.
//
// - **A place to hide** (`rtcw_campaign_find_cover`): where it stands, when it can hit its enemy
//   standing but not crouched and the enemy would not see it crouched; else the kit's search of
//   its bot map from the enemy's place (gen3/bot_spots.hpp), each place asked against the enemy's
//   sight. A character its script holds in its place has none.
// - **Taking cover** (`rtcw_campaign_take_cover`): it runs to its place, shooting at an enemy it
//   can hit, or that can hit or sees it, on its way; there, such an enemy makes it fight. A place
//   its enemy sees from where it was last seen is given up for another, and with none left it
//   fights. Its run is given up when it fails, is blocked, would touch someone or closes in on a
//   near enemy, and once ends early when neither it nor its next steps are seen. In its place it
//   stays 2 to 4 seconds, crouched if it crouches at all, reloads, moves when asked aside, and
//   comes out sooner at an enemy whose weapon is busy.
// - **The hunt** (`rtcw_campaign_hunt`, rtcw_cast_cover.hpp): along the enemy's trail, crouched if
//   it crouches at all, fighting whoever it can hit, and calmer after 8 seconds without a sight
//   of its enemy; at the trail's end it waits in ambush. One that cannot get there goes idle.
// - **The ambush** (`rtcw_campaign_ambush`): out of sight of where its enemy was last known, it
//   stays for good, facing where the enemy really is, until it can hit an enemy, or one sees or
//   can hit it, or it sees one it can go after. Nothing else it hears or sees moves it.
// - **A spot to attack from** (`rtcw_campaign_to_attack_spot`): chasing with a gun, it looks every
//   half a second to a second for a place within 512 that hits its enemy, one character a frame,
//   and goes there for up to 2 seconds; having been there it does not look for 12.
// - **Diving in**: shot at on its way, one whose figure can throws itself the last stretch
//   (rtcw_campaign_roll.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters taking cover, hunting and lying in ambush
// ge:keywords rtcw cast take-cover hide hiding-place hunt ambush attack-spot campaign-frame
// ge:skill shooter
// ge:test tests/rtcw_campaign_cover_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// Finds where to hide from what stands in `from_slot` (a client, or the entity it runs from) at
// `from`: its cover's place. With nowhere to hide from the danger it runs from, a way off.
bool rtcw_campaign_find_cover(const RtcwThinker& t, int32_t from_slot, ge::shooter::Vec3f from);

void rtcw_campaign_take_place(const RtcwThinker& t, ge::shooter::Vec3f at);
// A move over its bot map to `at`, where the client in `entity` stands (-1: none): false when it
// failed.
bool rtcw_campaign_move_to(const RtcwThinker& t, ge::shooter::Vec3f at, int32_t entity);
// Slows it to stop `reach` short of a place `left` away.
void rtcw_campaign_slow_for(const RtcwThinker& t, float left, float reach);

// Hides from its enemy at `from`, to think of cover again `least` to `least + spread` ms on: false
// when there is nowhere to.
bool rtcw_campaign_hide(const RtcwThinker& t, ge::shooter::Vec3f from, int32_t least,
                        int32_t spread);
void rtcw_campaign_take_cover_start(const RtcwThinker& t);
void rtcw_campaign_take_cover(const RtcwThinker& t);

void rtcw_campaign_hunt_start(const RtcwThinker& t);
void rtcw_campaign_hunt(const RtcwThinker& t);

// Waits in ambush, hidden from its enemy at `from`, or where it is.
void rtcw_campaign_ambush_from(const RtcwThinker& t, ge::shooter::Vec3f from);
// Waits in the place it found, for an enemy to come back to `watch`.
void rtcw_campaign_ambush_start(const RtcwThinker& t, ge::shooter::Vec3f watch);
void rtcw_campaign_ambush(const RtcwThinker& t);

// Its way to a spot to attack its enemy from: false when it has none.
bool rtcw_campaign_to_attack_spot(const RtcwThinker& t);

}  // namespace shooters_edge::server
