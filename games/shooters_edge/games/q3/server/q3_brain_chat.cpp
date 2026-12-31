// Quake III Arena's own bot brain: what a bot says and what it hears (q3_brain.hpp says when).
// Each cause of a line is one function below: whether this is the moment, then the chat file's
// kind and what fills its variables. The lines come from the character's chat file through the
// library's chat book (q3_bot_chat.hpp); the brain only picks the kind and the words to put in.
//
// ge:summary Quake III Arena's bot brain: its chat on joining, kills, deaths, hits; its replies
// ge:keywords q3 bot-brain bot-chat initial-chat reply-chat bot_nochat bot_fastchat chat-position
// ge:keywords heard-lines easy-name q3_brain_chat q3_brain_hear
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/text.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

constexpr float kQuietSeconds = 25;  // a bot's lines of its own come at most this often
constexpr float kTypingSeconds = 2;
constexpr float kHurtOdds = 0.5f;   // the character's chance halved for being hit or hitting
constexpr float kIdleOdds = 0.25f;  // and a quarter of it for a line about nothing
constexpr float kIdlePerSecond = 0.1f;
constexpr float kReplyShare = 1.5f;   // the odds of a reply, shared among the bots (plus one)
constexpr float kReadAfter = 1;       // seconds before a line heard is read, plus up to one more
constexpr size_t kHeardBacklog = 10;  // with this many waiting, lines are read at once
constexpr int32_t kHeardPrint = 0, kHeardChat = 1;  // a heard line's kind, as the library keeps it
constexpr const char* kNoVar = "[invalid var]";
constexpr char kNameMark = '\x19';  // sets a speaker's name off from what was said
constexpr const char* kSuicideKind = "death_suicide";

float now_of(const Q3Brains& br) { return q3_brain_now(br); }

void print_notes(Q3Brains& br) {
  for (const std::string& note : br.lib.chat.notes)
    if (br.lib.print) br.lib.print(note + "\n");
  br.lib.chat.notes.clear();
}

bool team_game(const Q3Brains& br) { return br.game->set.game_type >= gc::kQ3GameTeam; }

// THE PLAYERS AS CHAT SEES THEM.

bool in_game(const Q3Game& g, int32_t n) {
  const Q3Client& c = g.clients[n];
  return c.pers.connected != Q3Connected::no && !c.pers.name.empty() &&
         c.sess.team != gc::kQ3TeamSpectator;
}

int32_t players_in_game(const Q3Game& g) {
  int32_t count = 0;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) count += in_game(g, n) ? 1 : 0;
  return count;
}

std::string shown_name(const Q3Brains& br, int32_t n) {
  if (n < 0 || n >= gc::kQ3MaxClients) return "[client out of range]";
  return ge::gen3::clean_text(br.game->clients[n].pers.name);
}

std::string spoken_name(const Q3Brains& br, int32_t n) {
  return q3_brain_easy_name(shown_name(br, n));
}

int32_t score_of(const Q3Game& g, int32_t n) {
  return g.clients[n].ps.persistant[gc::kQ3PersScore];
}

// The player with the most (`most`) or the fewest points, by name; the first such.
std::string ranked(const Q3Brains& br, bool most) {
  const Q3Game& g = *br.game;
  int32_t pick = 0;
  bool any = false;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!in_game(g, n)) continue;
    const bool better =
        most ? score_of(g, n) > score_of(g, pick) : score_of(g, n) < score_of(g, pick);
    if (!any || better) pick = n;
    any = true;
  }
  return spoken_name(br, pick);
}

// Whether nobody has more (`top`) or fewer points than the mind.
bool at_the_end(const Q3Brains& br, const Q3Mind& m, bool top) {
  const Q3Game& g = *br.game;
  const int32_t own = m.ps.persistant[gc::kQ3PersScore];
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!in_game(g, n)) continue;
    if (top ? own < score_of(g, n) : own > score_of(g, n)) return false;
  }
  return true;
}

std::string any_opponent(Q3Brains& br, const Q3Mind& m) {
  std::vector<int32_t> others;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n)
    if (n != m.client && in_game(*br.game, n) && !q3_brain_same_team(br, m, n)) others.push_back(n);
  if (others.empty()) return spoken_name(br, 0);
  const auto at = static_cast<size_t>(q3_brain_random(br) * static_cast<float>(others.size()));
  return spoken_name(br, others[std::min(at, others.size() - 1)]);
}

