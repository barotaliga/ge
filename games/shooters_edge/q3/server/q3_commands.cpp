// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// WHAT PLAYERS AND THE SERVER'S CONSOLE TYPE AT QUAKE III ARENA'S RULES. A server splits a
// line into words as its console does and hands them over: `q3_client_typed` for a client's,
// `q3_console_typed` for its own.
//
// - **A client's command** is looked up by its first word, any case (`kCommands`). Chat, voice
//   and the scoreboard work at any time; during an intermission everything else typed is said
//   to everyone, command word and all. An unknown word is answered `unknown cmd`.
// - **Chat** (`say`, `say_team`, `tell`, `gc`): a line of at most 149 bytes behind the
//   speaker's name of at most 63; a team's and a mate's carry the speaker's place. A
//   tournament's players never hear its spectators. Voice lines go the same ways.
// - **Seats** (`team`, `follow`, `follownext`, `followprev`): `q3_set_team` reads the word
//   (a side, `s` to watch, `follow1`, `scoreboard`; anything else joins), holds a tournament to
//   two players and any game to its player limit, kills whoever leaves a side, finds a side a
//   leader, and has the player begin again. Sides may be changed once in five seconds.
// - **Votes** (`callvote`, `vote`, `callteamvote`, `teamvote`): a caller's vote counts for
//   yes; the match's frame decides them.
// - **Cheats** (`give`, `god`, `notarget`, `noclip`, `setviewpos`, `levelshot`) need the
//   server's leave and, but for the view's place, a living player.
// - **The scoreboard** (`q3_send_scores`): a row a connected client in rank order, as many as
//   fit 1024 bytes.
// - **The console's**: `forceteam`, the address filters (`addip`, `removeip`, `listip`; kept as
//   the server's ban list text, at most what 255 bytes hold), `entitylist` and `abort_podium`
//   (q3_podium.cpp); a dedicated server says whatever else is typed to everyone.
//
// ge:summary Quake III Arena's rules: typed commands, chat, seats, votes, cheats, scores, bans
// ge:keywords q3 q3-commands client-command console-command say say-team tell voice-chat
// ge:keywords set-team follow follow-cycle stop-following callvote vote team-vote give god noclip
// ge:keywords setviewpos scoreboard scores forceteam addip removeip ip-filter ban
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <iterator>
#include <span>
#include <string_view>

#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {

namespace {

using Words = std::span<const std::string_view>;

constexpr int32_t kSpectators = gc::kQ3TeamSpectator;
constexpr size_t kLineBytes = 1024;
constexpr size_t kSpeakerBytes = 63, kSaidBytes = 149, kNameBytes = kQ3NameChars - 1;
constexpr int32_t kSideChangeEveryMs = 5000;
constexpr int32_t kSuicideDamage = 100000;
constexpr char kNameMark = '\x19';  // sets a speaker's name off from what he says

// The words from `first` on with a space between, as long as they fit a line.
std::string joined(Words words, size_t first) {
  std::string line;
  for (size_t i = first; i < words.size(); ++i) {
    if (line.size() + words[i].size() >= kLineBytes - 1) break;
    line += words[i];
    if (i + 1 < words.size()) line += ' ';
  }
  return line;
}

std::string cut(std::string text, size_t bytes) {
  if (text.size() > bytes) text.resize(bytes);
  return text;
}

bool digit(int c) { return c >= '0' && c <= '9'; }

void print_to(Q3Game& g, int32_t client, std::string_view line) {
  q3_send(g, client, "print \"" + std::string(line) + "\"");
}

// One command a client typed.
struct Typed {
  Q3Game& g;
  int32_t n;
  Q3Ent& e;
  Q3Client& c;
  Words words;

