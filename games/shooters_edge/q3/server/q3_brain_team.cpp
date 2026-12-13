// Quake III Arena's own bots in a team game: the leader and its orders, and what a bot makes of
// what its team says (q3_brain.hpp says what the brain does; q3_brain_tasks.cpp does the tasks).
//
// - **The leader**: a player of the team who has not said he will not lead leads it; with none, a
//   bot that joined in the last ten seconds asks who leads after five to fifteen seconds, then
//   takes the lead itself eight to eighteen seconds later unless someone answered; one that
//   joined later takes it after five to fifteen. A bot led by a player defends its base in a
//   flag game until told otherwise.
// - **Orders** go to each team mate by name as a whispered line of the leader's chat file (to
//   itself it only hears them). In a team game: five seconds after the team's size changed, then
//   every two minutes, the team in pairs (or a pair and three) where one keeps near the other.
//   In a flag game: three seconds after the size or a flag changed, by where the flags are: the
//   mates nearest the base defend it, the farthest take the enemy's flag or keep near the team's
//   carrier, more boldly when nothing was captured for four minutes and the leader switched.
//   Team Arena's one flag the same, two seconds after; its obelisk and cube games five seconds
//   after the size changed, then every thirty seconds. Who does what: q3_brain_plans.cpp.
// - **Heard orders** are the bot folder's match templates over the line: help or keep near a
//   mate, defend or camp at a place or an item, fetch an item, kill an enemy, take the flag, rush
//   home, return the flag, attack the enemy's base, gather cubes (each only where the game has
//   what it needs), leave the order, squads, who leads; an order to everyone, or to nobody
//   by name, is taken by one bot in so many.
//
// ge:summary Quake III Arena's own bots in a team game: the leader, its orders, the orders heard
// ge:keywords q3 bot-brain team-leader team-orders ctf-orders match-templates heard-orders
// ge:keywords q3_brain_obey q3_brain_team whoisteamleader
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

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
  kWords,
};

constexpr std::array<std::string_view, kWords> kWordNames = {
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
};

// Without these no order can be read; the rest only narrow what can.
constexpr std::array<Word, 6> kNeeded = {kCtxTeamChat, kCtxMate, kCtxAddressee,
                                         kCtxReply,    kVarName, kVarMate};

// How long each task lasts unless the order says, seconds.
constexpr float kHelpFor = 60, kAccompanyFor = 600, kDefendFor = 600, kCampFor = 600,
                kGetItemFor = 60, kKillFor = 180, kGetFlagFor = 600, kRushBaseFor = 120,
                kReturnFlagFor = 180;
constexpr float kForAWhile = 10 * 60, kForALongTime = 30 * 60, kForever = 99999999.0f;
constexpr float kKeepFrom = 3.5f * 32;  // units an accompanying bot keeps from its mate
// The leader: when it asks, takes over, gives orders.
constexpr float kJoinedWithin = 10, kAskAfter = 5, kLeadAfter = 5, kLeadAfterAsking = 8,
                kWaitSpread = 10;
constexpr float kTeamOrdersAfter = 5, kTeamOrdersEvery = 120, kFlagOrdersAfter = 3,
                kOneFlagOrdersAfter = 2, kArenaOrdersEvery = 30, kNoCaptureFor = 240,
                kSwitchOdds = 0.4f;
constexpr size_t kGroupsUpTo = 10;  // more than this, a team game's leader groups nobody

float now_of(const Q3Brains& br) { return q3_brain_now(br); }

int32_t word(const Q3Brains& br, Word w) {
  return static_cast<size_t>(w) < br.team_words.size() ? br.team_words[w] : -1;
}
// A subtype's bit, none when the folder lacks it.
int32_t bit(const Q3Brains& br, Word w) { return std::max(0, word(br, w)); }
bool is(const Q3Brains& br, const Q3ChatMatch& match, Word w) {
  const int32_t n = word(br, w);
  return n >= 0 && match.type == n;
}
bool has(const Q3Brains& br, const Q3ChatMatch& match, Word w) {
  return (match.subtype & bit(br, w)) != 0;
}
std::string var(const Q3Brains& br, const Q3ChatMatch& match, Word w) {
  const int32_t n = word(br, w);
  return n >= 0 && n < kQ3ChatVariables ? q3_bot_match_variable(match, n) : std::string();
}
bool find(const Q3Brains& br, std::string_view text, Word context, Q3ChatMatch& match) {
  const int32_t c = word(br, context);
  return c > 0 && q3_bot_find_match(br.lib.chat, text, static_cast<uint32_t>(c), match);
}

bool same_text(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) ==
                  std::tolower(static_cast<unsigned char>(y));
         });
}
bool contains_text(std::string_view text, std::string_view part) {
  return !part.empty() && q3_bot_text_contains(text, part, false) >= 0;
}

