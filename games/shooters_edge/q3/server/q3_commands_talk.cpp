// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's typed commands: chat, seats and votes (q3_rules.hpp): say, say_team, tell
// and the voice lines, team orders, the side asked and changed, following a player, and the
// votes called and cast, for everyone and for a team.
//
// ge:summary Quake III Arena's rules: chat, voice chat, seats, following and votes as typed
// ge:keywords q3 q3-commands say say-team tell voice-chat set-team follow callvote vote team-vote
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include "shooters_edge/q3/server/q3_commands_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_commands;

namespace detail::q3_commands {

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
void chat(const Typed& t, Say mode, size_t skip) {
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
  const int32_t to = ge::gen3::read_int(t.word(1));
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
  const int32_t to = ge::gen3::read_int(t.word(1)), which = ge::gen3::read_int(t.word(2));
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
  return std::ranges::any_of(among,
                             [&](std::string_view w) { return ge::gen3::same_text(word, w); });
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
      out += static_cast<char>(ge::gen3::lower_letter(c));
  }
  return out;
}

// The playing client `who` names, by slot when it starts with a digit, else by name without
// case or control bytes: -1 (and `t` is told why) when there is none.
int32_t named_client(const Typed& t, std::string_view who) {
  const Q3Game& g = t.g;
  const auto active = [&](int32_t n) { return g.clients[n].pers.connected == Q3Connected::yes; };
  if (digit(who.empty() ? 0 : who[0])) {
    const int32_t n = ge::gen3::read_int(who);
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
  if (ge::gen3::same_text(what, "g_gametype")) {
    constexpr std::string_view kGames[] = {"Free For All",    "Tournament",       "Single Player",
                                           "Team Deathmatch", "Capture the Flag", "One Flag CTF",
                                           "Overload",        "Harvester"};
    const int32_t type = ge::gen3::read_int(value);
    if (type < 0 || type >= gc::kQ3GameTypeCount || type == gc::kQ3GameSinglePlayer)
      return t.answer("Invalid gametype.\n");
    asked = what + " " + std::to_string(type);
    shown = what + " " + std::string(kGames[type]);
  } else if (ge::gen3::same_text(what, "map")) {
    // The map after stays what it was.
    asked = what + " " + value;
    if (!next_map.empty()) asked += "; set nextmap \"" + next_map + "\"";
  } else if (ge::gen3::same_text(what, "nextmap")) {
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
    const int32_t n = ge::gen3::read_int(who);
    const bool in_range = n >= 0 && n < g.level.max_clients;
    if (in_range && g.ents[n].in_use) return n;
    t.answer(in_range ? "Client " + std::to_string(n) + " is not active\n"
                      : "Bad client slot: " + std::to_string(n) + "\n");
    return -1;
  }
  const std::string wanted = ge::gen3::clean_text(cut(who, kNameBytes));
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    const Q3Client& mate = g.clients[n];
    if (mate.pers.connected == Q3Connected::no || mate.sess.team != t.c.sess.team) continue;
    if (ge::gen3::same_text(ge::gen3::clean_text(cut(mate.pers.name, kNameBytes)), wanted))
      return n;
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
  if (chained || !ge::gen3::same_text(what, "leader")) {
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

}  // namespace detail::q3_commands

void q3_set_team(Q3Game& g, Q3Ent& e, std::string_view want) {
  const int32_t n = q3_num(g, e);
  Q3Client& c = g.client_of(e);
  Seat seat;
  const SeatWord* const watching = std::ranges::find_if(
      kWatching, [&](const SeatWord& w) { return ge::gen3::same_text(w.word, want); });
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
