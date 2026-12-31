// Quake III Arena's own bots speaking and hearing Team Arena's voice lines in a team game (the
// base game's bots do neither; q3_brain_team.cpp reads the chat's orders).
//
// - **Heard**: a team mate's voice line to the team or to the bot (never one to everyone, never
//   its own) is an order by its id: take the flag, attack (the flag in a flag game, the cubes in
//   the cube game, the enemy's base else), defend the team's flag or obelisk, patrol (the order
//   dropped: "dismissed"), camp where the speaker stands, follow the speaker or the team's
//   carrier, return the flag, who leads, and what the speaker would rather do (attack or defend:
//   "keep in mind"). An order the game cannot hold is not taken.
// - **Spoken**: each line of its chat file that says it is on an order goes with a sound to the
//   one who ordered it ("yes", "in position") or to the team (on defence, getting the flag,
//   returning it, on offence); it says "no" to an order it drops for its own choice, "I have the
//   flag" as it takes it home, "following" to a carrier it keeps near on its own, a taunt to the
//   mate who told it to kill itself; a leader adds the order's sound to each order it gives.
// - **The wish**: on taking up the blast, the shield, the scout or the guard it would rather
//   attack, on the doubler or the ammo regeneration defend (the blast or the shield held keeps the
//   persistent powers' wish out); it says so to a bot leader, or else (at the single player skill
//   3 or below) keeps the wish, saying so only while it is not on such a task already and the
//   flags are at home.
//
// ge:summary Quake III Arena's bots and Team Arena's voice lines: orders heard, sounds spoken
// ge:keywords q3 bot-brain team-arena voice-chat voice-orders vtell vsay-team want-on-offense
// ge:keywords q3_brain_hear_voice q3_brain_voice q3_brain_power_wish persistent-power-wish
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_brain_words.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

using namespace detail::q3_brain_words;

namespace {

constexpr float kOrderFor = 600, kCubesFor = 120, kFetchFlagFor = 180;
constexpr float kKeepFrom = 3.5f * 32;
constexpr int32_t kDefends = 1, kAttacks = 2;  // the bits of what a player would rather do
constexpr int32_t kWishSkillAtMost = 3;

// The sound a chat line goes with: to the one it is told to, or to the team; sound only or not.
struct LineSound {
  std::string_view kind, id;
  bool to_told, only;
};
constexpr std::array<LineSound, 13> kLineSounds{{
    {"help_start", "yes", true, true},
    {"accompany_start", "yes", true, true},
    {"getitem_start", "yes", true, true},
    {"camp_start", "yes", true, true},
    {"camp_arrive", "inposition", true, true},
    {"patrol_start", "yes", true, true},
    {"keepinmind", "yes", true, true},
    {"defend_start", "ondefense", false, true},
    {"captureflag_start", "ongetflag", false, true},
    {"returnflag_start", "onreturnflag", false, true},
    {"attackenemybase_start", "onoffense", false, true},
    {"harvest_start", "onoffense", false, true},
    {"iamteamleader", "startleader", false, false},
}};

int32_t game_type(const Q3Brains& br) { return br.game->set.game_type; }
bool flags_game(const Q3Brains& br) {
  return game_type(br) == gc::kQ3GameCaptureTheFlag || game_type(br) == gc::kQ3GameOneFlag;
}

// THE ORDERS HEARD.

void take_flag(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  if (!q3_brain_order_fits(br, Q3Task::get_flag)) return;
  ordered(br, m, Q3Task::get_flag, speaker, 0, kOrderFor, true);
}

void attack(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  if (flags_game(br)) return take_flag(br, m, speaker);
  const bool cubes = game_type(br) == gc::kQ3GameHarvester;
  const Q3Task task = cubes ? Q3Task::harvest : Q3Task::attack_base;
  if (!q3_brain_order_fits(br, task)) return;
  ordered(br, m, task, speaker, 0, cubes ? kCubesFor : kOrderFor, true);
  m.task.base_away_until = 0;
}

void defend(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  Q3BotGoal base;
  const bool bases = flags_game(br) || game_type(br) == gc::kQ3GameObelisk ||
                     game_type(br) == gc::kQ3GameHarvester;
  if (!bases || !q3_brain_base_goal(br, q3_brain_side(br, m), base)) return;
  m.task.goal = base;
  ordered(br, m, Q3Task::defend, speaker, 0, kOrderFor, true);
  m.task.away_until = 0;
}

void patrol(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  m.task = {};
  m.task.asker = speaker;
  m.last_order = {};
  m.lead = {};
  tell(br, m, "dismissed", {}, speaker);
  q3_brain_voice(br, m, -1, "onpatrol", true);
}

// The speaker's spot as the goal, or a question where he is.
bool speaker_spot(Q3Brains& br, Q3Mind& m, int32_t speaker, Q3BotGoal& goal) {
  if (player_goal(br, speaker, goal)) return true;
  tell(br, m, "whereareyou", {q3_brain_spoken_name(br, speaker)}, speaker);
  return false;
}

void camp(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  Q3BotGoal spot;
  if (!speaker_spot(br, m, speaker, spot)) return;
  m.task.goal = spot;
  ordered(br, m, Q3Task::camp_order, speaker, 0, kOrderFor, false);
  m.task.mate = speaker;
  m.task.arrived_at = 0;
  m.last_order = m.task;
}

void follow(Q3Brains& br, Q3Mind& m, int32_t mate) {
  Q3BotGoal spot;
  if (mate == m.client || !speaker_spot(br, m, mate, spot)) return;
  m.task.goal = spot;
  ordered(br, m, Q3Task::accompany, mate, 0, kOrderFor, false);
  m.task.mate = mate;
  m.task.mate_seen_at = now_of(br);
  m.task.keep_from = kKeepFrom;
  m.task.arrived_at = 0;
  m.last_order = m.task;
}

void follow_carrier(Q3Brains& br, Q3Mind& m, int32_t) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    const Q3BotEntity* e = n == m.client ? nullptr : q3_brain_entity(br, n);
    if (e != nullptr && q3_brain_same_team(br, m, n) && q3_brain_carries_flag(*e))
      return follow(br, m, n);
  }
}

