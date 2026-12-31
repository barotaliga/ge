// The team chat's words for Quake III Arena's own bots: the numbers the bot folder's headers give
// each match context, message, subtype and variable by name (read into `Q3Brains::team_words`),
// and the helpers that read a heard line by them, shared by the team's orders
// (q3_brain_team.cpp), the patrols, check points and leading (q3_brain_patrol.cpp) and Team
// Arena's voice orders (q3_brain_voice.cpp). Internal to those three files.
//
// ge:summary Quake III Arena's bots' team chat words by their header names, and the shared readers
// ge:keywords q3 bot-brain team-chat match-words heard-orders checkpoints patrol
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"

namespace shooters_edge::server::detail::q3_brain_words {

// The team chat's numbers, by their names in the bot folder's headers (match.h, syn.h).
enum Word : uint8_t {
  kCtxMisc,
  kCtxTeamChat,
  kCtxFlags,
  kCtxTime,
  kCtxMate,
  kCtxAddressee,
  kCtxReply,
  kMsgNewLeader,
  kMsgEnterGame,
  kMsgHelp,
  kMsgAccompany,
  kMsgDefend,
  kMsgRushBase,
  kMsgGetFlag,
  kMsgLeads,
  kMsgStopsLeading,
  kMsgWhoLeads,
  kMsgWhatDoing,
  kMsgJoinSquad,
  kMsgLeaveSquad,
  kMsgDismiss,
  kMsgCamp,
  kMsgGetItem,
  kMsgKill,
  kMsgReturnFlag,
  kMsgWhatOrder,
  kMsgWhichSquad,
  kMsgLikes,
  kMsgSuicide,
  kMsgMe,
  kMsgEveryone,
  kMsgSeveral,
  kMsgMinutes,
  kMsgSeconds,
  kMsgForever,
  kMsgLongTime,
  kMsgWhile,
  kMsgWhisper,
  kMsgFlag,
  kStNearItem,
  kStAddressed,
  kStTime,
  kStHere,
  kStThere,
  kStI,
  kStGotFlag,
  kStCaptured,
  kStReturned,
  kStDefender,
  kStAttacker,
  kStRoamer,
  kVarName,
  kVarFlag,
  kVarAddressee,
  kVarItem,
  kVarMate,
  kVarEnemy,
  kVarKeyArea,
  kVarTime,
  kVarMore,
  kVarSquad,
  kSynRed,
  kSynBlue,
  kMsgAttackBase,
  kMsgHarvest,
  kSynObeliskRed,
  kSynObeliskBlue,
  kSynCubesRed,
  kSynCubesBlue,
  kMsgWhereAreYou,
  kMsgNewFormation,
  kMsgFormationPlace,
  kMsgFormationSpace,
  kStFeet,
  kVarNumber,
  kCtxPatrolPlaces,
  kMsgPatrol,
  kMsgPatrolPlace,
  kMsgCheckPoint,
  kMsgLeadTheWay,
  kStMore,
  kStBack,
  kStReverse,
  kStSomeone,
  kVarPosition,
  kVarPointName,
  kWords,
};

inline constexpr std::array<std::string_view, kWords> kWordNames = {
    "MTCONTEXT_MISC",
    "MTCONTEXT_INITIALTEAMCHAT",
    "MTCONTEXT_CTF",
    "MTCONTEXT_TIME",
    "MTCONTEXT_TEAMMATE",
    "MTCONTEXT_ADDRESSEE",
    "MTCONTEXT_REPLYCHAT",
    "MSG_NEWLEADER",
    "MSG_ENTERGAME",
    "MSG_HELP",
    "MSG_ACCOMPANY",
    "MSG_DEFENDKEYAREA",
    "MSG_RUSHBASE",
    "MSG_GETFLAG",
    "MSG_STARTTEAMLEADERSHIP",
    "MSG_STOPTEAMLEADERSHIP",
    "MSG_WHOISTEAMLAEDER",
    "MSG_WHATAREYOUDOING",
    "MSG_JOINSUBTEAM",
    "MSG_LEAVESUBTEAM",
    "MSG_DISMISS",
    "MSG_CAMP",
    "MSG_GETITEM",
    "MSG_KILL",
    "MSG_RETURNFLAG",
    "MSG_WHATISMYCOMMAND",
    "MSG_WHICHTEAM",
    "MSG_TASKPREFERENCE",
    "MSG_SUICIDE",
    "MSG_ME",
    "MSG_EVERYONE",
    "MSG_MULTIPLENAMES",
    "MSG_MINUTES",
    "MSG_SECONDS",
    "MSG_FOREVER",
    "MSG_FORALONGTIME",
    "MSG_FORAWHILE",
    "MSG_CHATTELL",
    "MSG_CTF",
    "ST_NEARITEM",
    "ST_ADDRESSED",
    "ST_TIME",
    "ST_HERE",
    "ST_THERE",
    "ST_I",
    "ST_GOTFLAG",
    "ST_CAPTUREDFLAG",
    "ST_RETURNEDFLAG",
    "ST_DEFENDER",
    "ST_ATTACKER",
    "ST_ROAMER",
    "NETNAME",
    "FLAG",
    "ADDRESSEE",
    "ITEM",
    "TEAMMATE",
    "ENEMY",
    "KEYAREA",
    "TIME",
    "MORE",
    "TEAMNAME",
    "CONTEXT_CTFREDTEAM",
    "CONTEXT_CTFBLUETEAM",
    "MSG_ATTACKENEMYBASE",
    "MSG_HARVEST",
    "CONTEXT_OBELISKREDTEAM",
    "CONTEXT_OBELISKBLUETEAM",
    "CONTEXT_HARVESTERREDTEAM",
    "CONTEXT_HARVESTERBLUETEAM",
    "MSG_WHEREAREYOU",
    "MSG_CREATENEWFORMATION",
    "MSG_FORMATIONPOSITION",
    "MSG_FORMATIONSPACE",
    "ST_FEET",
    "NUMBER",
    "MTCONTEXT_PATROLKEYAREA",
    "MSG_PATROL",
    "MSG_PATROLKEYAREA",
    "MSG_CHECKPOINT",
    "MSG_LEADTHEWAY",
    "ST_MORE",
    "ST_BACK",
    "ST_REVERSE",
    "ST_SOMEONE",
    "POSITION",
    "NAME",
};

// The brain's clock; text the same but for case; whether the mind leads its team; its hands.
float now_of(const Q3Brains& br);
bool same_text(std::string_view a, std::string_view b);
bool leads(const Q3Brains& br, const Q3Mind& m);
Q3BotHands& hands_of(Q3Brains& br, const Q3Mind& m);

// A word's number in the bot folder (-1 when it lacks it); a match of message `w`; a match with
// subtype `w`; a match's variable `w` as text; `text` matched in context `w`.
int32_t word(const Q3Brains& br, Word w);
bool is(const Q3Brains& br, const Q3ChatMatch& match, Word w);
bool has(const Q3Brains& br, const Q3ChatMatch& match, Word w);
std::string var(const Q3Brains& br, const Q3ChatMatch& match, Word w);
bool find(const Q3Brains& br, std::string_view text, Word context, Q3ChatMatch& match);
// A player by (part of) the name said, on the mind's team or the enemy's (-1: none).
int32_t find_player(const Q3Brains& br, const Q3Mind& m, std::string_view name, bool enemy);
// Whether a heard order is for this bot (from a team mate; to it, its squad or everyone).
bool for_me(Q3Brains& br, const Q3Mind& m, const Q3ChatMatch& match);
// The time an order names, as the clock's time it ends (0: none named).
float order_ends(Q3Brains& br, const Q3ChatMatch& match);
// An item, a place or one of the mind's check points named in an order, as a goal.
bool goal_named(const Q3Brains& br, const Q3Mind& m, const std::string& name, Q3BotGoal& goal);
// A player's spot as a goal; false when the bot does not see him or he stands in no area.
bool player_goal(Q3Brains& br, int32_t n, Q3BotGoal& goal);
// A line of its chat file told to one player; a plain line said to its team.
void tell(Q3Brains& br, Q3Mind& m, std::string_view kind, const std::vector<std::string>& words,
          int32_t to);
void say_team_plainly(Q3Brains& br, const Q3Mind& m, const std::string& line);
// The task an order begins: `until` from the order (0: the task's own `usual` time).
void ordered(Q3Brains& br, Q3Mind& m, Q3Task task, int32_t asker, float until, float usual,
             bool remember);

// The orders q3_brain_patrol.cpp hears: a check point named, a patrol, leading a mate the way.
void hear_checkpoint(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match);
void hear_patrol(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match);
void hear_lead(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match);

}  // namespace shooters_edge::server::detail::q3_brain_words
