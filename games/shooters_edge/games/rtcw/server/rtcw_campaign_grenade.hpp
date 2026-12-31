// SINGLE PLAYER CHARACTERS AND GRENADES, over the game's state: flushing an enemy out of where it
// hides, and kicking back a grenade thrown at them.
//
// - **Would a throw do** (`rtcw_campaign_judge_throw`): the flight it would have from its hand now
//   (rtcw_missile_path.hpp) is judged by where it bursts: near enough to the enemy's place and in
//   sight of it, but not within one and a half times the blast of itself or within the blast of
//   someone living of its side.
// - **When it flushes** (`rtcw_campaign_flushes`): in combat, no script event running, a grenade
//   in its bag, nobody of the level having begun to within 5 seconds (7 when it stands and
//   fights), nor itself within 3 of its last one, and its enemy's last place 100 to 1400 (2000)
//   away; a weapon its script chose stays in its hands.
// - **Its frame at it** (`rtcw_campaign_flush`): it goes towards its enemy, its eyes on its way and
//   its pitch on the throw, which it tries every frame: too far, it aims lower; short, higher.
//   Once a throw would hit, or land much nearer the enemy than itself, it stands still, its view
//   locked, takes the grenade in hand and throws, trying again each frame until it has left its
//   hand. A throw become dangerous or useless is called off; so is the whole of it when its enemy
//   comes into sight, it gets where the enemy was, or 4 seconds pass.
// - **Kicking one back** (`rtcw_campaign_catches`, asked as it runs from one): a character trained
//   to it goes for an enemy's grenade with more than 1.5 seconds to burn that lands where it can
//   be in time with nothing in between, or that lies near and in its way. One kick begins in 3
//   seconds in the whole level, and nobody goes for a grenade another has gone for.
// - **Its frame at that** (`rtcw_campaign_kick`): it runs to where the grenade lands, shooting as
//   it can; there it kicks it the way it looks, harder the further its enemy is, and the grenade is
//   its own from then on. Too late, blocked, or running into its enemy, it gives up.
//
// ge:summary Return to Castle Wolfenstein's characters and grenades: flush out, judge, kick back
// ge:keywords rtcw cast grenade-flush grenade-kick throw-back lob throw pineapple campaign-frame
// ge:keywords rtcw_campaign_flush rtcw_campaign_kick rtcw_campaign_judge_throw
// ge:skill shooter
// ge:test tests/rtcw_campaign_grenade_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

enum class RtcwThrowEnd : uint8_t { kShort, kHits, kPastIt, kHarms };
struct RtcwThrowJudged {
  RtcwThrowEnd end = RtcwThrowEnd::kShort;
  ge::shooter::Vec3f at;  // where it bursts
};
// `weapon` thrown the way it looks now, at its enemy at `target`.
RtcwThrowJudged rtcw_campaign_judge_throw(const RtcwThinker& t, int32_t weapon,
                                          ge::shooter::Vec3f target);

// Whether `weapon` thrown now at the client in `enemy` harms nobody it should not, nor falls past
// it.
bool rtcw_campaign_throw_safe(const RtcwThinker& t, int32_t weapon, int32_t enemy);

// What it does as it thinks of a grenade.
enum class RtcwFlushFrom : uint8_t {
  kChase,   // going after its enemy
  kLosing,  // standing, its enemy just out of its reach
  kBattle   // standing and shooting
};
// It turns to flushing its enemy out: false when it does not.
bool rtcw_campaign_flushes(const RtcwThinker& t, RtcwFlushFrom from);
void rtcw_campaign_flush(const RtcwThinker& t);
// Whether it throws now, whatever threatens it.
bool rtcw_campaign_throwing(const RtcwThinker& t);

// Running from a grenade it turns to kick it back: false when it does not.
bool rtcw_campaign_catches(const RtcwThinker& t);
void rtcw_campaign_kick(const RtcwThinker& t);

}  // namespace shooters_edge::server