  std::string_view word(size_t i) const { return i < words.size() ? words[i] : std::string_view{}; }
  std::string from(size_t first) const { return joined(words, first); }
  void answer(std::string_view line) const { print_to(g, n, line); }
};

// CHAT.

enum class Say : uint8_t { all, team, tell };

struct Heard {
  Say mode;
  std::string speaker;  // the name as shown, with what sets it off
  char colour;
  std::string text;
};

void say_to(Q3Game& g, const Q3Ent& speaker, int32_t to, const Heard& line) {
  if (to < 0 || to >= gc::kQ3MaxClients) return;
  const Q3Ent& other = g.ents[to];
  const Q3Client& o = g.clients[to];
  if (!other.in_use || !other.is_client || o.pers.connected != Q3Connected::yes) return;
  const bool to_team = line.mode == Say::team;
  if (to_team && !q3_same_team(g, speaker, other)) return;
  // A tournament's two players hear nobody who watches.
  const bool watcher = g.client_of(speaker).sess.team != gc::kQ3TeamFree;
  if (g.set.game_type == gc::kQ3GameTournament && watcher && o.sess.team == gc::kQ3TeamFree) return;
  std::string command = to_team ? "tchat \"" : "chat \"";
  command += line.speaker;
  command += '^';
  command += line.colour;
  q3_send(g, to, command + line.text + "\"");
}

// The speaker's name in a team's or a mate's line: bracketed, then his place when it is known.
std::string bracketed(std::string_view name, std::string_view brackets, const std::string* place) {
  std::string out{kNameMark, brackets[0]};
  out += name;
  out += "^7";
  out += kNameMark;
  out += brackets[1];
  if (place) out += " (" + *place + ")";
  out += kNameMark;
  return out + ": ";
}

// `speaker` says `words`: to `target` alone when there is one (-1: to all who may hear).
void say(Q3Game& g, Q3Ent& speaker, int32_t target, Say mode, std::string_view words) {
  const Q3Client& c = g.client_of(speaker);
  const std::string& name = c.pers.name;
  const bool sides = g.set.game_type >= gc::kQ3GameTeam;
  if (mode == Say::team && !sides) mode = Say::all;
  std::string place;
  const auto placed = [&] {
    const bool known = q3_team_place_text(g, speaker, place);
    place = cut(std::move(place), kSpeakerBytes);
    return known ? &place : nullptr;
  };
  Heard line{mode, {}, '2', cut(std::string(words), kSaidBytes)};
  if (mode == Say::all) {
    q3_log(g, "say: " + name + ": " + std::string(words));
    line.speaker = name + "^7" + kNameMark + ": ";
  } else if (mode == Say::team) {
    q3_log(g, "sayteam: " + name + ": " + std::string(words));
    line.speaker = bracketed(name, "()", placed());
    line.colour = '5';
  } else {
    const Q3Client* const mate = q3_player(g, target);
    const bool own_side = sides && mate && mate->sess.team == c.sess.team;
    line.speaker = bracketed(name, "[]", own_side ? placed() : nullptr);
    line.colour = '6';
  }
  line.speaker = cut(std::move(line.speaker), kSpeakerBytes);
  if (target >= 0) return say_to(g, speaker, target, line);
  if (g.set.dedicated) q3_print(g, line.speaker + line.text + "\n");
  for (int32_t to = 0; to < g.level.max_clients; ++to) say_to(g, speaker, to, line);
}

struct Voice {
  std::string_view id;
  bool sound_only = false;
};

void voice_to(Q3Game& g, const Q3Ent& speaker, int32_t to, Say mode, const Voice& v) {
  if (to < 0 || to >= gc::kQ3MaxClients || g.set.game_type == gc::kQ3GameTournament) return;
  const Q3Ent& other = g.ents[to];
  if (!other.in_use || !other.is_client) return;
  if (mode == Say::team && !q3_same_team(g, speaker, other)) return;
  struct Way {
    std::string_view command;
    char colour;
  };
  constexpr Way kWays[] = {{"vchat", '2'}, {"vtchat", '5'}, {"vtell", '6'}};
  const Way& way = kWays[static_cast<size_t>(mode)];
  std::string command(way.command);
  for (const int32_t number : {int32_t{v.sound_only}, speaker.s.number, int32_t{way.colour}})
    command += " " + std::to_string(number);
  q3_send(g, to, command + " " + std::string(v.id));
}

void voice(Q3Game& g, const Q3Ent& speaker, int32_t target, Say mode, const Voice& v) {
  if (mode == Say::team && g.set.game_type < gc::kQ3GameTeam) mode = Say::all;
  if (target >= 0) return voice_to(g, speaker, target, mode, v);
  if (g.set.dedicated)
    q3_print(g, "voice: " + g.client_of(speaker).pers.name + " " + std::string(v.id) + "\n");
  for (int32_t to = 0; to < g.level.max_clients; ++to) voice_to(g, speaker, to, mode, v);
}

// `skip` words of the command are not part of what is said.
void chat(const Typed& t, Say mode, size_t skip = 1) {
  if (skip && t.words.size() < 2) return;
  say(t.g, t.e, -1, mode, t.from(skip));
}

void voice_chat(const Typed& t, Say mode, bool sound_only) {
  if (t.words.size() < 2) return;
  const std::string id = t.from(1);
  voice(t.g, t.e, -1, mode, {id, sound_only});
}

// A line for one player, by his slot: he hears it, and so does the speaker unless he is a bot.
template <typename Send>
void whisper(const Typed& t, std::string_view logged_as, Send&& send) {
  if (t.words.size() < 2) return;
  const int32_t to = q3_read_int(t.word(1));
  if (to < 0 || to >= t.g.level.max_clients) return;
  const Q3Ent& target = t.g.ents[to];
  if (!target.in_use || !target.is_client) return;
  const std::string text = t.from(2);
  q3_log(t.g, std::string(logged_as) + ": " + t.c.pers.name + " to " + t.g.clients[to].pers.name +
                  ": " + text);
  send(to, text);
  if (to != t.n && !q3_is_bot(t.e)) send(t.n, text);
}

void tell(const Typed& t) {
  whisper(t, "tell",
          [&](int32_t to, const std::string& text) { say(t.g, t.e, to, Say::tell, text); });
}

void voice_tell(const Typed& t, bool sound_only) {
  whisper(t, "vtell", [&](int32_t to, const std::string& text) {
    voice(t.g, t.e, to, Say::tell, {text, sound_only});
  });
}

// A voice line to `to` and to the speaker, neither of them a bot.
void taunt_pair(const Typed& t, int32_t to, std::string_view id) {
  for (const int32_t hears : {to, t.n})
    if (!q3_is_bot(t.g.ents[hears])) voice(t.g, t.e, hears, Say::tell, {id});
}

// A taunt picks its own line: for whoever just killed the speaker, for whom he just killed, for
// a mate with an award showing, or else for everyone.
void voice_taunt(const Typed& t) {
  Q3Game& g = t.g;
  if (const Q3Client* const killer = q3_player(g, t.e.enemy);
      killer && killer->last_killed_client == t.e.s.number) {
    taunt_pair(t, t.e.enemy, "death_insult");
    t.e.enemy = -1;
    return;
  }
  const int32_t victim = t.c.last_killed_client;
  if (victim >= 0 && victim != t.e.s.number && g.ents[victim].is_client) {
    const bool by_gauntlet = g.clients[victim].last_hurt_means == gc::kQ3MeansGauntlet;
    taunt_pair(t, victim, by_gauntlet ? "kill_gauntlet" : "kill_insult");
    t.c.last_killed_client = -1;
    return;
  }
  if (g.set.game_type >= gc::kQ3GameTeam)
    for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
      const Q3Client& mate = g.clients[n];
      const bool mine = g.ents[n].is_client && n != t.n && mate.sess.team == t.c.sess.team;
      if (mine && mate.reward_time > g.level.time) return taunt_pair(t, n, "praise");
    }
  voice(g, t.e, -1, Say::all, {"taunt"});
}