const Q3Client& client_of(const Q3Brains& br, int32_t n) { return br.game->clients[n]; }
bool named(const Q3Brains& br, int32_t n) {
  return client_of(br, n).pers.connected != Q3Connected::no && !client_of(br, n).pers.name.empty();
}
int32_t team_of(const Q3Brains& br, int32_t n) { return client_of(br, n).sess.team; }
bool playing(const Q3Brains& br, int32_t n) {
  return named(br, n) && team_of(br, n) != gc::kQ3TeamSpectator;
}

// The player named `name`: exactly first, then any whose name holds it (`side`: only those not on
// the mind's team, for an enemy).
int32_t find_player(const Q3Brains& br, const Q3Mind& m, std::string_view name, bool enemy) {
  for (const bool exact : {true, false})
    for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
      if (!named(br, n) || (enemy && q3_brain_same_team(br, m, n))) continue;
      const std::string shown = q3_brain_shown_name(br, n);
      if (exact ? same_text(shown, name) : contains_text(shown, name)) return n;
    }
  return -1;
}
int32_t mate_named(const Q3Brains& br, const Q3Mind& m, std::string_view name) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n)
    if (named(br, n) && q3_brain_same_team(br, m, n) && same_text(q3_brain_shown_name(br, n), name))
      return n;
  return -1;
}

std::vector<int32_t> team_mates(const Q3Brains& br, const Q3Mind& m) {
  std::vector<int32_t> mates;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n)
    if (playing(br, n) && q3_brain_same_team(br, m, n)) mates.push_back(n);
  return mates;
}

bool leads(const Q3Brains& br, const Q3Mind& m) {
  return !m.leader.empty() && same_text(m.leader, q3_brain_shown_name(br, m.client));
}
// The leader's name still names someone.
bool leader_known(const Q3Brains& br, const Q3Mind& m) {
  return !m.leader.empty() && q3_brain_client_named(br, m.leader) >= 0;
}

Q3BotHands& hands_of(Q3Brains& br, const Q3Mind& m) {
  return br.lib.lib->hands[static_cast<size_t>(m.client)];
}

// A line from its chat file to one player, or heard by itself when the line is its own order.
void tell(Q3Brains& br, Q3Mind& m, std::string_view kind, const std::vector<std::string>& words,
          int32_t to) {
  if (to < 0) return;
  q3_brain_say_now(br, m, kind, words, kQ3SayTell, to);
}
void to_team(Q3Brains& br, Q3Mind& m, std::string_view kind,
             const std::vector<std::string>& words = {}) {
  q3_brain_say_now(br, m, kind, words, kQ3SayTeam);
}
void say_team_plainly(Q3Brains& br, const Q3Mind& m, const std::string& line) {
  if (br.lib.command) br.lib.command(m.client, "say_team " + line);
}

// THE ORDERS A LEADER GIVES.

// A goal's routing time from player `n`'s spot (1 when it stands in no area).
int32_t time_to(Q3Brains& br, int32_t n, const Q3BotGoal& goal) {
  const auto* o = client_of(br, n).ps.origin;
  const sh::Vec3f at{o[0], o[1], o[2]};
  const int32_t area = q3_brain_area(br, at);
  if (area == 0) return 1;
  int32_t time = 0, way = 0;
  return q3_aas_route(br.lib.lib->routes, area, &at, goal.area, q3tfl::kDefault, time, way) ? time
                                                                                            : 0;
}

constexpr int32_t kLikesDefending = 1, kLikesAttacking = 2;

int32_t likes(const Q3Brains& br, int32_t n) {
  const auto& [name, like] = br.likes[static_cast<size_t>(n)];
  return like != 0 && same_text(name, q3_brain_shown_name(br, n)) ? like : 0;
}

// The team, nearest its own flag first; then those who like defending first and those who like
// attacking last.
std::vector<int32_t> mates_by_base(Q3Brains& br, const Q3Mind& m) {
  std::vector<int32_t> mates = team_mates(br, m);
  Q3BotGoal base;
  if (q3_brain_base_goal(br, q3_brain_side(br, m), base)) {
    std::vector<std::pair<int32_t, int32_t>> timed;
    timed.reserve(mates.size());
    for (const int32_t n : mates) timed.emplace_back(time_to(br, n, base), n);
    std::stable_sort(timed.begin(), timed.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < mates.size(); ++i) mates[i] = timed[i].second;
  }
  const auto rank = [&br](int32_t n) {
    const int32_t like = likes(br, n);
    return (like & kLikesDefending) != 0 ? 0 : (like & kLikesAttacking) != 0 ? 2 : 1;
  };
  std::stable_sort(mates.begin(), mates.end(),
                   [&rank](int32_t a, int32_t b) { return rank(a) < rank(b); });
  return mates;
}

// The team line that orders each role (by Q3FlagRole); keeping near the carrier names him.
constexpr std::array<std::string_view, 6> kRoleLine{
    "cmd_defendbase", "cmd_getflag", "", "cmd_attackenemybase", "cmd_harvest", "cmd_returnflag"};