void fetch_flag(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  if (!flags_game(br)) return;
  ordered(br, m, Q3Task::return_flag, speaker, 0, kFetchFlagFor, false);
  m.task.rush_away_until = 0;
}

void starts_leading(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  m.leader = q3_brain_shown_name(br, speaker);
}

void stops_leading(Q3Brains& br, Q3Mind& m, int32_t speaker) {
  if (!same_text(m.leader, q3_brain_shown_name(br, speaker))) return;
  m.leader.clear();
  br.not_leading |= 1u << speaker;
}

void who_leads(Q3Brains& br, Q3Mind& m, int32_t) {
  if (leads(br, m)) q3_brain_say_now(br, m, "iamteamleader", {}, kQ3SayTeam);
}

void rather(Q3Brains& br, Q3Mind& m, int32_t speaker, int32_t wish) {
  auto& [name, like] = br.likes[static_cast<size_t>(speaker)];
  const std::string shown = q3_brain_shown_name(br, speaker);
  const int32_t had = same_text(name, shown) ? like : 0;
  name = shown;
  like = (had & ~(kDefends | kAttacks)) | wish;
  tell(br, m, "keepinmind", {q3_brain_spoken_name(br, speaker)}, speaker);
  ge::gen3::bot_act(hands_of(br, m), q3act::kAffirmative);
}
void rather_defend(Q3Brains& br, Q3Mind& m, int32_t speaker) { rather(br, m, speaker, kDefends); }
void rather_attack(Q3Brains& br, Q3Mind& m, int32_t speaker) { rather(br, m, speaker, kAttacks); }

struct HeardOrder {
  std::string_view id;
  void (*act)(Q3Brains&, Q3Mind&, int32_t speaker);
};
constexpr std::array<HeardOrder, 14> kHeardOrders{{
    {"getflag", take_flag},
    {"offense", attack},
    {"defend", defend},
    {"defendflag", defend},
    {"patrol", patrol},
    {"camp", camp},
    {"followme", follow},
    {"followflagcarrier", follow_carrier},
    {"returnflag", fetch_flag},
    {"startleader", starts_leading},
    {"stopleader", stops_leading},
    {"whoisleader", who_leads},
    {"wantondefense", rather_defend},
    {"wantonoffense", rather_attack},
}};

// The next word of `text` from `at` on (empty at the end).
std::string_view next_word(std::string_view text, size_t& at) {
  while (at < text.size() && text[at] == ' ') ++at;
  const size_t from = at;
  while (at < text.size() && text[at] != ' ') ++at;
  return text.substr(from, at - from);
}

// THE WISH.

// Whether the flags are where they belong: both at home, the one flag at its spot.
bool flags_home(const Q3Mind& m, int32_t type) {
  if (type == gc::kQ3GameCaptureTheFlag) return !m.flag_away[0] && !m.flag_away[1];
  if (type == gc::kQ3GameOneFlag) return m.neutral_flag == 0;
  return true;
}

