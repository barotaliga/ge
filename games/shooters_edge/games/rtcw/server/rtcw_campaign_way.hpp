// A SINGLE PLAYER CHARACTER'S WAY OVER THE LEVEL, as the campaign step runs it over the game's
// state: the straight run at what it chases (rtcw_cast_run.hpp) and the look for what blocks it
// after a move over its bot map (rtcw_cast_block.hpp), both trials of its body in the level's
// entity space as the capsule a single player body is.
//
// - **The straight run** (`rtcw_campaign_run_straight`): tried on the ground, by a slow runner or
//   along a clear line to what it chases; a client, an entity that is not a mover at rest and a
//   scripted mover stop the trial.
// - **The blocked look** (`rtcw_campaign_look_blocked`): the blockers are the player, the joined
//   characters (by their slot's keep), scripted movers and other entities; the route times are
//   the character's bot map's; a character asked to step aside searches with no goal; the script
//   hears `blocked` naming the blocker. Stepping aside takes its hands (a jump when its move stood
//   it on an obstacle) and its view.
// - **The run at an enemy** (`rtcw_campaign_run_at`): when a line reaches it and a trial of the
//   body, holding one way, touches it. Close to an enemy that stands still with a corner between
//   them, it sidles too, right for two seconds in six and left for the rest.
// - **The first point seen** (`rtcw_campaign_first_seen`): where a character looks when it cannot
//   get to what it looks into.
//
// ge:summary Return to Castle Wolfenstein's character way: the straight run and the blocked look
// ge:keywords rtcw cast straight-run blocked avoid step-aside campaign-frame first-seen
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gen3/bot_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_block.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_sight.hpp"

namespace shooters_edge::server {

// The straight run at what the character in `slot` chases (`of`: what its hands are made from),
// when it tries one and its trial is taken: then `hands` run at it and it looks along the run.
bool rtcw_campaign_run_straight(const RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                int32_t slot, const RtcwHandsOf& of, ge::gen3::BotHands& hands);

// The run straight at the client in `enemy`, when its trial is taken: then `hands` run at it and it
// looks along the run.
bool rtcw_campaign_run_at(const RtcwGame& game, RtcwCampaign& c, int32_t slot,
                          const RtcwHandsOf& of, int32_t enemy, ge::gen3::BotHands& hands);

// Where the character in `slot` gets in `frame_ms` with the last command it made, stopping on the
// client `hit`.
RtcwPredict rtcw_campaign_carry_on(const RtcwGame& game, const RtcwCampaign& c, int32_t slot,
                                   int32_t frame_ms, int32_t hit, int32_t runs = 1);

// Where `runs` moves of `run_ms` get the character in `slot`, the first along `dir` and the rest
// straight for the client `enemy`, stopping on it.
RtcwPredict rtcw_campaign_swerve(const RtcwGame& game, const RtcwCampaign& c, int32_t slot,
                                 const RtcwHandsOf& of, ge::shooter::Vec3f dir, int32_t runs,
                                 int32_t run_ms, int32_t enemy);

// The level's entity space as sight reads it (`game.space` there, and `game` outliving it).
RtcwSightWorld rtcw_campaign_sight(const RtcwGame& game);

// Whether `entity` is a prop (a chair, a crate) not broken yet.
bool rtcw_campaign_live_prop(const RtcwGame& game, int32_t entity);

// The character's script hearing `blocked` naming the client in `entity`: true when it takes it.
struct RtcwBlockedEar {
  void* ctx = nullptr;
  bool (*heard)(void* ctx, int32_t slot, int32_t entity) = nullptr;
};

// After a move over its bot map towards `goal` (`on_obstacle`: the move stood it on one), the
// look of the character in `slot` for what blocks it. `bodies`, here and below: the frame's.
void rtcw_campaign_look_blocked(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast,
                                int32_t slot, const RtcwHandsOf& of, const RtcwMoveGoal& goal,
                                bool on_obstacle, std::span<const RtcwWatchBody> bodies,
                                RtcwBlockedEar ear);

// The character in `entity` asked to make way: true when it found somewhere, which it then walks to
// for a second. A follower asked `kOnWay` looks on towards its leader.
enum class RtcwAside : uint8_t { kAnywhere, kOnWay };
bool rtcw_campaign_ask_aside(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
                             int32_t entity, RtcwAside to);

// The end of the way off the character in `slot` finds, with no goal, furthest from the danger it
// runs from: false when it finds none, or searched just now.
bool rtcw_campaign_way_off(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
                           int32_t slot, ge::shooter::Vec3f& at);

// The first point of the route from `from` towards `viewer` that the character's bot map's route
// cache says it sees from there (gen3's bot_first_seen, with the ways a character may use): false
// when it has no bot map or route cache, or there is none.
bool rtcw_campaign_first_seen(RtcwCampaign& c, const RtcwCampaignCast& cast,
                              ge::shooter::Vec3f from, ge::shooter::Vec3f viewer,
                              ge::shooter::Vec3f& at);

// What a character finds in the brush mover `entity` it touched (rtcw_cast_uses).
RtcwTouchedMover rtcw_campaign_touched_mover(const RtcwGame& game, int32_t entity);

}  // namespace shooters_edge::server