void give_orders(Q3Brains& br, Q3Mind& m, const std::vector<std::pair<int32_t, Q3FlagRole>>& plan,
                 int32_t carrier) {
  for (const auto& [mate, role] : plan) {
    std::vector<std::string> words{q3_brain_shown_name(br, mate)};
    std::string_view line = kRoleLine[static_cast<size_t>(role)];
    if (role == Q3FlagRole::escort && carrier == m.client) line = "cmd_accompanyme";
    if (role == Q3FlagRole::escort && carrier != m.client) {
      line = "cmd_accompany";
      words.push_back(q3_brain_shown_name(br, carrier));
    }
    tell(br, m, line, words, mate);
  }
}

void give_flag_orders(Q3Brains& br, Q3Mind& m) {
  const int32_t side = q3_brain_side(br, m);
  if (side < 0) return;
  const bool own_away = m.flag_away[static_cast<size_t>(side)];
  const bool enemy_away = m.flag_away[static_cast<size_t>(1 - side)];
  give_orders(br, m,
              q3_brain_flag_plan(mates_by_base(br, m), m.carrier, own_away, enemy_away, m.bold),
              m.carrier);
}

void give_arena_orders(Q3Brains& br, Q3Mind& m) {
  if (q3_brain_side(br, m) < 0) return;
  const int32_t carrier = q3_brain_one_flag_carrier(br, m);
  give_orders(br, m,
              q3_brain_arena_plan(mates_by_base(br, m), carrier, br.game->set.game_type,
                                  m.neutral_flag, m.bold),
              carrier);
}

// The others of a group keep near its first.
void group(Q3Brains& br, Q3Mind& m, const std::vector<int32_t>& mates, size_t from, size_t size) {
  const int32_t first = mates[from];
  for (size_t i = from + 1; i < from + size && i < mates.size(); ++i) {
    const std::string name = q3_brain_shown_name(br, mates[i]);
    if (first == m.client)
      tell(br, m, "cmd_accompanyme", {name}, mates[i]);
    else
      tell(br, m, "cmd_accompany", {name, q3_brain_shown_name(br, first)}, mates[i]);
  }
}

void give_team_orders(Q3Brains& br, Q3Mind& m) {
  const std::vector<int32_t> mates = team_mates(br, m);
  const size_t n = mates.size();
  if (n == 3) {
    group(br, m, mates, 0, 2);
  } else if (n == 4) {
    group(br, m, mates, 0, 2);
    group(br, m, mates, 2, 2);
  } else if (n == 5) {
    group(br, m, mates, 0, 2);
    group(br, m, mates, 2, 3);
  } else if (n > 5 && n <= kGroupsUpTo) {
    for (size_t i = 0; i < n / 2; ++i) group(br, m, mates, i * 2, 2);
  }
}

// A player of the team who may lead; the bot remembers him and, in a flag game, defends its base
// unless it has an order to take up again.
bool player_leads(Q3Brains& br, Q3Mind& m) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!playing(br, n) || q3_is_bot(br.game->ents[n]) || (br.not_leading & (1u << n)) != 0 ||
        !q3_brain_same_team(br, m, n))
      continue;
    m.leader = q3_brain_shown_name(br, n);
    if (!q3_brain_last_order(br, m) && q3_brain_flag_game(br) &&
        q3_brain_flag_goal(br, q3_brain_side(br, m), m.task.goal)) {
      q3_brain_set_task(br, m, Q3Task::defend, n, true, kDefendFor);
      m.task.say_at = now_of(br) + 2 * q3_brain_random(br);
    }
    return true;
  }
  return false;
}

// HEARING ORDERS.

// Whether a heard order is for this bot: from a team mate, and to it by name, its squad or
// everyone; to nobody by name, whispered to it, or else taken by one bot in so many.
bool for_me(Q3Brains& br, const Q3Mind& m, const Q3ChatMatch& match) {
  if (mate_named(br, m, var(br, match, kVarName)) < 0) return false;
  if (!has(br, match, kStAddressed)) {
    Q3ChatMatch whisper;
    if (find(br, match.text, kCtxReply, whisper) && is(br, whisper, kMsgWhisper)) return true;
    const auto others = static_cast<float>(team_mates(br, m).size() - 1);
    return others <= 0 || q3_brain_random(br) <= 1 / others;
  }
  const std::string own = q3_brain_shown_name(br, m.client);
  std::string to = var(br, match, kVarAddressee);
  Q3ChatMatch who;
  while (find(br, to, kCtxAddressee, who)) {
    if (is(br, who, kMsgEveryone)) return true;
    const std::string name = var(br, who, kVarMate);
    if (contains_text(own, name) || contains_text(m.squad, name)) return true;
    if (!is(br, who, kMsgSeveral)) break;
    to = var(br, who, kVarMore);
  }
  return false;
}