// WEAPONS AND DEATHS BY THEIR OBITUARY NUMBER.

const Q3BrainArm* arm_by_means(const Q3Brains& br, int32_t means) {
  for (const Q3BrainArm& a : br.arms.arms)
    if (std::find(a.means.begin(), a.means.end(), means) != a.means.end()) return &a;
  return nullptr;
}

const Q3BrainFate* fate_by_means(const Q3Brains& br, int32_t means) {
  for (const Q3BrainFate& f : br.arms.fates)
    if (f.means == means) return &f;
  return nullptr;
}

std::string said_name(const Q3BrainArm& a) { return a.said.empty() ? a.weapon : a.said; }

std::string weapon_said(const Q3Brains& br, int32_t means) {
  if (const Q3BrainArm* a = arm_by_means(br, means)) return said_name(*a);
  const Q3BrainFate* f = fate_by_means(br, means);
  return f != nullptr && !f->said.empty() ? f->said : "[unknown weapon]";
}

// A weapon of the bot folder's list at random (the rows named in chat alone are left out).
std::string any_weapon(Q3Brains& br) {
  std::vector<const Q3BrainArm*> arms;
  for (const Q3BrainArm& a : br.arms.arms)
    for (const Q3BotWeapon& w : br.folder_weapons.weapons)
      if (w.valid && w.name == a.weapon) {
        arms.push_back(&a);
        break;
      }
  if (arms.empty()) return "[unknown weapon]";
  const auto at = static_cast<size_t>(q3_brain_random(br) * static_cast<float>(arms.size()));
  return said_name(*arms[std::min(at, arms.size() - 1)]);
}

bool has_kind(const Q3Mind& m, const std::string& kind) {
  return !kind.empty() && ge::gen3::bot_initial_chat_count(m.chat, kind) > 0;
}

// WHETHER THIS IS THE MOMENT.

// Standing where a line may be typed: alive with no power that wants using, out of lava, slime
// and water, on the world's own floor.
bool fit_to_type(Q3Brains& br, const Q3Mind& m) {
  if (q3_brain_is_dead(br, m.client)) return true;
  for (const int32_t slot : br.busy_slots)
    if (q3_brain_held(br, m, slot) > 0) return false;
  sh::Vec3f probe = m.origin;
  probe.z -= 24;
  if ((q3_brain_contents(br, probe) & (gc::kQ3Lava | gc::kQ3Slime)) != 0) return false;
  probe.z = m.origin.z + 32;
  if ((q3_brain_contents(br, probe) & gc::kQ3MaskWater) != 0) return false;
  sh::Vec3f lo, hi;
  ge::gen3::aas_presence_box(kQ3AasPresenceCrouch, lo, hi);
  sh::Vec3f top = m.origin, bottom = m.origin;
  top.z += 1;
  bottom.z -= 10;
  const gc::Q3Trace t = q3_brain_trace(br, top, lo, hi, bottom, m.client, gc::kQ3MaskSolid);
  return t.entity == gc::kQ3EntityWorld;
}

bool enemy_in_view(Q3Brains& br, const Q3Mind& m) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (n == m.client || q3_brain_is_dead(br, n) || q3_brain_same_team(br, m, n)) continue;
    const Q3BotEntity* e = q3_brain_entity(br, n);
    if (e == nullptr) continue;
    const bool unseen = (e->state.powerups & (1 << gc::kQ3PowerInvisibility)) != 0 &&
                        (e->state.flags & gc::kQ3EfFiring) == 0;
    if (!unseen && q3_brain_sees(br, m, m.eye, m.view, 360, n) > 0) return true;
  }
  return false;
}

bool firing(const Q3Brains& br, int32_t n) {
  const Q3BotEntity* e = q3_brain_entity(br, n);
  return e != nullptr && (e->state.flags & gc::kQ3EfFiring) != 0;
}