// What the bot would rather do on taking these up: 1 attack, 0 defend, -1 nothing.
int32_t wish_for(std::string_view held_now, std::string_view held_new, std::string_view worn_new) {
  const bool blast_or_shield =
      held_now == "holdable_kamikaze" || held_now == "holdable_invulnerability";
  if (held_new == "holdable_kamikaze" || held_new == "holdable_invulnerability") return 1;
  if (blast_or_shield) return -1;
  if (worn_new == "item_scout" || worn_new == "item_guard") return 1;
  if (worn_new == "item_doubler" || worn_new == "item_ammoregen") return 0;
  return -1;
}

std::string_view item_name(int32_t n) {
  const auto items = gc::q3_items(true);
  return n > 0 && static_cast<size_t>(n) < items.size() ? std::string_view(items[n].class_name)
                                                        : std::string_view();
}

}  // namespace

bool q3_brain_voices(const Q3Brains& br) {
  return br.game != nullptr && br.game->set.team_arena && q3_brain_team_game(br);
}

void q3_brain_voice(Q3Brains& br, const Q3Mind& m, int32_t to, std::string_view id, bool only) {
  if (!q3_brain_voices(br) || !br.lib.command || to == m.client) return;
  std::string line = only ? "vo" : "v";
  line += to < 0 ? "say_team " : "tell " + std::to_string(to) + " ";
  br.lib.command(m.client, line + std::string(id));
}

void q3_brain_voice_line(Q3Brains& br, const Q3Mind& m, std::string_view kind, int32_t say_to,
                         int32_t to) {
  for (const LineSound& s : kLineSounds) {
    if (s.kind != kind) continue;
    if (s.to_told && (say_to != kQ3SayTell || to < 0)) return;
    q3_brain_voice(br, m, s.to_told ? to : -1, s.id, s.only);
    return;
  }
}

void q3_brain_hear_voice(Q3Brains& br, Q3Mind& m, std::string_view heard) {
  if (!q3_brain_voices(br)) return;
  size_t at = 0;
  next_word(heard, at);  // sound only or not: an order either way
  const std::string_view who = next_word(heard, at);
  next_word(heard, at);  // the colour it is shown in
  const std::string_view id = next_word(heard, at);
  const int32_t speaker = std::atoi(std::string(who).c_str());
  if (speaker < 0 || speaker >= gc::kQ3MaxClients || speaker == m.client ||
      !q3_brain_in_game(br, speaker) || !q3_brain_same_team(br, m, speaker))
    return;
  for (const HeardOrder& order : kHeardOrders)
    if (same_text(order.id, id)) return order.act(br, m, speaker);
}

void q3_brain_power_wish(Q3Brains& br, Q3Mind& m) {
  const int32_t held = m.ps.stats[gc::kQ3StatHoldable], worn = m.ps.stats[gc::kQ3StatPersistent];
  const std::string_view held_new = held != m.held_item ? item_name(held) : std::string_view();
  const std::string_view worn_new = worn != m.worn_item ? item_name(worn) : std::string_view();
  m.held_item = held;
  m.worn_item = worn;
  const int32_t type = br.game != nullptr ? game_type(br) : 0;
  if (!q3_brain_voices(br) || type <= gc::kQ3GameTeam) return;
  const int32_t wish = wish_for(item_name(held), held_new, worn_new);
  if (wish < 0) return;
  const int32_t leader = q3_brain_client_named(br, m.leader);
  const bool bot_leads =
      leader >= 0 && br.minds[static_cast<size_t>(leader)] != nullptr && leader != m.client;
  auto& [name, like] = br.likes[static_cast<size_t>(m.client)];
  name = q3_brain_shown_name(br, m.client);
  const int32_t wanted = wish == 1 ? kAttacks : kDefends;
  if ((like & wanted) == 0) {
    const std::string_view says = wish == 1 ? "wantonoffense" : "wantondefense";
    // An attacker tells the leader, a defender the team.
    const int32_t to = wish == 1 ? leader : -1;
    if (bot_leads) {
      q3_brain_voice(br, m, to, says, false);
    } else if (br.sp_skill <= kWishSkillAtMost) {
      const Q3Task t = m.task.task;
      const bool on_it =
          wish == 1 ? t == Q3Task::get_flag || t == Q3Task::attack_base || t == Q3Task::harvest
                    : t == Q3Task::defend;
      if (!on_it && flags_home(m, type)) q3_brain_voice(br, m, to, says, false);
      like |= wanted;
    }
  }
  like &= ~(wish == 1 ? kDefends : kAttacks);
}

}  // namespace shooters_edge::server