// An order by number for one player. One past the last order says the first game type's name.
void order(const Typed& t) {
  constexpr std::string_view kOrders[] = {
      "hold your position", "hold this position", "come here", "cover me",
      "guard location",     "search and destroy", "report",    "Free For All",
  };
  const int32_t to = q3_read_int(t.word(1)), which = q3_read_int(t.word(2));
  if (to < 0 || to >= gc::kQ3MaxClients) return;
  if (which < 0 || which >= static_cast<int32_t>(std::size(kOrders))) return;
  for (const int32_t hears : {to, t.n})
    say(t.g, t.e, hears, Say::tell, kOrders[static_cast<size_t>(which)]);
}

// SEATS.

// What a word asks for when it asks to watch.
struct Seat {
  int32_t team = gc::kQ3TeamFree;
  Q3Spectator how = Q3Spectator::no;
  int32_t watched = 0;
};
struct SeatWord {
  std::string_view word;
  Seat seat;
};
constexpr SeatWord kWatching[] = {
    {"scoreboard", {kSpectators, Q3Spectator::scoreboard}},
    {"score", {kSpectators, Q3Spectator::scoreboard}},
    {"follow1", {kSpectators, Q3Spectator::follow, -1}},
    {"follow2", {kSpectators, Q3Spectator::follow, -2}},
    {"spectator", {kSpectators, Q3Spectator::free}},
    {"s", {kSpectators, Q3Spectator::free}},
};

bool any_of_words(std::string_view word, std::initializer_list<std::string_view> among) {
  return std::ranges::any_of(among, [&](std::string_view w) { return q3_same_text(word, w); });
}

// The side `want` names in a team game (any other word: the smaller side), or -1 when the
// server keeps the sides level and that side is two ahead already.
int32_t side_asked(Q3Game& g, int32_t n, std::string_view want) {
  int32_t team = any_of_words(want, {"red", "r"})    ? gc::kQ3TeamRed
                 : any_of_words(want, {"blue", "b"}) ? gc::kQ3TeamBlue
                                                     : q3_pick_team(g, n);
  if (!g.set.team_force_balance) return team;
  // The counts leave out, and the refusal goes to, whoever this player's view is of.
  const int32_t viewed = g.clients[n].ps.client;
  const int32_t reds = q3_team_count(g, viewed, gc::kQ3TeamRed);
  const int32_t blues = q3_team_count(g, viewed, gc::kQ3TeamBlue);
  const bool red = team == gc::kQ3TeamRed;
  if ((red ? reds - blues : blues - reds) <= 1) return team;
  q3_send(
      g, viewed,
      red ? "cp \"Red team has too many players.\n\"" : "cp \"Blue team has too many players.\n\"");
  return -1;
}

void kill_self(Q3Game& g, Q3Ent& e, int32_t health) {
  e.flags &= ~kQ3FlGodMode;
  g.client_of(e).ps.stats[gc::kQ3StatHealth] = e.health = health;
  const int32_t n = q3_num(g, e);
  q3_die_player(
      g, e,
      {.inflictor = n, .attacker = n, .damage = kSuicideDamage, .means = gc::kQ3MeansSuicide});
}

// A tournament player who gives up his seat has lost.
void count_forfeit(const Q3Game& g, Q3Client& c) {
  if (g.set.game_type == gc::kQ3GameTournament && c.sess.team == gc::kQ3TeamFree) ++c.sess.losses;
}

void show_team(const Typed& t) {
  constexpr std::string_view kSeats[] = {"Free team\n", "Red team\n", "Blue team\n",
                                         "Spectator team\n"};
  const int32_t team = t.c.sess.team;
  if (team >= 0 && team < gc::kQ3TeamCount) t.answer(kSeats[team]);
}

void change_team(const Typed& t) {
  if (t.words.size() != 2) return show_team(t);
  const int32_t now = t.g.level.time;
  if (t.c.switch_team_time > now)
    return t.answer("May not switch teams more than once per 5 seconds.\n");
  count_forfeit(t.g, t.c);
  q3_set_team(t.g, t.e, t.word(1));
  t.c.switch_team_time = now + kSideChangeEveryMs;
}

std::string lowered_plain(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c == 27)
      ++i;  // an escape and the byte after it
    else if (c >= 32 && c < 128)
      out += static_cast<char>(q3_lower(c));
  }
  return out;
}

// The playing client `who` names, by slot when it starts with a digit, else by name without
// case or control bytes: -1 (and `t` is told why) when there is none.
int32_t named_client(const Typed& t, std::string_view who) {
  const Q3Game& g = t.g;
  const auto active = [&](int32_t n) { return g.clients[n].pers.connected == Q3Connected::yes; };
  if (digit(who.empty() ? 0 : who[0])) {
    const int32_t n = q3_read_int(who);
    const bool in_range = n >= 0 && n < g.level.max_clients;
    if (in_range && active(n)) return n;
    t.answer(in_range ? "Client " + std::to_string(n) + " is not active\n"
                      : "Bad client slot: " + std::to_string(n) + "\n");
    return -1;
  }
  const std::string wanted = lowered_plain(who);
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (active(n) && lowered_plain(g.clients[n].pers.name) == wanted) return n;
  t.answer("User " + std::string(who) + " is not on the server\n");
  return -1;
}

void follow(const Typed& t) {
  Q3Session& sess = t.c.sess;
  if (t.words.size() != 2) {
    if (sess.spectator == Q3Spectator::follow) q3_stop_following(t.g, t.e);
    return;
  }
  const int32_t whom = named_client(t, t.word(1));
  if (whom < 0 || whom == t.n || t.g.clients[whom].sess.team == kSpectators) return;
  count_forfeit(t.g, t.c);
  if (sess.team != kSpectators) q3_set_team(t.g, t.e, "spectator");
  sess.spectator = Q3Spectator::follow;
  sess.spectator_client = whom;
}

// VOTES.

// A vote may run one command, never a second one behind it.
bool chains(std::string_view word) { return word.find(';') != std::string_view::npos; }

bool says_yes(std::string_view word) {
  const auto at = [&](size_t i) { return i < word.size() ? word[i] : '\0'; };
  return at(0) == 'y' || at(1) == 'Y' || at(1) == '1';
}