// The time an order names, as the clock's time it ends (0: none named).
float order_ends(Q3Brains& br, const Q3ChatMatch& match) {
  if (!has(br, match, kStTime)) return 0;
  Q3ChatMatch t;
  if (!find(br, var(br, match, kVarTime), kCtxTime, t)) return 0;
  float seconds = 0;
  if (is(br, t, kMsgForever)) {
    seconds = kForever;
  } else if (is(br, t, kMsgWhile)) {
    seconds = kForAWhile;
  } else if (is(br, t, kMsgLongTime)) {
    seconds = kForALongTime;
  } else {
    const float count = static_cast<float>(std::atof(var(br, t, kVarTime).c_str()));
    if (is(br, t, kMsgMinutes)) seconds = count * 60;
    if (is(br, t, kMsgSeconds)) seconds = count;
  }
  return seconds > 0 ? now_of(br) + seconds : 0;
}

// An item or a place named in an order, as a goal (an item dropped on the floor does not count).
bool goal_named(const Q3Brains& br, const std::string& name, Q3BotGoal& goal) {
  if (name.empty()) return false;
  for (int32_t n = q3_bot_level_item_goal(br.lib.items, -1, name, goal); n > 0;
       n = q3_bot_level_item_goal(br.lib.items, n, name, goal))
    if ((goal.flags & q3gfl::kDropped) == 0) return true;
  return q3_bot_place_goal(br.lib.items, name, goal);
}

// A player's spot as a goal; false when the bot does not see him or he stands in no area.
bool player_goal(Q3Brains& br, int32_t n, Q3BotGoal& goal) {
  const Q3BotEntity* e = q3_brain_entity(br, n);
  if (e == nullptr || !e->seen) return false;
  const int32_t area = q3_brain_area(br, e->state.origin);
  if (area == 0) return false;
  goal = {};
  goal.entity = n;
  goal.area = area;
  goal.origin = e->state.origin;
  goal.mins = {-8, -8, -8};
  goal.maxs = {8, 8, 8};
  return true;
}

// The task an order begins: `until` from the order (0: the task's own time).
void ordered(Q3Brains& br, Q3Mind& m, Q3Task task, int32_t asker, float until, float usual,
             bool remember) {
  q3_brain_set_task(br, m, task, asker, true, usual);
  if (until > 0) m.task.until = until;
  m.task.say_at = now_of(br) + 2 * q3_brain_random(br);
  if (remember) m.last_order = m.task;
}

void hear_help(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  const std::string speaker = var(br, match, kVarName);
  const std::string mate_said = var(br, match, kVarMate);
  Q3ChatMatch me;
  int32_t mate = -1;
  bool other = false;
  if (find(br, mate_said, kCtxMate, me) && is(br, me, kMsgMe)) {
    mate = q3_brain_client_named(br, speaker);
  } else {
    mate = find_player(br, m, mate_said, false);
    if (mate >= 0 && mate != m.client && !q3_brain_same_team(br, m, mate)) return;
    other = mate >= 0 && mate != m.client;
  }
  const int32_t asker = q3_brain_client_named(br, speaker);
  if (mate < 0) {
    tell(br, m, "whois", {other ? mate_said : speaker}, asker);
    return;
  }
  if (mate == m.client) return;
  Q3BotGoal goal;
  bool found = player_goal(br, mate, goal);
  if (!found && has(br, match, kStNearItem) && !goal_named(br, var(br, match, kVarItem), goal))
    return;
  found = found || has(br, match, kStNearItem);
  if (!found) {
    if (other)
      q3_brain_say_now(br, m, "whereis", {mate_said}, kQ3SayTeam);
    else
      q3_brain_say_now(br, m, "whereareyou", {speaker}, kQ3SayTeam);
    return;
  }
  const bool helping = is(br, match, kMsgHelp);
  m.task.goal = goal;
  ordered(br, m, helping ? Q3Task::help : Q3Task::accompany, asker, order_ends(br, match),
          helping ? kHelpFor : kAccompanyFor, !helping);
  m.task.mate = mate;
  m.task.mate_seen_at = now_of(br);
  m.task.keep_from = kKeepFrom;
  m.task.arrived_at = 0;
  if (!helping) m.last_order = m.task;
}