// What every line asks: chat on, quiet long enough, no tournament, someone to hear it, and the
// character's chance for this kind of line (`odds` of it), unless chat is fast.
bool moment(Q3Brains& br, const Q3Mind& m, int32_t trait, float odds = 1) {
  if (br.no_chat || !br.chat_known || m.chatted_at > now_of(br) - kQuietSeconds) return false;
  if (br.game->set.game_type == gc::kQ3GameTournament) return false;
  const float chance = q3_brain_trait(br, m, trait) * odds;
  if (!br.fast_chat && q3_brain_random(br) > chance) return false;
  return players_in_game(*br.game) > 1;
}

bool watching(const Q3Brains& br, const Q3Mind& m) {
  return m.ps.move_type == gc::kQ3MoveSpectator ||
         br.game->clients[m.client].sess.team == gc::kQ3TeamSpectator;
}

// THE LINE.

void make(Q3Brains& br, Q3Mind& m, const std::string& kind, std::vector<std::string> words,
          int32_t to = kQ3SayAll) {
  std::vector<std::string_view> vars(words.begin(), words.end());
  ge::gen3::bot_initial_chat(br.lib.chat, m.chat, kind, q3_brain_synonyms(br, m), vars, now_of(br),
                             br.rng);
  print_notes(br);
  m.chatted_at = now_of(br);
  m.say_to = to;
}

// Joining and leaving, a map's start and end.

bool greet(Q3Brains& br, Q3Mind& m, bool leaving) {
  if (team_game(br) || !moment(br, m, kTraitChatGame)) return false;
  if (!leaving && !fit_to_type(br, m)) return false;
  make(br, m, leaving ? "game_exit" : "game_enter",
       {spoken_name(br, m.client), any_opponent(br, m), kNoVar, kNoVar, br.game->set.map_name});
  return true;
}

bool map_start(Q3Brains& br, Q3Mind& m) {
  if (watching(br, m) || team_game(br) || !moment(br, m, kTraitChatLevel)) return false;
  make(br, m, "level_start", {spoken_name(br, m.client)});
  return true;
}

bool map_end(Q3Brains& br, Q3Mind& m) {
  if (watching(br, m)) return false;
  if (team_game(br)) return true;  // a team keeps its words to itself
  if (!moment(br, m, kTraitChatLevel)) return false;
  const std::string own = spoken_name(br, m.client), map = br.game->set.map_name;
  if (at_the_end(br, m, true))
    make(br, m, "level_end_victory", {own, any_opponent(br, m), kNoVar, ranked(br, false), map});
  else if (at_the_end(br, m, false))
    make(br, m, "level_end_lose", {own, any_opponent(br, m), ranked(br, true), kNoVar, map});
  else
    make(br, m, "level_end", {own, any_opponent(br, m), ranked(br, true), ranked(br, false), map});
  return true;
}

// A death: the place's line, a suicide's, the killer's weapon's own, or an insult or praise.

bool died(Q3Brains& br, Q3Mind& m) {
  if (!moment(br, m, kTraitChatDeath)) return false;
  const bool by_player = m.killed_by >= 0 && m.killed_by < gc::kQ3MaxClients;
  const std::string killer = by_player ? spoken_name(br, m.killed_by) : "[world]";
  if (team_game(br)) {
    if (!q3_brain_same_team(br, m, m.killed_by)) return true;
    if (m.killed_by == m.client) return false;
    make(br, m, "death_teammate", {killer}, kQ3SayTeam);
    return true;
  }
  const Q3BrainFate* fate = fate_by_means(br, m.death_means);
  if (fate != nullptr && fate->by_place) {
    make(br, m, fate->death, {any_opponent(br, m)});
  } else if (m.own_death || (fate != nullptr && !fate->names_killer)) {
    const bool own_line = fate != nullptr && !fate->names_killer;
    make(br, m, own_line ? fate->death : kSuicideKind, {any_opponent(br, m)});
  } else if (fate != nullptr && has_kind(m, fate->death)) {
    make(br, m, fate->death, {killer});
  } else {
    const Q3BrainArm* arm = arm_by_means(br, m.death_means);
    const std::string weapon = weapon_said(br, m.death_means);
    const std::string own = arm != nullptr && !arm->boast.empty() ? "death_" + arm->boast : "";
    if (has_kind(m, own) && q3_brain_random(br) < 0.5f)
      make(br, m, own, {killer, weapon});
    else if (q3_brain_random(br) < q3_brain_trait(br, m, kTraitChatInsult))
      make(br, m, "death_insult", {killer, weapon});
    else
      make(br, m, "death_praise", {killer, weapon});
  }
  return true;
}

