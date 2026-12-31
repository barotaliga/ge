// THE SERVER'S OWN PLAYERS IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein: bots that take a
// side and a class, know what the map is fought over, and play for it.
//
// THE ORIGINAL'S BOTS KNOW NONE OF THIS (they are another game's, never finished, and no map ships
// a bot map), so these are ours: they walk a bot map built from the map itself (gen3/botmap.hpp)
// with the campaign's moves (rtcw_cast_move.hpp) and hands (rtcw_cast_hands.hpp), and everything
// they do goes through a player's command, under a player's rules.
//
// - **What a bot goes for** is weighed anew about once a second (`rtcw_bot_wish`): the first that
//   scores best of: the enemy's objective it carries, to the field that waits for it; its own
//   side's lying loose; an engineer's enemy dynamite to defuse, and enemy ground to blow up; a
//   medic's dead teammate; the enemy's objective to carry off; a flag to take; and, always there, a
//   place of the match to guard. One in three guards by nature where its side has something to
//   lose. The way there counts against each. Every weighing is recorded (`ai::Why`, `goal`).
// - **A way that does not work** (a wall still to be blown up) is given up on for a while, and the
//   next best is gone for: so a side comes to the objective behind the wall only once it is open.
// - **A fight** takes no goal away: a bot shoots at the nearest enemy it sees while it walks. It
//   sees one in front of it, or one close by, after `react_ms`; it turns at the speed of its skill
//   and aims off by as much as its skill leaves, the error wandering.
// - **The tools**: an engineer lays its dynamite at the ground's edge, arms it with the pliers and
//   leaves; the medic's syringe, health packs and the lieutenant's ammunition go to teammates.
// - A bot held up tries the use key, a jump, and a step aside.
//
// - **Shut ways** (rtcw_bot_map.hpp): what a side wants but cannot get to makes it go for what is
//   in the way: a wall that a blast brings down, or a lever that may open a gate.
// - **Blasts** (rtcw_match_bot_arms.hpp): grenades and the lieutenant's smoke go where the throw is
//   foreseen to end near the enemy and away from its own; artillery is called on the far ones.
// - **A mounted gun** near what its side holds is manned for a while.
//
// ge:summary Return to Castle Wolfenstein's multiplayer bots: goals by objective, fights, class
// ge:summary tools
// ge:keywords rtcw match bots bot-goal dynamite capture revive guard rtcw_bot_wish
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ai/why.hpp"
#include "core/prng.hpp"
#include "gen3/aas.hpp"
#include "gen3/bot_ground.hpp"
#include "gen3/bot_move.hpp"
#include "gen3/bot_walls.hpp"
#include "shooterbots/bad_ways.hpp"
#include "shooterbots/goal_weigh.hpp"
#include "shooterbots/held_up.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What a bot goes for.
enum class RtcwBotDeed : uint8_t {
  kNone,
  kDeliver,  // the objective it carries, to its field
  kReturn,   // its side's objective that lies loose
  kDefuse,   // the enemy's armed dynamite
  kBlow,     // the enemy's ground
  kRevive,   // a teammate who lies dead
  kSteal,    // the enemy's objective
  kCapture,  // a flag
  kClear,    // a wall in the way of any of these, to blow up
  kOpen,     // a lever, when a way is shut
  kMan,      // a mounted gun
  kLeave,    // out of the reach of dynamite about to blow
  kGuard,
  kRoam  // on a map with nothing to fight over: to what lies there, and where the enemy sets out
};
std::string_view rtcw_bot_deed_name(RtcwBotDeed deed);

struct RtcwBotGoal {
  RtcwBotDeed deed = RtcwBotDeed::kNone;
  int32_t entity = -1;
  sh::Vec3f at;      // where it goes
  int32_t area = 0;  // the bot map's, there
  sh::Vec3f middle;  // of the thing itself
};

// A thing of the map nobody touches again until then.
struct RtcwBotRest {
  int32_t entity = -1;
  int32_t until_ms = 0;
};

// A grenade or the smoke it is about to throw: at what, and when it lets it be.
struct RtcwBotToss {
  int32_t weapon = 0;   // 0: none
  int32_t entity = -1;  // a player: thrown where they are last seen
  sh::Vec3f at, view;
  int32_t aims_ms = 0, until_ms = 0;
  bool lit = false, lands = false;
};
// A place it calls artillery down on, through the binoculars.
struct RtcwBotCall {
  sh::Vec3f at;
  int32_t since_ms = 0, until_ms = 0;  // 0: none
};

// A way past a wall that stands half out of its place: before it, and behind it.
struct RtcwBotGap {
  ge::gen3::BotBeside way;
  bool through = false;  // it stood before it, and crosses
};

// How its goals are weighed: the worth of each, less a point for a fifth of a second of the way;
// what it goes for already counts for a little more. The four last things it gave up on are left.
inline constexpr ge::shooterbots::GoalRules kRtcwBotGoals{
    .form = ge::shooterbots::GoalForm::less_way,
    .hold = 40,
    .per_second = 5,
    .least = 1,
    .most_left = 4};
// When it is held up, and when it gives up. The hairs keep what falls on a server's frame there,
// whatever a float makes of the clock, and ground gained more than 40 units. What it tries in
// between is the game's own.
inline constexpr ge::shooterbots::HeldRules kRtcwBotHeld{.gained = 40.00001f,
                                                         .held = 0.4f,
                                                         .each = 1000,
                                                         .rounds = 0,
                                                         .longest = 75.01f,
                                                         .stretch = 0,
                                                         .give_up = 5.99f,
                                                         .leave = 25};