void hear_place_order(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match, Q3Task task) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  const std::string speaker = var(br, match, kVarName);
  Q3BotGoal goal;
  int32_t asker = -1;
  if (task == Q3Task::defend) {
    if (!goal_named(br, var(br, match, kVarKeyArea), goal)) return;
    asker = q3_brain_client_named(br, speaker);
  } else if (task == Q3Task::get_item) {
    if (!goal_named(br, var(br, match, kVarItem), goal)) return;
    asker = mate_named(br, m, speaker);
  } else {  // camping: there (where the bot is), here (where the speaker is) or at a place
    asker = find_player(br, m, speaker, false);
    if (asker < 0) {
      q3_brain_say_now(br, m, "whois", {speaker}, kQ3SayTeam);
      return;
    }
    if (has(br, match, kStThere)) {
      goal = {};
      goal.entity = m.client;
      goal.area = m.area;
      goal.origin = m.origin;
      goal.mins = {-8, -8, -8};
      goal.maxs = {8, 8, 8};
    } else if (has(br, match, kStHere)) {
      if (asker == m.client) return;
      if (!player_goal(br, asker, goal)) {
        tell(br, m, "whereareyou", {speaker}, q3_brain_client_named(br, speaker));
        return;
      }
    } else if (!goal_named(br, var(br, match, kVarKeyArea), goal)) {
      return;
    }
  }
  m.task.goal = goal;
  if (task == Q3Task::defend) {
    ordered(br, m, task, asker, order_ends(br, match), kDefendFor, true);
    m.task.away_until = 0;
  } else if (task == Q3Task::get_item) {
    ordered(br, m, task, asker, 0, kGetItemFor, false);
  } else {
    ordered(br, m, Q3Task::camp_order, asker, order_ends(br, match), kCampFor, false);
    m.task.mate = asker;
    m.task.arrived_at = 0;
    m.last_order = m.task;
  }
}

void hear_kill(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  const std::string enemy = var(br, match, kVarEnemy);
  const int32_t target = find_player(br, m, enemy, true);
  if (target < 0) {
    tell(br, m, "whois", {enemy}, q3_brain_client_named(br, var(br, match, kVarName)));
    return;
  }
  // The asker stays the one who decided last: a kill order does not change who it answers.
  const int32_t asker = m.task.asker;
  q3_brain_set_task(br, m, Q3Task::kill, asker, m.task.ordered, kKillFor);
  m.task.goal.entity = target;
  m.task.say_at = now_of(br) + 2 * q3_brain_random(br);
}

void hear_flag_order(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match, Q3Task task) {
  // In capture the flag, attacking the enemy's base is taking its flag.
  if (task == Q3Task::attack_base && q3_brain_flag_game(br)) task = Q3Task::get_flag;
  if (!q3_brain_order_fits(br, task) || !for_me(br, m, match)) return;
  const int32_t asker = find_player(br, m, var(br, match, kVarName), false);
  float usual = kReturnFlagFor;
  if (task == Q3Task::get_flag || task == Q3Task::attack_base) usual = kGetFlagFor;
  if (task == Q3Task::rush_base || task == Q3Task::harvest) usual = kRushBaseFor;
  const bool remember =
      task == Q3Task::get_flag || task == Q3Task::attack_base || task == Q3Task::harvest;
  ordered(br, m, task, asker, 0, usual, remember);
  m.task.rush_away_until = m.task.base_away_until = 0;
}

void hear_likes(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!leads(br, m)) return;
  const std::string speaker = var(br, match, kVarName);
  const int32_t mate = q3_brain_client_named(br, speaker);
  if (mate < 0) return;
  int32_t like = likes(br, mate);
  if (match.subtype == word(br, kStDefender)) like = (like & ~kLikesAttacking) | kLikesDefending;
  if (match.subtype == word(br, kStAttacker)) like = (like & ~kLikesDefending) | kLikesAttacking;
  if (match.subtype == word(br, kStRoamer)) like &= ~(kLikesDefending | kLikesAttacking);
  br.likes[static_cast<size_t>(mate)] = {q3_brain_shown_name(br, mate), like};
  tell(br, m, "keepinmind", {q3_brain_spoken_name(br, mate)}, mate);
  q3_bot_act(hands_of(br, m), q3act::kAffirmative);
}

void hear_flag_news(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_flag_game(br)) return;
  const std::string flag = var(br, match, kVarFlag);
  const size_t which = same_text(flag, "red") ? 0 : 1;
  if (has(br, match, kStGotFlag)) {
    m.flag_away[which] = true;
    if (static_cast<int32_t>(which) != q3_brain_side(br, m))  // its own team took it
      m.carrier = q3_brain_client_named(br, var(br, match, kVarName));
    m.flags_changed = true;
    m.flag_taken_at = now_of(br);
  } else if (has(br, match, kStCaptured)) {
    m.flag_away = {};
    m.carrier = -1;
    m.flags_changed = true;
  } else if (has(br, match, kStReturned)) {
    m.flag_away[which] = false;
    m.flags_changed = true;
  }
}

void hear_leader(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match, bool starts) {
  if (!q3_brain_team_game(br)) return;
  const std::string speaker = var(br, match, kVarName);
  if (starts) {
    if (has(br, match, kStI)) {
      m.leader = speaker;
    } else {
      const int32_t n = find_player(br, m, var(br, match, kVarMate), false);
      if (n >= 0) m.leader = q3_brain_shown_name(br, n);
    }
    return;
  }
  const int32_t n =
      find_player(br, m, has(br, match, kStI) ? speaker : var(br, match, kVarMate), false);
  if (n >= 0 && same_text(m.leader, q3_brain_shown_name(br, n))) {
    m.leader.clear();
    br.not_leading |= 1u << n;
  }
}