// Why `t` may not call a vote now, or null.
const char* no_vote_call(const Typed& t, bool one_running, bool team_vote) {
  if (!t.g.set.allow_vote) return "Voting not allowed here.\n";
  if (one_running)
    return team_vote ? "A team vote is already in progress.\n" : "A vote is already in progress.\n";
  if (t.c.sess.team == kSpectators) return "Not allowed to call a vote as spectator.\n";
  return nullptr;
}

void call_vote(const Typed& t) {
  Q3Game& g = t.g;
  Q3Level& level = g.level;
  if (const char* const why = no_vote_call(t, level.vote_time != 0, false)) return t.answer(why);
  const std::string what(t.word(1)), value(t.word(2));
  const bool chained = chains(what) || chains(value);
  const bool votable = any_of_words(what, {"map_restart", "nextmap", "map", "g_gametype", "kick",
                                           "clientkick", "g_doWarmup", "timelimit", "fraglimit"});
  if (chained || !votable) {
    t.answer("Invalid vote string.\n");
    if (!chained)
      t.answer(
          "Vote commands are: map_restart, nextmap, map <mapname>, g_gametype <n>, kick "
          "<player>, clientkick <clientnum>, g_doWarmup, timelimit <time>, fraglimit "
          "<frags>.\n");
    return;
  }
  // A vote that passed and is still to be run is run now.
  if (std::exchange(level.vote_execute_time, 0)) g.console.push_back(level.vote_string);

  const std::string& next_map = g.set.next_map;
  std::string asked = what + " \"" + value + "\"", shown;
  if (q3_same_text(what, "g_gametype")) {
    constexpr std::string_view kGames[] = {"Free For All",    "Tournament",       "Single Player",
                                           "Team Deathmatch", "Capture the Flag", "One Flag CTF",
                                           "Overload",        "Harvester"};
    const int32_t type = q3_read_int(value);
    if (type < 0 || type >= gc::kQ3GameTypeCount || type == gc::kQ3GameSinglePlayer)
      return t.answer("Invalid gametype.\n");
    asked = what + " " + std::to_string(type);
    shown = what + " " + std::string(kGames[type]);
  } else if (q3_same_text(what, "map")) {
    // The map after stays what it was.
    asked = what + " " + value;
    if (!next_map.empty()) asked += "; set nextmap \"" + next_map + "\"";
  } else if (q3_same_text(what, "nextmap")) {
    if (next_map.empty()) return t.answer("nextmap not set.\n");
    asked = "vstr nextmap";
  }
  level.vote_string = asked;
  level.vote_display = shown.empty() ? asked : shown;

  print_to(g, -1, t.c.pers.name + " called a vote.\n");
  for (int32_t n = 0; n < level.max_clients; ++n) g.clients[n].ps.entity_flags &= ~gc::kQ3EfVoted;
  t.c.ps.entity_flags |= gc::kQ3EfVoted;
  level.vote_time = level.time;
  level.vote_yes = 1;
  level.vote_no = 0;
  q3_set_config(g, kQ3CsVoteTime, std::to_string(level.vote_time));
  q3_set_config(g, kQ3CsVoteString, level.vote_display);
  q3_set_config(g, kQ3CsVoteYes, "1");
  q3_set_config(g, kQ3CsVoteNo, "0");
}

// One ballot: who may cast it, and the tally it lands in.
struct Ballot {
  bool open;
  int32_t cast_flag;
  int32_t& yes;
  int32_t& no;
  int yes_text, no_text;  // the numbered texts the tallies are told in
  std::string_view kind;  // "vote" or "team vote"
};

void cast(const Typed& t, const Ballot& b) {
  std::string kind(b.kind);
  if (!b.open) return t.answer("No " + kind + " in progress.\n");
  kind[0] = static_cast<char>(kind[0] - ('a' - 'A'));  // a sentence starts with it from here on
  if (t.c.ps.entity_flags & b.cast_flag) return t.answer(kind + " already cast.\n");
  if (t.c.sess.team == kSpectators) return t.answer("Not allowed to vote as spectator.\n");
  t.answer(kind + " cast.\n");
  t.c.ps.entity_flags |= b.cast_flag;
  const bool yes = says_yes(t.word(1));
  q3_set_config(t.g, yes ? b.yes_text : b.no_text, std::to_string(yes ? ++b.yes : ++b.no));
}

void vote(const Typed& t) {
  Q3Level& level = t.g.level;
  cast(t, {level.vote_time != 0, gc::kQ3EfVoted, level.vote_yes, level.vote_no, kQ3CsVoteYes,
           kQ3CsVoteNo, "vote"});
}

// A team's votes are kept by side: 0 red, 1 blue, -1 for a player on neither.
int side_index(const Q3Client& c) {
  const int32_t team = c.sess.team;
  return team == gc::kQ3TeamRed || team == gc::kQ3TeamBlue ? team - gc::kQ3TeamRed : -1;
}

void team_vote(const Typed& t) {
  const int side = side_index(t.c);
  if (side < 0) return;
  Q3Level& level = t.g.level;
  cast(t, {level.team_vote_time[side] != 0, gc::kQ3EfTeamVoted, level.team_vote_yes[side],
           level.team_vote_no[side], kQ3CsTeamVoteYes + side, kQ3CsTeamVoteNo + side, "team vote"});
}