// A kill: the weapon's own line, the death's (a telefrag), or an insult or praise.

bool killed(Q3Brains& br, Q3Mind& m) {
  if (m.killed == m.client || !moment(br, m, kTraitChatKill)) return false;
  if (!fit_to_type(br, m) || enemy_in_view(br, m)) return false;
  const std::string victim = spoken_name(br, m.killed);
  if (team_game(br)) {
    if (!q3_brain_same_team(br, m, m.killed)) return false;
    make(br, m, "kill_teammate", {victim}, kQ3SayTeam);
    return true;
  }
  const Q3BrainArm* arm = arm_by_means(br, m.kill_means);
  const Q3BrainFate* fate = fate_by_means(br, m.kill_means);
  std::string kind = arm != nullptr && !arm->boast.empty() ? "kill_" + arm->boast : "";
  if (fate != nullptr && !fate->kill.empty()) kind = fate->kill;
  if (!has_kind(m, kind))
    kind = q3_brain_random(br) < q3_brain_trait(br, m, kTraitChatInsult) ? "kill_insult"
                                                                         : "kill_praise";
  make(br, m, kind, {victim});
  return true;
}

bool enemy_suicide(Q3Brains& br, Q3Mind& m) {
  if (team_game(br) || !moment(br, m, kTraitChatKill)) return false;
  if (!fit_to_type(br, m) || enemy_in_view(br, m)) return false;
  make(br, m, "enemy_suicide", {m.enemy >= 0 ? spoken_name(br, m.enemy) : std::string()});
  return true;
}

// Being hit, standing or in a fight, and hitting someone. Whoever hurt it is remembered by the
// rules (0: nobody, or the first player); the weapon named is the one that hurt.

bool hurt(Q3Brains& br, Q3Mind& m, bool fighting) {
  const Q3Client& own = br.game->clients[m.client];
  const int32_t by = own.last_hurt_client;
  if (by <= 0 || by == m.client || by >= gc::kQ3MaxClients) return false;
  const int32_t trait = fighting ? kTraitChatHitNoDeath : kTraitChatHitTalking;
  if (team_game(br) || !moment(br, m, trait, kHurtOdds) || !fit_to_type(br, m)) return false;
  if (fighting && (enemy_in_view(br, m) || firing(br, m.enemy))) return false;
  make(br, m, fighting ? "hit_nodeath" : "hit_talking",
       {shown_name(br, by), weapon_said(br, own.last_hurt_means)});
  return true;
}

bool hit_someone(Q3Brains& br, Q3Mind& m) {
  if (team_game(br) || !moment(br, m, kTraitChatHitNoKill, kHurtOdds)) return false;
  if (!fit_to_type(br, m) || enemy_in_view(br, m) || firing(br, m.enemy)) return false;
  if (m.enemy < 0 || m.enemy >= gc::kQ3MaxClients) return false;
  const int32_t means = br.game->clients[m.enemy].last_hurt_means;
  make(br, m, "hit_nokill", {shown_name(br, m.enemy), weapon_said(br, means)});
  return true;
}

// Now and then, a line about nothing in particular.
bool idle(Q3Brains& br, Q3Mind& m) {
  if (br.no_chat || !br.chat_known || watching(br, m)) return false;
  if (m.chatted_at > now_of(br) - kQuietSeconds) return false;
  if (br.game->set.game_type == gc::kQ3GameTournament) return false;
  if (q3_brain_random(br) > m.think * kIdlePerSecond) return false;
  if (!br.fast_chat) {
    if (q3_brain_random(br) > q3_brain_trait(br, m, kTraitChatRandom)) return false;
    if (q3_brain_random(br) > kIdleOdds) return false;
  }
  if (players_in_game(*br.game) <= 1 || !fit_to_type(br, m) || enemy_in_view(br, m)) return false;
  if (team_game(br)) return false;
  const bool knows = m.killed >= 0 && m.killed != m.client;
  const std::string last = knows ? spoken_name(br, m.killed) : any_opponent(br, m);
  const bool misc = q3_brain_random(br) < q3_brain_trait(br, m, kTraitChatMisc);
  make(br, m, misc ? "random_misc" : "random_insult",
       {any_opponent(br, m), last, kNoVar, kNoVar, br.game->set.map_name, any_weapon(br)});
  return true;
}