void hear_squad(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match, Word what) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  const int32_t speaker = q3_brain_client_named(br, var(br, match, kVarName));
  if (what == kMsgJoinSquad) {
    m.squad = var(br, match, kVarSquad).substr(0, 31);
    tell(br, m, "joinedteam", {m.squad}, speaker);
  } else if (what == kMsgLeaveSquad) {
    if (!m.squad.empty()) tell(br, m, "leftteam", {m.squad}, speaker);
    m.squad.clear();
  } else if (m.squad.empty()) {
    to_team(br, m, "noteam");
  } else {
    to_team(br, m, "inteam", {m.squad});
  }
}

void hear_dismiss(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  const int32_t asker = q3_brain_client_named(br, var(br, match, kVarName));
  m.task = {};
  m.task.asker = asker;
  m.last_order = {};
  tell(br, m, "dismissed", {}, asker);
}

void hear_doing(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!for_me(br, m, match)) return;
  std::string kind, about;
  q3_brain_task_line(br, m, kind, about);
  tell(br, m, kind, {about}, q3_brain_client_named(br, var(br, match, kVarName)));
}

// The items a bot names as where it is, nearest in sight first.
constexpr std::array<std::string_view, 28> kWhereItems = {"Shotgun",         "Grenade Launcher",
                                                          "Rocket Launcher", "Plasmagun",
                                                          "Railgun",         "Lightning Gun",
                                                          "BFG10K",          "Quad Damage",
                                                          "Regeneration",    "Battle Suit",
                                                          "Speed",           "Invisibility",
                                                          "Flight",          "Armor",
                                                          "Heavy Armor",     "Red Flag",
                                                          "Blue Flag",       "Nailgun",
                                                          "Prox Launcher",   "Chaingun",
                                                          "Scout",           "Guard",
                                                          "Doubler",         "Ammo Regen",
                                                          "Neutral Flag",    "Red Obelisk",
                                                          "Blue Obelisk",    "Neutral Obelisk"};

// Its distance to the nearest item named `name` it can see, or a great one.
float nearest_seen(Q3Brains& br, const Q3Mind& m, std::string_view name) {
  constexpr float kFar = 999999;
  float best = kFar;
  Q3BotGoal goal;
  for (int32_t at = q3_bot_level_item_goal(br.lib.items, -1, name, goal); at >= 0;
       at = q3_bot_level_item_goal(br.lib.items, at, name, goal)) {
    const float d = sh::length(goal.origin - m.origin);
    if (d >= best) continue;
    const gc::Q3Trace t =
        q3_brain_trace(br, m.eye, {}, {}, goal.origin, m.client, gc::kQ3MaskDeadSolid);
    if (t.fraction >= 1) best = d;
  }
  return best;
}

// "Where are you": in a team game, the asked bot tells the asker the item nearest in sight, and
// in a game of bases the side's base it is close to.
void hear_where(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  float best = 999999;
  std::string_view item;
  for (const std::string_view name : kWhereItems) {
    const float d = nearest_seen(br, m, name);
    if (d < best) {
      best = d;
      item = name;
    }
  }
  if (item.empty()) return;
  const int32_t asker = q3_brain_client_named(br, var(br, match, kVarName));
  if (br.game->set.game_type >= gc::kQ3GameCaptureTheFlag) {
    Q3BotGoal red, blue;
    const bool known = q3_brain_base_goal(br, 0, red) && q3_brain_base_goal(br, 1, blue);
    const float to_red = known ? static_cast<float>(q3_brain_travel_time(br, m, red.area)) : 0;
    const float to_blue = known ? static_cast<float>(q3_brain_travel_time(br, m, blue.area)) : 0;
    const float near = (to_red + to_blue) * 0.4f;
    if (known && to_red < near)
      return tell(br, m, "teamlocation", {std::string(item), "red"}, asker);
    if (known && to_blue < near)
      return tell(br, m, "teamlocation", {std::string(item), "blue"}, asker);
  }
  tell(br, m, "location", {std::string(item)}, asker);
}

}  // namespace

// THE CALLS.

bool q3_brain_learn_team(Q3Brains& br) {
  br.team_words.assign(kWords, -1);
  std::string matches, synonyms;
  if (!br.lib.read || !br.lib.read("botfiles/match.h", matches) ||
      !br.lib.read("botfiles/syn.h", synonyms))
    return false;
  for (size_t w = 0; w < kWords; ++w) {
    const bool syn = w == kSynRed || w == kSynBlue || (w >= kSynObeliskRed && w <= kSynCubesBlue);
    br.team_words[w] = q3_brain_header_number(syn ? synonyms : matches, kWordNames[w]);
  }
  // A folder from before the misc context named the entering of players on its own.
  if (br.team_words[kCtxMisc] < 0)
    br.team_words[kCtxMisc] = q3_brain_header_number(matches, "MTCONTEXT_ENTERGAME");
  for (const Word w : kNeeded)
    if (br.team_words[w] < 0) {
      br.team_words.clear();
      return false;
    }
  return true;
}