// The slot a vote for a leader names: the caller's own when it names nobody, a number of up to
// three digits taken as a slot, else a team mate by name. -1 (and `t` is told) when it fits
// nobody.
int32_t leader_named(const Typed& t, const std::string& who) {
  const Q3Game& g = t.g;
  if (who.empty()) return t.c.ps.client;
  size_t digits = 0;
  while (digits < 3 && digits < who.size() && digit(who[digits])) ++digits;
  if (digits == 3 || digits == who.size()) {
    const int32_t n = q3_read_int(who);
    const bool in_range = n >= 0 && n < g.level.max_clients;
    if (in_range && g.ents[n].in_use) return n;
    t.answer(in_range ? "Client " + std::to_string(n) + " is not active\n"
                      : "Bad client slot: " + std::to_string(n) + "\n");
    return -1;
  }
  const std::string wanted = q3_clean_text(cut(who, kNameBytes));
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    const Q3Client& mate = g.clients[n];
    if (mate.pers.connected == Q3Connected::no || mate.sess.team != t.c.sess.team) continue;
    if (q3_same_text(q3_clean_text(cut(mate.pers.name, kNameBytes)), wanted)) return n;
  }
  t.answer(who + " is not a valid player on your team.\n");
  return -1;
}

void call_team_vote(const Typed& t) {
  const int side = side_index(t.c);
  if (side < 0) return;
  Q3Game& g = t.g;
  Q3Level& level = g.level;
  const int32_t team = t.c.sess.team;
  if (const char* const why = no_vote_call(t, level.team_vote_time[side] != 0, true))
    return t.answer(why);
  const std::string what(t.word(1)), who = t.from(2);
  const bool chained = chains(what) || chains(who);
  if (chained || !q3_same_text(what, "leader")) {
    t.answer("Invalid vote string.\n");
    if (!chained) t.answer("Team vote commands are: leader <player>.\n");
    return;
  }
  const int32_t leader = leader_named(t, who);
  if (leader < 0) return;
  level.team_vote_string[side] = what + " " + std::to_string(leader);

  for (int32_t n = 0; n < level.max_clients; ++n) {
    Q3Client& mate = g.clients[n];
    if (mate.sess.team != team) continue;
    if (mate.pers.connected != Q3Connected::no)
      print_to(g, n, t.c.pers.name + " called a team vote.\n");
  }
  for (int32_t n = 0; n < level.max_clients; ++n)
    if (g.clients[n].sess.team == team) g.clients[n].ps.entity_flags &= ~gc::kQ3EfTeamVoted;
  t.c.ps.entity_flags |= gc::kQ3EfTeamVoted;
  level.team_vote_time[side] = level.time;
  level.team_vote_yes[side] = 1;
  level.team_vote_no[side] = 0;
  q3_set_config(g, kQ3CsTeamVoteTime + side, std::to_string(level.time));
  q3_set_config(g, kQ3CsTeamVoteString + side, level.team_vote_string[side]);
  q3_set_config(g, kQ3CsTeamVoteYes + side, "1");
  q3_set_config(g, kQ3CsTeamVoteNo + side, "0");
}

// CHEATS AND THE REST.

bool may_cheat(const Typed& t, bool alive_only = true) {
  const char* why = nullptr;
  if (!t.g.set.cheats)
    why = "Cheats are not enabled on this server.\n";
  else if (alive_only && t.e.health <= 0)
    why = "You must be alive to use this command.\n";
  if (why) t.answer(why);
  return !why;
}

// An item made where the player stands, taken at once.
void give_item(const Typed& t, std::string_view pickup_name) {
  const auto items = gc::q3_items(t.g.set.team_arena);
  size_t item = 1;
  while (item < items.size() && !q3_same_text(items[item].pickup_name, pickup_name)) ++item;
  if (item >= items.size()) return;
  Q3Game& g = t.g;
  Q3Ent& made = q3_spawn(g);
  made.class_name = items[item].class_name;
  gc::q3_put(made.s.origin, t.e.r.origin);
  q3_spawn_item(g, made, static_cast<int32_t>(item));
  if (made.item) {  // not one the server keeps out
    q3_think_item_finish(g, made);
    q3_touch_item(g, made, t.e);
  }
  if (made.in_use) q3_free(g, made);
}

void give(const Typed& t) {
  if (!may_cheat(t)) return;
  const std::string what = t.from(1);
  const bool all = q3_same_text(what, "all");
  gc::Q3PlayerState& ps = t.c.ps;

  struct Stock {
    std::string_view name;
    void (*fill)(Q3Ent&, gc::Q3PlayerState&);
  };
  static constexpr Stock kStocks[] = {
      {"health", [](Q3Ent& e, gc::Q3PlayerState& p) { e.health = p.stats[gc::kQ3StatMaxHealth]; }},
      {"weapons",
       [](Q3Ent&, gc::Q3PlayerState& p) {
         // Every weapon but the hook.
         const int32_t every = (1 << gc::kQ3WeaponCount) - 1 - (1 << gc::kQ3WeaponNone);
         p.stats[gc::kQ3StatWeapons] = every - (1 << gc::kQ3GrapplingHook);
       }},
      {"ammo", [](Q3Ent&, gc::Q3PlayerState& p) { std::ranges::fill(p.ammo, 999); }},
      {"armor", [](Q3Ent&, gc::Q3PlayerState& p) { p.stats[gc::kQ3StatArmor] = 200; }},
  };
  for (const Stock& stock : kStocks) {
    if (!all && !q3_same_text(what, stock.name)) continue;
    stock.fill(t.e, ps);
    if (stock.name == "weapons" && t.g.set.team_arena)  // Team Arena's weapons too
      ps.stats[gc::kQ3StatWeapons] |=
          (1 << gc::kQ3TeamArenaWeaponCount) - (1 << gc::kQ3WeaponCount);
    if (!all) return;
  }
  if (all) return;

  struct Award {
    std::string_view name;
    int32_t counter;
  };
  static constexpr Award kAwards[] = {{"excellent", gc::kQ3PersExcellent},
                                      {"impressive", gc::kQ3PersImpressive},
                                      {"gauntletaward", gc::kQ3PersGauntletFrag},
                                      {"defend", gc::kQ3PersDefend},
                                      {"assist", gc::kQ3PersAssist}};
  for (const Award& award : kAwards)
    if (q3_same_text(what, award.name)) {
      ++ps.persistant[award.counter];
      return;
    }
  give_item(t, what);
}

