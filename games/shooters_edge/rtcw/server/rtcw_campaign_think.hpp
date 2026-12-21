// A SINGLE PLAYER CHARACTER'S THINK, as the campaign step runs it over the game's state: what the
// character does this frame (rests, chases, stands by, goes to see a friend) and its hands.
//
// - **At rest**: a character that fought looks round or faces its last enemy (rtcw_cast_idle.hpp),
//   and steps aside when asked.
// - **Chasing** and **standing by** (rtcw_cast_move.hpp): the straight run when it is taken, else a
//   move over its bot map and the look for what blocks it (rtcw_campaign_way.hpp). Standing by a
//   character it takes the ready stand; by anything else, its second idle when its marks give it
//   one, as when it goes idle.
// - **Going to see a friend** (rtcw_cast_idle.hpp): asked by the look-out, the friend is chased the
//   same way; not reached, it faces the friend. Its script hears `inspectfriendlycombatstart` and
//   `inspectbodyend`.
// - **Looking into a bullet** (rtcw_cast_hear.hpp), asked by the look-out while it rests, chases
//   or stands by: its script waits a second and hears `bulletimpactsound`; where the shot came
//   from out of its sight, it looks to the first point of the route from the shooter towards it
//   that it sees instead (rtcw_campaign_way.hpp). It faces the strike, then the shot's start as it
//   goes alert (refused: back to its script, idle, facing as it spawned), then waits; done, it
//   faces as it spawned unless it ever had an enemy.
// - **Looking into a noise**, asked the same way or while it already looks into one: its script
//   is forced to hear `inspectsoundstart` (a denial leaves it as it was), it goes alert, and its
//   script waits 4 seconds. It goes to the noise over its bot map (crouching unless aggressive
//   over 0.8); one that cannot looks at the first point of the route from the noise that it sees,
//   or gives up facing as it spawned. There its script is forced to hear `inspectsoundend` (a
//   denial hands it back idle). Both events name the character itself, as the original game's do.
// - **The head** looks round at the end of each of those frames when it may (not while it looks
//   into a bullet).
//
// ge:summary Return to Castle Wolfenstein's character think over the game: rest, chase, stand by,
// ge:summary go to see a friend, look into a bullet or a noise
// ge:keywords rtcw cast think idle chase chase-idle inspect-friendly campaign-frame headlook
// ge:keywords inspect-bullet-impact inspect-audible-event
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/rtcw/server/rtcw_campaign_frame.hpp"

namespace shooters_edge::server {

// What a character's think asks of the rest of the step: its script hearing an event (whether
// it answers, and whether it denied what asked), one character seeing another at once, and a
// character going alert (false when the change is refused).
struct RtcwCastEar {
  void* ctx = nullptr;
  RtcwMoodAnswer (*event)(void* ctx, int32_t slot, RtcwCastEvent kind,
                          std::string_view params) = nullptr;
  void (*sees)(void* ctx, int32_t viewer, int32_t seen) = nullptr;
  bool (*alert)(void* ctx, int32_t slot) = nullptr;
};

// The name a script event about client slot `slot` gives (`player`, a character's name, or none).
std::string_view rtcw_campaign_name_of(const RtcwCampaign& c, int32_t slot);

// What a character's hands are made from this frame (its walk apart).
RtcwHandsOf rtcw_campaign_hands_of(const RtcwGame& game, const RtcwCampaign& c,
                                   const RtcwCampaignCast& cast, int32_t slot);

// The flags the character in `slot` starts its think with: its head stops looking round, and
// holding an enemy it leaves its second idle.
void rtcw_campaign_think_begins(RtcwGame& game, const RtcwCampaign& c, int32_t slot);

// One think of the character in `slot`.
void rtcw_campaign_think(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                         int32_t slot, const RtcwCastEar& ear);

// The look-out asked the character in `slot` to look into the friend in `friend_slot`.
void rtcw_campaign_inspect_asked(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                 int32_t slot, int32_t friend_slot, const RtcwCastEar& ear);

// The look-out asked the character in `slot` to look into the noise it heard (its hearing's
// `noise_at`), or into the bullet it heard.
void rtcw_campaign_noise_heard(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                               int32_t slot, const RtcwCastEar& ear);
void rtcw_campaign_impact_heard(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                int32_t slot, const RtcwCastEar& ear);

// The character in `slot` goes idle by its own turn; `forget_enemy`: it lets go of its enemy.
void rtcw_campaign_go_idle(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                           int32_t slot, bool forget_enemy);

}  // namespace shooters_edge::server