uint32_t q3_brain_synonyms(const Q3Brains& br, const Q3Mind& m) {
  uint32_t context = br.chat_context;
  const int32_t side = q3_brain_side(br, m);
  if (br.game == nullptr || side < 0) return context;
  Word red = kWords;
  switch (br.game->set.game_type) {
    case gc::kQ3GameCaptureTheFlag:
    case gc::kQ3GameOneFlag:
      red = kSynRed;
      break;
    case gc::kQ3GameObelisk:
      red = kSynObeliskRed;
      break;
    case gc::kQ3GameHarvester:
      red = kSynCubesRed;
      break;
    default:
      return context;
  }
  const int32_t own = word(br, static_cast<Word>(red + side));
  if (own > 0) context |= static_cast<uint32_t>(own);
  return context;
}

bool q3_brain_team_game(const Q3Brains& br) {
  return br.game != nullptr && br.game->set.game_type >= gc::kQ3GameTeam;
}
bool q3_brain_flag_game(const Q3Brains& br) {
  return br.game != nullptr && br.game->set.game_type == gc::kQ3GameCaptureTheFlag;
}

int32_t q3_brain_side(const Q3Brains& br, const Q3Mind& m) {
  const int32_t team = team_of(br, m.client);
  return team == gc::kQ3TeamRed ? 0 : team == gc::kQ3TeamBlue ? 1 : -1;
}

// The flag's place at its base: a flag lying dropped somewhere is a level item of the same name
// (the newest first) but never the goal, or a bot that reaches the spot where it lay would think
// the flag at home taken.
bool q3_brain_flag_goal(const Q3Brains& br, int32_t side, Q3BotGoal& goal) {
  if (side < 0 || side > 1) return false;
  const std::string_view name = br.arms.flags[static_cast<size_t>(side)];
  for (int32_t at = q3_bot_level_item_goal(br.lib.items, -1, name, goal); at >= 0;
       at = q3_bot_level_item_goal(br.lib.items, at, name, goal))
    if ((goal.flags & q3gfl::kDropped) == 0) return goal.area > 0;
  return false;
}

int32_t q3_brain_travel_time(Q3Brains& br, const Q3Mind& m, int32_t area) {
  if (m.area <= 0 || area <= 0) return 0;
  int32_t time = 0, way = 0;
  return q3_aas_route(br.lib.lib->routes, m.area, &m.origin, area, q3tfl::kDefault, time, way)
             ? time
             : 0;
}

bool q3_brain_obey(Q3Brains& br, Q3Mind& m, const std::string& line) {
  if (br.team_words.empty()) return false;
  Q3ChatMatch match;
  const uint32_t contexts =
      static_cast<uint32_t>(bit(br, kCtxMisc) | bit(br, kCtxTeamChat) | bit(br, kCtxFlags));
  if (!q3_bot_find_match(br.lib.chat, line, contexts, match)) return false;
  if (is(br, match, kMsgHelp) || is(br, match, kMsgAccompany)) {
    hear_help(br, m, match);
  } else if (is(br, match, kMsgDefend)) {
    hear_place_order(br, m, match, Q3Task::defend);
  } else if (is(br, match, kMsgCamp)) {
    hear_place_order(br, m, match, Q3Task::camp_order);
  } else if (is(br, match, kMsgGetItem)) {
    hear_place_order(br, m, match, Q3Task::get_item);
  } else if (is(br, match, kMsgGetFlag)) {
    hear_flag_order(br, m, match, Q3Task::get_flag);
  } else if (is(br, match, kMsgRushBase)) {
    hear_flag_order(br, m, match, Q3Task::rush_base);
  } else if (is(br, match, kMsgReturnFlag)) {
    hear_flag_order(br, m, match, Q3Task::return_flag);
  } else if (is(br, match, kMsgAttackBase)) {
    hear_flag_order(br, m, match, Q3Task::attack_base);
  } else if (is(br, match, kMsgHarvest)) {
    hear_flag_order(br, m, match, Q3Task::harvest);
  } else if (is(br, match, kMsgLikes)) {
    hear_likes(br, m, match);
  } else if (is(br, match, kMsgFlag)) {
    hear_flag_news(br, m, match);
  } else if (is(br, match, kMsgKill)) {
    hear_kill(br, m, match);
  } else if (is(br, match, kMsgJoinSquad)) {
    hear_squad(br, m, match, kMsgJoinSquad);
  } else if (is(br, match, kMsgLeaveSquad)) {
    hear_squad(br, m, match, kMsgLeaveSquad);
  } else if (is(br, match, kMsgWhichSquad)) {
    hear_squad(br, m, match, kMsgWhichSquad);
  } else if (is(br, match, kMsgDismiss)) {
    hear_dismiss(br, m, match);
  } else if (is(br, match, kMsgSuicide)) {
    if (q3_brain_team_game(br) && for_me(br, m, match)) {
      if (br.lib.command) br.lib.command(m.client, "kill");
      q3_bot_act(hands_of(br, m), q3act::kAffirmative);
    }
  } else if (is(br, match, kMsgLeads)) {
    hear_leader(br, m, match, true);
  } else if (is(br, match, kMsgStopsLeading)) {
    hear_leader(br, m, match, false);
  } else if (is(br, match, kMsgWhoLeads)) {
    if (q3_brain_team_game(br) && leads(br, m)) say_team_plainly(br, m, "I'm the team leader");
  } else if (is(br, match, kMsgWhereAreYou)) {
    hear_where(br, m, match);
  } else if (is(br, match, kMsgWhatDoing)) {
    hear_doing(br, m, match);
  } else if (is(br, match, kMsgWhatOrder)) {
    if (leads(br, m)) m.orders_owed = true;
  } else if (is(br, match, kMsgEnterGame)) {
    const int32_t n = find_player(br, m, var(br, match, kVarName), false);
    if (n >= 0) br.not_leading &= ~(1u << n);
  } else if (is(br, match, kMsgNewLeader)) {
    const int32_t n = find_player(br, m, var(br, match, kVarName), false);
    if (n >= 0 && q3_brain_same_team(br, m, n)) m.leader = var(br, match, kVarName);
  }
  return true;
}