// WHAT IT HEARS.

// A heard command's words without colour marks and bytes past the printable range.
std::string uncoloured(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '^' && i + 1 < s.size() && s[i + 1] != '^') {
      ++i;
    } else if (static_cast<unsigned char>(s[i]) <= 0x7e) {
      out += s[i];
    }
  }
  return out;
}

int32_t client_named(const Q3Brains& br, std::string_view name) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!in_game(*br.game, n) && br.game->clients[n].pers.connected == Q3Connected::no) continue;
    const std::string shown = shown_name(br, n);
    const bool same = shown.size() == name.size() &&
                      std::equal(shown.begin(), shown.end(), name.begin(), [](char a, char b) {
                        return std::tolower(static_cast<unsigned char>(a)) ==
                               std::tolower(static_cast<unsigned char>(b));
                      });
    if (same) return n;
  }
  return -1;
}

int32_t bots_seated(const Q3Brains& br) {
  int32_t count = 0;
  for (const auto& m : br.minds) count += m ? 1 : 0;
  return count;
}

// A line heard tidied: the spaces made single and the synonyms put back to their words, in a chat
// line only in what was said (the speaker's name kept as it is).
void tidy(Q3Brains& br, const Q3Mind& m, std::string& text, bool chat) {
  size_t part = 0;
  Q3ChatMatch match;
  if (chat && ge::gen3::bot_find_match(br.lib.chat, text, br.reply_match, match))
    part = std::min(static_cast<size_t>(std::max(0, match.at[br.message_variable])), text.size());
  std::string said = text.substr(part);
  ge::gen3::bot_unify_spaces(said);
  ge::gen3::bot_replace_synonyms(br.lib.chat, said, q3_brain_synonyms(br, m));
  text = text.substr(0, part) + said;
}

// A tidied chat line heard, no order, answered by the reply book when the bot is free to and its
// chance says so. True when it stands to type the answer.
bool answer(Q3Brains& br, Q3Mind& m, const std::string& text) {
  Q3ChatMatch match;
  if (br.no_chat || !ge::gen3::bot_find_match(br.lib.chat, text, br.reply_match, match))
    return false;
  if ((match.subtype & br.team_subtype) != 0) return false;
  const std::string speaker = ge::gen3::bot_match_variable(match, br.speaker_variable);
  if (client_named(br, speaker) == m.client) return false;
  std::string message = ge::gen3::bot_match_variable(match, br.message_variable);
  ge::gen3::bot_unify_spaces(message);
  if (m.mood == Q3Mood::standing || team_game(br) || !fit_to_type(br, m)) return false;
  if (q3_brain_random(br) >= kReplyShare / static_cast<float>(bots_seated(br) + 1)) return false;
  if (q3_brain_random(br) >= q3_brain_trait(br, m, kTraitChatReply)) return false;
  std::array<std::string, kQ3ChatVariables> words{};
  words[6] = shown_name(br, m.client);
  words[7] = speaker;
  const std::vector<std::string_view> vars(words.begin(), words.end());
  const bool replied =
      ge::gen3::bot_reply_chat(br.lib.chat, m.chat, message, q3_brain_synonyms(br, m),
                               br.reply_context, vars, now_of(br), br.rng);
  print_notes(br);
  if (replied) m.say_to = kQ3SayAll;
  return replied;
}

}  // namespace

std::string q3_brain_easy_name(std::string_view name) {
  std::string s;
  for (const char c : name)
    if (c != ' ') s += static_cast<char>(c & 0x7f);
  const size_t open = s.find('['), close = s.find(']');
  if (open != std::string::npos && close != std::string::npos) {
    if (close > open)
      s.erase(open, close - open + 1);
    else
      s.erase(close, open - close);
  }
  if (s.size() >= 2 && std::tolower(static_cast<unsigned char>(s[0])) == 'm' &&
      std::tolower(static_cast<unsigned char>(s[1])) == 'r')
    s.erase(0, 2);
  std::string out;
  for (const char c : s) {
    const auto u = static_cast<unsigned char>(c);
    if (std::islower(u) || std::isdigit(u) || c == '_') out += c;
    if (std::isupper(u)) out += static_cast<char>(std::tolower(u));
  }
  return out;
}