void toggled(const Typed& t, std::string_view what, bool on) {
  t.answer(std::string(what) + (on ? " ON\n" : " OFF\n"));
}

void flip_flag(const Typed& t, int32_t flag, std::string_view what) {
  if (!may_cheat(t)) return;
  t.e.flags ^= flag;
  toggled(t, what, (t.e.flags & flag) != 0);
}

void noclip(const Typed& t) {
  if (!may_cheat(t)) return;
  t.c.noclip = !t.c.noclip;
  toggled(t, "noclip", t.c.noclip);
}

void level_shot(const Typed& t) {
  if (!may_cheat(t)) return;
  if (t.g.set.game_type != gc::kQ3GameFreeForAll)
    return t.answer("Must be in g_gametype 0 for levelshot\n");
  q3_begin_intermission(t.g);
  q3_send(t.g, t.n, "clientLevelShot");
}

void team_task(const Typed& t) {
  if (t.words.size() != 2) return;
  q3_info_set(t.g.user_info[t.n], "teamtask", std::to_string(q3_read_int(t.word(1))));
  q3_client_userinfo_changed(t.g, t.n);
}

void kill(const Typed& t) {
  if (t.c.sess.team == kSpectators || t.e.health <= 0) return;
  kill_self(t.g, t.e, -999);
}

void where(const Typed& t) {
  std::string at = "(";
  for (int axis = 0; axis < 3; ++axis)
    at += std::to_string(static_cast<int32_t>(t.e.s.origin[axis])) + (axis < 2 ? " " : ")\n");
  t.answer(at);
}

void set_view_place(const Typed& t) {
  if (!may_cheat(t, false)) return;
  if (t.words.size() != 5) return t.answer("usage: setviewpos x y z yaw\n");
  float number[4];
  for (size_t i = 0; i < 4; ++i) number[i] = q3_read_float(t.word(i + 1));
  q3_teleport_player(t.g, t.e, {number[0], number[1], number[2]}, {0, number[3], 0});
}

struct Command {
  std::string_view name;
  void (*run)(const Typed&);
  bool at_intermission = false;  // also heard between maps
};
constexpr Command kCommands[] = {
    {"say", [](const Typed& t) { chat(t, Say::all); }, true},
    {"say_team", [](const Typed& t) { chat(t, Say::team); }, true},
    {"tell", tell, true},
    {"vsay", [](const Typed& t) { voice_chat(t, Say::all, false); }, true},
    {"vsay_team", [](const Typed& t) { voice_chat(t, Say::team, false); }, true},
    {"vtell", [](const Typed& t) { voice_tell(t, false); }, true},
    {"vosay", [](const Typed& t) { voice_chat(t, Say::all, true); }, true},
    {"vosay_team", [](const Typed& t) { voice_chat(t, Say::team, true); }, true},
    {"votell", [](const Typed& t) { voice_tell(t, true); }, true},
    {"vtaunt", voice_taunt, true},
    {"score", [](const Typed& t) { q3_send_scores(t.g, t.e); }, true},
    {"give", give},
    {"god", [](const Typed& t) { flip_flag(t, kQ3FlGodMode, "godmode"); }},
    {"notarget", [](const Typed& t) { flip_flag(t, kQ3FlNoTarget, "notarget"); }},
    {"noclip", noclip},
    {"kill", kill},
    {"teamtask", team_task},
    {"levelshot", level_shot},
    {"follow", follow},
    {"follownext", [](const Typed& t) { q3_follow_cycle(t.g, t.e, 1); }},
    {"followprev", [](const Typed& t) { q3_follow_cycle(t.g, t.e, -1); }},
    {"team", change_team},
    {"where", where},
    {"callvote", call_vote},
    {"vote", vote},
    {"callteamvote", call_team_vote},
    {"teamvote", team_vote},
    {"gc", order},
    {"setviewpos", set_view_place},
    {"stats", [](const Typed&) {}},
};

// ADDRESS FILTERS.

bool spare(const Q3Ban& ban) {
  return std::ranges::all_of(ban.want, [](uint8_t b) { return b == 255; });
}

// Reads "192.168.*.7" into a filter: a number is a byte that must match, a star any byte, and
// fewer than four parts leave the rest any. False (and the console is told) for anything else.
bool read_filter(Q3Game& g, std::string_view text, Q3Ban& out) {
  Q3Ban filter;
  size_t i = 0;
  for (int part = 0; part < 4; ++part) {
    const int c = i < text.size() ? text[i] : 0;
    if (digit(c)) {
      uint32_t value = 0;
      for (; i < text.size() && digit(text[i]); ++i)
        value = value * 10 + static_cast<uint32_t>(text[i] - '0');
      filter.want[part] = static_cast<uint8_t>(value);
      filter.mask[part] = 255;
    } else if (c == '*') {
      ++i;
    } else {
      q3_print(g,
               "Bad filter address: " + std::string(text.substr(std::min(i, text.size()))) + "\n");
      return false;
    }
    if (i >= text.size()) break;
    ++i;  // whatever parts them
  }
  out = filter;
  return true;
}

// The filters as the server keeps them between maps: as many as its setting's text holds.
void keep_filters(Q3Game& g) {
  constexpr size_t kSettingBytes = 256;
  std::string list;
  for (const Q3Ban& ban : g.bans) {
    if (spare(ban)) continue;
    std::string one;
    for (int part = 0; part < 4; ++part) {
      one += ban.mask[part] == 255 ? std::to_string(ban.want[part]) : "*";
      one += part < 3 ? '.' : ' ';
    }
    if (list.size() + one.size() >= kSettingBytes) {
      q3_print(g, "The ban list is full: the filters after " + one + "are not kept.\n");
      break;
    }
    list += one;
  }
  g.set.ban_ips = std::move(list);
}