void q3_brain_team(Q3Brains& br, Q3Mind& m) {
  if (!q3_brain_team_game(br) || br.team_words.empty()) return;
  const float now = now_of(br);
  if (!leader_known(br, m) && !player_leads(br, m)) {
    if (m.ask_leader_at == 0 && m.lead_at == 0) {
      const float wait = kAskAfter + q3_brain_random(br) * kWaitSpread;
      if (m.joined_at + kJoinedWithin > now)
        m.ask_leader_at = now + wait;
      else
        m.lead_at = now + (kLeadAfter - kAskAfter) + wait;
    }
    if (m.ask_leader_at != 0 && m.ask_leader_at < now) {
      to_team(br, m, "whoisteamleader");
      m.ask_leader_at = 0;
      m.lead_at = now + kLeadAfterAsking + q3_brain_random(br) * kWaitSpread;
    }
    if (m.lead_at != 0 && m.lead_at < now) {
      to_team(br, m, "iamteamleader");
      m.leader = q3_brain_shown_name(br, m.client);
      m.lead_at = 0;
    }
    return;
  }
  m.ask_leader_at = m.lead_at = 0;
  if (!leads(br, m)) return;
  const auto mates = static_cast<int32_t>(team_mates(br, m).size());
  const bool one_flag = br.game->set.game_type == gc::kQ3GameOneFlag;
  if (q3_brain_flag_game(br) || one_flag) {
    if (m.mates != mates || m.flags_changed || m.orders_owed) {
      m.orders_at = now;
      m.mates = mates;
      m.flags_changed = m.orders_owed = false;
    }
    if (m.flag_taken_at < now - kNoCaptureFor) {  // nothing happened for a while: maybe switch
      m.flag_taken_at = now;
      if (q3_brain_random(br) < kSwitchOdds) {
        m.bold = !m.bold;
        m.orders_at = now;
      }
    }
    if (m.orders_at != 0 &&
        m.orders_at < now - (one_flag ? kOneFlagOrdersAfter : kFlagOrdersAfter)) {
      if (one_flag)
        give_arena_orders(br, m);
      else
        give_flag_orders(br, m);
      m.orders_at = 0;
    }
    return;
  }
  const bool arena = q3_brain_arena_game(br);
  if (m.mates != mates || m.orders_owed) {
    m.orders_at = now;
    m.mates = mates;
    m.orders_owed = false;
  }
  if (m.orders_at != 0 && m.orders_at < now - kTeamOrdersAfter) {
    if (arena)
      give_arena_orders(br, m);
    else
      give_team_orders(br, m);
    m.orders_at = now + (arena ? kArenaOrdersEvery : kTeamOrdersEvery);
  }
}

void q3_brain_flag_call(Q3Brains&, Q3Mind& m, int32_t call) {
  switch (call) {
    case gc::kQ3CallRedCapture:
    case gc::kQ3CallBlueCapture:
      m.flag_away = {};
      break;
    case gc::kQ3CallRedReturn:  // the call the red team hears when the blue flag is back home
      m.flag_away[1] = false;
      break;
    case gc::kQ3CallBlueReturn:
      m.flag_away[0] = false;
      break;
    case gc::kQ3CallRedTaken:  // the red team took the blue flag
      m.flag_away[1] = true;
      break;
    case gc::kQ3CallBlueTaken:
      m.flag_away[0] = true;
      break;
    default:
      return;
  }
  m.flags_changed = true;
}

}  // namespace shooters_edge::server