inline constexpr float kRtcwBotLeapLost = 1.005f;  // a leap missed: more than a second further off
// Ground bots did not get onto though the map says they can: gone round from the second time on.
inline constexpr ge::shooterbots::BadWayRules kRtcwBotBadWays{.times = 2, .keep = 89.99f};

struct RtcwBot {
  bool in = false;
  std::string side;  // "r" the Axis, "b" the Allies, "" the server's choice
  int32_t play_as = 0, gun = 0;
  int32_t skill = 2;  // 0 to 4
  RtcwCastThink think;
  RtcwCastMove move;
  RtcwBotGoal goal;
  int32_t weighs_ms = 0;  // when it next weighs its goals
  int32_t stays_ms = 0;   // it guards here until then
  // What it goes for, held against the rest, and by entity what it gave up on.
  ge::shooterbots::GoalWeigher goals{kRtcwBotGoals};
  sh::Vec3f view, error;
  int32_t errs_ms = 0;  // when its aim's error next changes
  // The enemy it fights, since when, and when it last saw it.
  int32_t enemy = -1, enemy_since = 0, enemy_seen = 0;
  RtcwBotToss toss;
  RtcwBotCall call;
  int32_t next_toss_ms = 0;                         // when it next thinks of either
  int32_t mans_until = 0;                           // it stays at its mounted gun until then
  ge::shooterbots::HeldUp under_way{kRtcwBotHeld};  // whether it gets on
  int32_t gained_ms = 0;                            // when it last got on, or set out
  ge::shooterbots::LeapWatch leap{kRtcwBotLeapLost};
  int32_t aside_until = 0;
  float aside = 0;  // -1 left, 1 right
  RtcwBotGap gap;   // it squeezes through until then
  int32_t squeezes_until = 0;
  // On another game's map: where it last gave up, how often there, and that it sees no way out.
  sh::Vec3f trapped_at;
  int32_t trapped = 0;
  bool despairs = false;
  // What it did, for whoever watches.
  int32_t reached = 0, gave_up = 0;
  int32_t tossed = 0, called = 0, manned = 0, pulled = 0;
};

// The places on the bot map from which a thing of the map is reached.
struct RtcwBotSpots {
  int32_t entity = -1;
  std::vector<ge::gen3::BotPlace> spots;
};

// A wall of the level that may go or move (rtcw_bot_map.hpp), and where it last was.
struct RtcwBotWall {
  int32_t entity = -1;
  sh::Vec3f at;
  bool seen = false;
};
// A wall some blast brings down, and where one is thrown at it from.
struct RtcwBotTarget {
  int32_t entity = -1;
  sh::Vec3f middle;
  std::vector<ge::gen3::BotPlace> spots;
};

struct RtcwBotCommand {
  int32_t slot = 0;
  ge::classic::RtcwCommand command;
};

struct RtcwMatchBots {
  std::unique_ptr<ge::gen3::Aas> aas;
  std::unique_ptr<ge::gen3::BotLib> lib;
  std::vector<RtcwBotSpots> known;  // of the level's things, each found once
  std::vector<RtcwBotWall> walls;
  ge::gen3::BotMarkedGround ground;  // what the bot map cut out for them
  ge::gen3::BotWalls shut;           // and what is shut to routes, for however many reasons
  ge::shooterbots::BadWays bad_ways{kRtcwBotBadWays};
  std::vector<RtcwBotTarget> targets;
  std::vector<int32_t> vain;        // guns the ways to which nobody can go: left alone
  std::vector<RtcwBotRest> pulled;  // levers just pulled: nobody pulls them again until then
  bool walls_found = false;         // on this start of the level
  int32_t walls_ms = 0;             // when they are next looked at
  std::array<RtcwBot, kRtcwGameClients> all{};
  ge::core::Rng dice = ge::core::make_rng(0x8071);
  int32_t last_ms = 0;
  int32_t think_ms = 0;  // from one thought to the next; between them each repeats its command
  std::vector<RtcwBotCommand> held;  // what they last thought of
};

// The bots walk over `aas` from now on (null: they stand), on a level just started.
void rtcw_match_bots_level(RtcwMatchBots& bots, std::unique_ptr<ge::gen3::Aas> aas);
// The level is started again: what each was doing is forgotten.
void rtcw_match_bots_again(RtcwMatchBots& bots);

struct RtcwBotJoin {
  std::string name;
  std::string side;  // as RtcwBot's
  int32_t play_as = 0, gun = 0, skill = 2;
};
// The bot in the free seat `slot`: connected, begun and on its side. False when the rules refuse.
bool rtcw_match_bot_joins(RtcwGameRules& r, RtcwMatchBots& bots, int32_t slot,
                          const RtcwBotJoin& how);
// Every bot in again, after a restart or on a new level.
void rtcw_match_bots_rejoin(RtcwGameRules& r, RtcwMatchBots& bots);

// After the rules' frame: each bot's command for it, for the server to run as a client's. `why`
// records each bot's decisions by its slot.
void rtcw_match_bots_think(RtcwGameRules& r, RtcwMatchBots& bots, std::vector<RtcwBotCommand>& out,
                           ge::ai::Why* why = nullptr);

// What the bot in `slot` goes for now, held from then on (rtcw_match_bot_goals.cpp).
RtcwBotGoal rtcw_bot_wish(const RtcwGameRules& r, RtcwMatchBots& bots, int32_t slot,
                          ge::ai::Why* why = nullptr);

// The ways a match's bot may use: a character's; on another game's map jump pads
// too, and not through slime.
int32_t rtcw_match_ways(const RtcwGameRules& r);

// The time from `from` to a thing of the map (hundredths of a second) for a bot; -1: no way.
int32_t rtcw_bot_way(const RtcwGameRules& r, RtcwMatchBots& bots, sh::Vec3f from, int32_t entity);

}  // namespace shooters_edge::server