void add_filter(Q3Game& g, std::string_view text) {
  constexpr size_t kMost = 1024;
  auto slot = std::ranges::find_if(g.bans, spare);
  if (slot == g.bans.end()) {
    if (g.bans.size() == kMost) return q3_print(g, "IP filter list is full\n");
    slot = g.bans.insert(slot, Q3Ban{});
  }
  if (!read_filter(g, text, *slot)) std::ranges::fill(slot->want, uint8_t{255});
  keep_filters(g);
}

void remove_filter(Q3Game& g, std::string_view text) {
  Q3Ban gone;
  if (!read_filter(g, text, gone)) return;
  const auto same = [&](const Q3Ban& ban) {
    return std::ranges::equal(ban.mask, gone.mask) && std::ranges::equal(ban.want, gone.want);
  };
  const auto found = std::ranges::find_if(g.bans, same);
  if (found == g.bans.end()) return q3_print(g, "Didn't find " + std::string(text) + ".\n");
  std::ranges::fill(found->want, uint8_t{255});
  q3_print(g, "Removed.\n");
  keep_filters(g);
}

// The connected client the console names, by slot or by his name as it stands: -1 when none.
int32_t console_named(Q3Game& g, std::string_view who) {
  const auto connected = [&](int32_t n) { return g.clients[n].pers.connected != Q3Connected::no; };
  if (digit(who.empty() ? 0 : who[0])) {
    const int32_t n = q3_read_int(who);
    const bool in_range = n >= 0 && n < g.level.max_clients;
    if (in_range && connected(n)) return n;
    q3_print(g, in_range ? "Client " + std::to_string(n) + " is not connected\n"
                         : "Bad client slot: " + std::to_string(n) + "\n");
    return -1;
  }
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (connected(n) && q3_same_text(g.clients[n].pers.name, who)) return n;
  q3_print(g, "User " + std::string(who) + " is not on the server\n");
  return -1;
}

// An entity's kind in words; past the named kinds (an event's), its number.
std::string kind_name(int32_t kind) {
  static constexpr std::string_view kNames[] = {
      "general", "player",  "item",         "missile",          "mover",     "beam",
      "portal",  "speaker", "push trigger", "teleport trigger", "invisible", "grapple",
  };
  if (kind >= 0 && kind < static_cast<int32_t>(std::size(kNames))) return std::string(kNames[kind]);
  return std::to_string(kind);
}

void list_entities(Q3Game& g) {
  for (int32_t n = 1; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!e.in_use) continue;
    q3_print(
        g, std::to_string(n) + ": " + kind_name(e.s.type) + " " + std::string(e.class_name) + "\n");
  }
}

}  // namespace

void q3_client_typed(Q3Game& g, int32_t n, Words words) {
  if (g.module) return q3_mod_typed(g, n, words);
  if (n < 0 || n >= gc::kQ3MaxClients || !g.ents[n].is_client) return;
  const Typed t{g, n, g.ents[n], g.clients[n], words};
  const std::string_view name = t.word(0);
  const Command* const known =
      std::ranges::find_if(kCommands, [&](const Command& c) { return q3_same_text(c.name, name); });
  const bool found = known != std::end(kCommands);
  // Between maps anything but talk and the scores is said aloud, command word and all.
  if (g.level.intermission_time && !(found && known->at_intermission)) return chat(t, Say::all, 0);
  if (!found) return t.answer("unknown cmd " + std::string(name) + "\n");
  known->run(t);
}

bool q3_console_typed(Q3Game& g, Words words) {
  if (g.module) return q3_mod_console(g, words);
  const std::string_view name = words.empty() ? std::string_view{} : words[0];
  const auto is = [&](std::string_view command) { return q3_same_text(name, command); };
  const auto word = [&](size_t i) { return i < words.size() ? words[i] : std::string_view{}; };
  if (is("entitylist")) {
    list_entities(g);
  } else if (is("forceteam")) {
    if (const int32_t n = console_named(g, word(1)); n >= 0) q3_set_team(g, g.ents[n], word(2));
  } else if (is("addip")) {
    if (words.size() < 2)
      q3_print(g, "Usage:  addip <ip-mask>\n");
    else
      add_filter(g, word(1));
  } else if (is("removeip")) {
    if (words.size() < 2)
      q3_print(g, "Usage:  sv removeip <ip-mask>\n");
    else
      remove_filter(g, word(1));
  } else if (is("listip")) {
    q3_print(g, "Filters: " + g.set.ban_ips + "\n");
  } else if (is("abort_podium")) {
    q3_podium_abort(g);
  } else if (g.set.dedicated) {
    // A dedicated server's console says whatever else is typed.
    q3_send(g, -1, "print \"server: " + joined(words, is("say") ? 1 : 0) + "\"");
  } else {
    return false;
  }
  return true;
}

void q3_read_bans(Q3Game& g) {
  const std::string kept = g.set.ban_ips;
  g.bans.clear();
  // Each filter is followed by a space: one that is not is not read. The setting is written
  // anew with every filter read, and left as it was when none is.
  for (size_t at = 0, end; (end = kept.find(' ', at)) != std::string::npos;) {
    if (end > at) add_filter(g, std::string_view(kept).substr(at, end - at));
    at = kept.find_first_not_of(' ', end);
    if (at == std::string::npos) break;
  }
}

bool q3_address_banned(const Q3Game& g, std::string_view address) {
  // The address's first four numbers; a port ends it, and whatever is no number reads as 0.
  uint8_t in[4] = {};
  size_t i = 0;
  for (int part = 0; part < 4 && i < address.size(); ++part, ++i) {
    for (; i < address.size() && digit(address[i]); ++i)
      in[part] = static_cast<uint8_t>(in[part] * 10 + (address[i] - '0'));
    if (i >= address.size() || address[i] == ':') break;
  }
  const auto fits = [&](const Q3Ban& ban) {
    for (int part = 0; part < 4; ++part)
      if ((in[part] & ban.mask[part]) != ban.want[part]) return false;
    return true;
  };
  // The list bans whom it fits, or, turned round, everyone it does not.
  return std::ranges::any_of(g.bans, fits) == g.set.filter_ban;
}