bool q3_brain_learn_chat(Q3Brains& br) {
  std::string matches, synonyms;
  if (!br.lib.read || !br.lib.read("botfiles/match.h", matches) ||
      !br.lib.read("botfiles/syn.h", synonyms))
    return false;
  const auto number = [](const std::string& header, std::string_view name) {
    return q3_brain_header_number(header, name);
  };
  const int32_t normal = number(synonyms, "CONTEXT_NORMAL"),
                near_item = number(synonyms, "CONTEXT_NEARBYITEM"),
                names = number(synonyms, "CONTEXT_NAMES"),
                reply = number(synonyms, "CONTEXT_REPLY");
  const int32_t reply_chat = number(matches, "MTCONTEXT_REPLYCHAT"),
                team = number(matches, "ST_TEAM");
  br.speaker_variable = number(matches, "NETNAME");
  br.message_variable = number(matches, "MESSAGE");
  for (const int32_t n : {normal, near_item, names, reply, reply_chat, team})
    if (n < 0) return false;
  if (br.speaker_variable < 0 || br.message_variable < 0 ||
      br.speaker_variable >= kQ3ChatVariables || br.message_variable >= kQ3ChatVariables)
    return false;
  br.chat_context = static_cast<uint32_t>(normal | near_item | names);
  br.reply_context = static_cast<uint32_t>(reply);
  br.reply_match = static_cast<uint32_t>(reply_chat);
  br.team_subtype = team;
  return true;
}

bool q3_brain_chat_seat(Q3Brains& br, Q3Mind& m, std::string& why) {
  if (!br.chat_known) return true;  // a folder without the chat's headers: the bots keep quiet
  const std::string file = ge::gen3::bot_trait_text(br.lib.characters, m.character, kTraitChatFile);
  const std::string name = ge::gen3::bot_trait_text(br.lib.characters, m.character, kTraitChatName);
  if (!ge::gen3::bot_load_chat(br.lib.chat, m.chat, file, name)) {
    print_notes(br);
    why = "its chat file " + file + " could not be read";
    return false;
  }
  const std::string gender = ge::gen3::bot_trait_text(br.lib.characters, m.character, kTraitGender);
  const char g = gender.empty() ? ' ' : static_cast<char>(std::tolower(gender[0]));
  m.chat.gender = g == 'f' ? kQ3ChatFemale : g == 'm' ? kQ3ChatMale : kQ3ChatIt;
  m.chat.client = m.client;
  m.joined_at = now_of(br);
  return true;
}

bool q3_brain_chat(Q3Brains& br, Q3Mind& m, Q3ChatCause cause) {
  if (br.game == nullptr || !m.chat.chat) return false;
  m.chat.name = shown_name(br, m.client);
  switch (cause) {
    case Q3ChatCause::joined:
    case Q3ChatCause::leaving:
      return greet(br, m, cause == Q3ChatCause::leaving);
    case Q3ChatCause::map_start:
      return map_start(br, m);
    case Q3ChatCause::map_end:
      return map_end(br, m);
    case Q3ChatCause::died:
      return died(br, m);
    case Q3ChatCause::killed:
      return killed(br, m);
    case Q3ChatCause::enemy_suicide:
      return enemy_suicide(br, m);
    case Q3ChatCause::hurt_standing:
      return hurt(br, m, false);
    case Q3ChatCause::hurt_fighting:
      return hurt(br, m, true);
    case Q3ChatCause::hit_someone:
      return hit_someone(br, m);
    case Q3ChatCause::idle:
      return idle(br, m);
  }
  return false;
}

void q3_brain_say(Q3Brains& br, Q3Mind& m) {
  const std::string line = ge::gen3::bot_enter_chat(m.chat, 0, m.say_to);
  if (!line.empty() && br.lib.command) br.lib.command(m.client, line);
}