void q3_broadcast_team_change(Q3Game& g, const Q3Client& c, int32_t old_team) {
  constexpr std::string_view kJoined[] = {"the battle", "the red team", "the blue team",
                                          "the spectators"};
  const int32_t team = c.sess.team;
  if (team < 0 || team >= gc::kQ3TeamCount) return;
  if (team == kSpectators && old_team == kSpectators) return;
  q3_send(g, -1, "cp \"" + c.pers.name + "^7 joined " + std::string(kJoined[team]) + ".\n\"");
}

void q3_stop_following(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  c.sess.team = kSpectators;
  c.sess.spectator = Q3Spectator::free;
  gc::Q3PlayerState& ps = c.ps;
  ps.persistant[gc::kQ3PersTeam] = kSpectators;
  ps.move_flags &= ~gc::kQ3MfFollow;
  ps.client = q3_num(g, e);
  e.r.sv_flags &= ~kQ3SvBot;
}

void q3_follow_cycle(Q3Game& g, Q3Ent& e, int32_t dir) {
  Q3Client& c = g.client_of(e);
  count_forfeit(g, c);
  if (c.sess.spectator == Q3Spectator::no) q3_set_team(g, e, "spectator");
  if (dir != 1 && dir != -1)
    return q3_fault(g, "a spectator steps to the next player or the last one, not by " +
                           std::to_string(dir) + ": the rules are broken");
  const int32_t seats = g.level.max_clients, from = c.sess.spectator_client;
  // Once round at most, back to whom he watched.
  int32_t at = from;
  for (int32_t tried = 0; tried < seats; ++tried) {
    at += dir;
    if (at >= seats) at = 0;
    if (at < 0) at = seats - 1;
    const Q3Client& other = g.clients[at];
    if (other.pers.connected == Q3Connected::yes && other.sess.team != kSpectators) {
      c.sess.spectator_client = at;
      c.sess.spectator = Q3Spectator::follow;
      return;
    }
    if (at == from) return;
  }
}

void q3_send_scores(Q3Game& g, Q3Ent& e) {
  constexpr size_t kRowsBytes = 1024;
  const Q3Level& level = g.level;
  std::string rows;
  int32_t listed = 0;
  for (; listed < level.connected_clients; ++listed) {
    const int32_t slot = level.sorted_clients[listed];
    const Q3Client& c = g.clients[slot];
    const int32_t* const kept = c.ps.persistant;
    const bool unbeaten = kept[gc::kQ3PersRank] == 0 && kept[gc::kQ3PersKilled] == 0;
    const int32_t shown[] = {
        slot,
        kept[gc::kQ3PersScore],
        c.pers.connected == Q3Connected::connecting ? -1 : std::min(c.ps.ping, 999),
        (level.time - c.pers.enter_time) / 60000,
        0,
        g.ents[slot].s.powerups,
        c.accuracy_shots ? c.accuracy_hits * 100 / c.accuracy_shots : 0,
        kept[gc::kQ3PersImpressive],
        kept[gc::kQ3PersExcellent],
        kept[gc::kQ3PersGauntletFrag],
        kept[gc::kQ3PersDefend],
        kept[gc::kQ3PersAssist],
        int32_t{unbeaten},
        kept[gc::kQ3PersCaptures],
    };
    std::string row;
    for (const int32_t number : shown) row += " " + std::to_string(number);
    if (rows.size() + row.size() > kRowsBytes) break;
    rows += row;
  }
  q3_send(g, q3_num(g, e),
          "scores " + std::to_string(listed) + " " +
              std::to_string(level.team_scores[gc::kQ3TeamRed]) + " " +
              std::to_string(level.team_scores[gc::kQ3TeamBlue]) + rows);
}

void q3_set_team(Q3Game& g, Q3Ent& e, std::string_view want) {
  const int32_t n = q3_num(g, e);
  Q3Client& c = g.client_of(e);
  Seat seat;
  const SeatWord* const watching = std::ranges::find_if(
      kWatching, [&](const SeatWord& w) { return q3_same_text(w.word, want); });
  if (watching != std::end(kWatching)) {
    seat = watching->seat;
  } else if (g.set.game_type >= gc::kQ3GameTeam) {
    seat.team = side_asked(g, n, want);
    if (seat.team < 0) return;
  }
  // No seat left to play in: he watches (as he was watching, if he was).
  const int32_t playing = g.level.non_spectator_clients, most = g.set.max_game_clients;
  const bool duel_full = g.set.game_type == gc::kQ3GameTournament && playing >= 2;
  if (duel_full || (most > 0 && playing >= most)) seat.team = kSpectators;

  const int32_t old_team = c.sess.team;
  if (seat.team == old_team && seat.team != kSpectators) return;

  if (c.ps.stats[gc::kQ3StatHealth] <= 0) q3_copy_to_body_queue(g, e);
  c.pers.team_notes.state = 0;
  // Leaving a side kills him, so that whatever he carried is dropped.
  if (old_team != kSpectators) kill_self(g, e, 0);
  Q3Session& sess = c.sess;
  if (seat.team == kSpectators) sess.spectator_time = g.level.time;  // the back of the line
  sess.team = seat.team;
  sess.spectator = seat.how;
  sess.spectator_client = seat.watched;
  sess.team_leader = false;
  const auto sided = [](int32_t team) { return team == gc::kQ3TeamRed || team == gc::kQ3TeamBlue; };
  if (sided(seat.team)) {
    // A side with no leader, or a bot for one when a person joins, is led by the newcomer.
    const int32_t leader = q3_team_leader(g, seat.team);
    if (leader == -1 || (!q3_is_bot(e) && q3_is_bot(g.ents[leader])))
      q3_set_leader(g, seat.team, n);
  }
  if (sided(old_team)) q3_check_team_leader(g, old_team);
  q3_broadcast_team_change(g, c, old_team);
  q3_client_userinfo_changed(g, n);
  q3_client_begin(g, n);
}

}  // namespace shooters_edge::server