float q3_brain_chat_seconds() { return kTypingSeconds; }

bool q3_brain_read_heard(Q3Brains& br, Q3Mind& m) {
  const float now = now_of(br);
  while (!m.chat.console.empty()) {
    const Q3ConsoleLine line = m.chat.console.front();
    const bool fresh = line.time > now - (kReadAfter + q3_brain_random(br));
    if (m.chat.console.size() < kHeardBacklog && line.type == kHeardChat && fresh) break;
    ge::gen3::bot_remove_console(br.lib.chat, m.chat, line.handle);
    if (!br.chat_known) continue;
    std::string text = line.text;
    tidy(br, m, text, line.type == kHeardChat);
    if (q3_brain_obey(br, m, text)) continue;
    if (line.type == kHeardChat && answer(br, m, text)) return true;
  }
  return false;
}

std::string q3_brain_shown_name(const Q3Brains& br, int32_t n) { return shown_name(br, n); }
std::string q3_brain_spoken_name(const Q3Brains& br, int32_t n) { return spoken_name(br, n); }
int32_t q3_brain_client_named(const Q3Brains& br, std::string_view name) {
  return client_named(br, name);
}
bool q3_brain_in_game(const Q3Brains& br, int32_t n) {
  return n >= 0 && n < gc::kQ3MaxClients && in_game(*br.game, n);
}

bool q3_brain_say_now(Q3Brains& br, Q3Mind& m, std::string_view kind,
                      const std::vector<std::string>& words, int32_t say_to, int32_t to) {
  q3_brain_voice_line(br, m, kind, say_to, to);
  if (!m.chat.chat || ge::gen3::bot_initial_chat_count(m.chat, kind) == 0) return false;
  m.chat.name = shown_name(br, m.client);
  const std::vector<std::string_view> vars(words.begin(), words.end());
  ge::gen3::bot_initial_chat(br.lib.chat, m.chat, kind, q3_brain_synonyms(br, m), vars, now_of(br),
                             br.rng);
  print_notes(br);
  if (to == m.client) {  // an order to itself: only heard, as a team mate's would be
    const std::string line = ge::gen3::bot_take_chat(m.chat);
    const std::string mark(1, kNameMark);
    ge::gen3::bot_queue_console(br.lib.chat, m.chat, kHeardChat,
                                mark + "(" + m.chat.name + mark + ")" + mark + ": " + line,
                                now_of(br));
    return !line.empty();
  }
  const std::string line = ge::gen3::bot_enter_chat(m.chat, to, say_to);
  if (!line.empty() && br.lib.command) br.lib.command(m.client, line);
  return !line.empty();
}

void q3_brain_hear(Q3Server& s) {
  Q3Game& g = s.game;
  if (g.out_heard > g.out.size()) g.out_heard = 0;
  const std::shared_ptr<Q3Brains> br = s.brains;
  if (!br || !br->lib.lib) {
    g.out_heard = g.out.size();
    return;
  }
  const float now = q3_brain_now(*br);
  for (size_t i = g.out_heard; i < g.out.size(); ++i) {
    const Q3ClientText& text = g.out[i];
    const std::string_view line = text.text;
    const size_t cut = std::min(line.find(' '), line.size());
    const std::string_view word = line.substr(0, cut);
    const bool chat = word == "chat" || word == "tchat";
    if (word == "vtchat" || word == "vtell") {  // a mate's voice line to the team or to one bot
      for (auto& m : br->minds)
        if (m && text.client == m->client)
          q3_brain_hear_voice(*br, *m, line.substr(std::min(cut + 1, line.size())));
      continue;
    }
    if (!chat && word != "print") continue;
    std::string words = uncoloured(line.substr(std::min(cut + 1, line.size())));
    if (words.size() >= 2 && words.front() == '"') words = words.substr(1, words.size() - 2);
    for (auto& m : br->minds)
      if (m && m->chat.chat && (text.client < 0 || text.client == m->client))
        ge::gen3::bot_queue_console(br->lib.chat, m->chat, chat ? kHeardChat : kHeardPrint, words,
                                    now);
  }
  g.out_heard = g.out.size();
}

}  // namespace shooters_edge::server
