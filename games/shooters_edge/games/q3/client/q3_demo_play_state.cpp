// Quake III Arena's recording read into the shared demo state, its lists and lines
// (q3_demo_play.hpp): the sounds and models named, the players' and the server's info, a new
// level, the scores and team mates, a restart, votes and the commands the server sent.
//
// ge:summary Quake III Arena's recording: config strings, players, levels, scores, votes and
// ge:summary commands
// ge:keywords q3 demo config-strings player-info scores team-mates vote server-command
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#include "shooters_edge/games/q3/client/q3_demo_play_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_demo_play;

namespace detail::q3_demo_play {

std::string listed_sound(std::string_view name) {
  if (name.starts_with("sound/")) name.remove_prefix(6);
  return std::string(name);
}

// A hum's place in the level's sound list: the hums follow the sounds the server names, in the
// order `q3_hums` gives them. 0: no hum.
int hum_index(std::string_view name) {
  if (name.empty()) return 0;
  const std::span<const std::string_view> hums = q3_hums();
  for (size_t i = 0; i < hums.size(); i++)
    if (hums[i] == name) return kQ3NamedSounds + int(i);
  return 0;
}

int model_index(DemoState& s, std::string_view name) {
  if (name.empty()) return 0;
  // The named models first hold the low indexes; what is appended comes after them.
  for (size_t i = size_t(kQ3NamedModels); i < s.models.size(); i++)
    if (s.models[i] == name) return int(i);
  s.models.emplace_back(name);
  return int(s.models.size() - 1);
}

const char* team_name(int team) {
  switch (team) {
    case gc::kQ3TeamRed:
      return "red";
    case gc::kQ3TeamBlue:
      return "blue";
    default:
      return "";
  }
}

// A server setting the level stated, by its name in any case ("" when not stated).
std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [name, value] : s.serverinfo) {
    if (name.size() == key.size() &&
        std::equal(name.begin(), name.end(), key.begin(),
                   [](char a, char b) { return (a | 0x20) == (b | 0x20); })) {
      return value;
    }
  }
  return {};
}

// A slot's whole figure (q3_figure_key): its body and skin, its head and the head's skin, and in a
// team game its side and the name of its team, which the server states for each side.
std::string figure_key(const DemoState& s, size_t slot, std::string_view body,
                       std::string_view head) {
  namespace cc = gc::content;
  cc::Q3FigureAsk ask;
  const auto split = [](std::string_view both, std::string& name, std::string& skin) {
    const size_t slash = both.find('/');
    name = std::string(both.substr(0, slash));
    skin = slash == std::string_view::npos ? "default" : std::string(both.substr(slash + 1));
  };
  split(body, ask.model, ask.skin);
  split(head, ask.head_model, ask.head_skin);
  if (ge::gen3::packet_number(stated(s, "g_gametype")) >= gc::kQ3GameTeam) {
    const bool blue = s.teams[slot] == "blue";
    ask.side = blue ? cc::Q3Side::blue : cc::Q3Side::red;
    ask.team = stated(s, blue ? "g_blueteam" : "g_redteam");
  }
  return cc::q3_figure_key(ask);
}

void read_player(DemoState& s, size_t slot, const std::string& info) {
  s.names[slot] = info_get(info, "n");
  const int team = ge::gen3::packet_number(info_get(info, "t"));
  s.teams[slot] = team_name(team);
  s.spectator[slot] = !info.empty() && team == gc::kQ3TeamSpectator;
  const std::string look = info_get(info, "model");
  const size_t slash = look.find('/');
  s.figures[slot] = look.substr(0, slash);
  s.skins[slot] = slash == std::string::npos ? std::string() : look.substr(slash + 1);
  s.figure_keys[slot] =
      info.empty() ? std::string() : figure_key(s, slot, look, info_get(info, "hmodel"));
  s.top[slot] = ge::gen3::packet_number(info_get(info, "c1"));
  s.bottom[slot] = ge::gen3::packet_number(info_get(info, "c2"));
}

// `cg_forceModel`: every player worn as one figure, so no other figure need be read. In a team
// game that is the game's team figure in the skin each player's own look names (his team's); else
// the watched player's own figure and skin. Off again, each wears his own.
void wear_figures(DemoState& s, Play& p) {
  const bool force = q3_force_figures();
  if (!force && !p.forced) return;
  p.forced = force;
  const std::vector<std::string>& told = p.reader.stream.game.strings;
  const auto look_of = [&told](size_t slot, const char* key = "model") {
    return info_get(told[size_t(kQ3CsPlayers) + slot], key);
  };
  const bool teams = ge::gen3::packet_number(info_get(told[size_t(net::kQ3CsServerInfo)],
                                                      "g_gametype")) >= gc::kQ3GameTeam;
  const size_t own = size_t(p.reader.stream.game.client);
  const std::string own_look = own < kSlots ? look_of(own) : std::string();
  const std::string own_head = own < kSlots ? look_of(own, "hmodel") : std::string();
  // A look's skin: what follows the slash ("": none).
  const auto skin_of = [](const std::string& look) {
    const size_t slash = look.find('/');
    return slash == std::string::npos ? std::string() : look.substr(slash + 1);
  };
  // A name with its skin, when there is one.
  const auto look_with = [](std::string name, const std::string& skin) {
    if (!skin.empty()) name.append("/").append(skin);
    return name;
  };
  for (size_t slot = 0; slot < kSlots; slot++) {
    if (s.names[slot].empty()) continue;
    const std::string look = look_of(slot);
    std::string figure = look.substr(0, look.find('/'));
    std::string skin = skin_of(look);
    std::string head = look_of(slot, "hmodel");
    if (force && teams) {  // the team figure, each part in the skin the player's own look names
      figure = "sarge";
      const std::string head_skin = skin_of(head);
      head = look_with(figure, head_skin);
    } else if (force) {
      figure = own_look.substr(0, own_look.find('/'));
      skin = skin_of(own_look);
      head = own_head;
    }
    s.figures[slot] = figure;
    s.skins[slot] = skin;
    s.figure_keys[slot] = figure_key(s, slot, look_with(figure, skin), head);
  }
}

void read_server_info(DemoState& s, const std::string& info) {
  s.serverinfo.clear();
  for (size_t at = 0; at < info.size() && info[at] == '\\';) {
    const size_t key_end = info.find('\\', at + 1);
    if (key_end == std::string::npos) break;
    size_t value_end = info.find('\\', key_end + 1);
    if (value_end == std::string::npos) value_end = info.size();
    s.serverinfo.emplace_back(info.substr(at + 1, key_end - at - 1),
                              info.substr(key_end + 1, value_end - key_end - 1));
    at = value_end;
  }
  s.map = info_get(info, "mapname");
}

// A level's start: everything of the last one let go, the lists read off the config strings.
void new_level(Demo& d, Play& p) {
  DemoState& s = d.state;
  const net::Q3GameState& g = p.reader.stream.game;
  s.levels++;
  s.title = g.strings[size_t(kQ3CsMessage)];
  s.cdname = g.strings[size_t(kQ3CsMusic)];  // its music line: an intro and a loop
  read_server_info(s, g.strings[size_t(net::kQ3CsServerInfo)]);
  s.models.assign(size_t(kQ3NamedModels), std::string());
  s.sounds.assign(size_t(kQ3NamedSounds), std::string());
  for (int i = 1; i < kQ3NamedModels; i++)
    s.models[size_t(i)] = g.strings[size_t(kQ3CsModels) + size_t(i)];
  for (int i = 1; i < kQ3NamedSounds; i++)
    s.sounds[size_t(i)] = listed_sound(g.strings[size_t(kQ3CsSounds) + size_t(i)]);
  for (const std::string_view hum : q3_hums()) s.sounds.emplace_back(hum);
  p.stood_for = -1;
  p.level_shot = false;
  p.announced = {};
  p.count_down = {};
  p.line = {};
  for (size_t i = 0; i < kSlots; i++) read_player(s, i, g.strings[size_t(kQ3CsPlayers) + i]);
  s.entities.assign(size_t(gc::kQ3MaxEntities), DemoEntity{});
  s.players.assign(kSlots, DemoEntity{});
  s.frags.fill(0);
  s.ping.fill(0);
  s.player = g.client;
  s.intermission = false;
  s.eye_unset = true;  // until the first snapshot's player state
  s.centre.clear();
  p.event.fill(0);
  p.effects.clear();
  p.returned.fill(0);
  p.long_string.clear();
  p.scores.clear();
  p.team_scores[0] = p.team_scores[1] = 0;
  p.killer = -1, p.killed_at = 0;
  // What the level stood with is listed now, so the list grows no more when a door or an item
  // first comes into sight (a longer list has the window read its world again).
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  for (const net::Q3EntityState& b : g.baselines) {
    if (b.solid == kQ3SolidBrush && b.model > 0) model_index(s, "*" + std::to_string(b.model));
    if (b.type != gc::kQ3KindItem || b.model <= 0 || size_t(b.model) >= items.size()) continue;
    for (const auto& model : items[size_t(b.model)].models) model_index(s, model);
  }
}

// The scores a server sends when asked: a count, the two teams' scores, then fourteen numbers a
// player, the first three his slot, score and ping.
void read_scores(DemoState& s, Play& p, const std::vector<std::string>& words) {
  const int count = words.size() > 1 ? ge::gen3::packet_number(words[1]) : 0;
  const auto word = [&](size_t at) {
    return at < words.size() ? ge::gen3::packet_number(words[at]) : 0;
  };
  p.team_scores[0] = word(2);
  p.team_scores[1] = word(3);
  p.scores.clear();
  for (int i = 0; i < count && i < 64; i++) {
    const size_t at = size_t(i) * 14 + 4;
    if (at + 2 >= words.size()) break;
    const int slot = word(at);
    if (slot < 0 || slot >= 64) continue;
    p.scores.push_back({slot, word(at + 1), word(at + 2), word(at + 3), word(at + 5)});
    if (size_t(slot) >= kSlots) continue;
    s.frags[size_t(slot)] = word(at + 1);
    s.ping[size_t(slot)] = word(at + 2);
  }
}

// The team mates the server tells of: a count, then six numbers a mate. A short line keeps the
// mates it holds whole.
void read_mates(Play& p, const std::vector<std::string>& words) {
  const auto number = [&words](size_t i) {
    return i < words.size() ? int32_t(ge::gen3::packet_number(words[i])) : 0;
  };
  const size_t told = size_t(std::clamp(number(1), 0, int32_t(kQ3TeamMatesMost)));
  p.mates.clear();
  for (size_t i = 0; i < told && 2 + i * 6 + 5 < words.size(); ++i) {
    const size_t at = 2 + i * 6;
    const int32_t client = number(at);
    if (client < 0 || client >= gc::kQ3MaxClients) continue;
    p.mates.push_back(
        {client, number(at + 1), number(at + 2), number(at + 3), number(at + 4), number(at + 5)});
  }
}

// The match starts again in place: what the last one left on the walls and in the air is gone,
// the announcer may warn of the limits again, and with no warm-up to come it is fought at once.
void restart(DemoState& s, Play& p) {
  p.effects.clear();
  p.announced = {};
  const net::Q3GameState& g = p.reader.stream.game;
  if (ge::gen3::packet_number(g.strings[size_t(kQ3CsWarmUp)]) != 0) return;
  ++p.fights;
  if (p.hosted) return;  // the mod's client game calls it itself
  DemoSound fight;
  fight.entity = g.client;
  fight.origin = s.eye;
  fight.attenuation = 0.0f;
  fight.channel = kQ3ChanAnnouncer;
  fight.name = "feedback/fight.wav";
  s.started.push_back(fight);
}

// Which of a team vote's two string sets the recording's player reads: 0 red's, 1 blue's, -1
// none (off a team, or watching).
int own_vote_side(const net::Q3GameState& g) {
  if (g.client < 0 || g.client >= 64) return -1;  // the players' strings
  const int team =
      ge::gen3::packet_number(info_get(g.strings[size_t(kQ3CsPlayers) + size_t(g.client)], "t"));
  return team == gc::kQ3TeamRed ? 0 : team == gc::kQ3TeamBlue ? 1 : -1;
}

// A vote's line beeps each time its time or one of its counts changes while it stands; a team's
// only for its own players.
bool vote_beeps(const net::Q3GameState& g, int index) {
  int since = -1;
  if (index == kQ3CsVoteTime || index == kQ3CsVoteYes || index == kQ3CsVoteNo)
    since = kQ3CsVoteTime;
  else if (const int side = own_vote_side(g); side >= 0)
    for (const int first : {kQ3CsTeamVoteTime, kQ3CsTeamVoteYes, kQ3CsTeamVoteNo})
      if (index == first + side) since = kQ3CsTeamVoteTime + side;
  return since >= 0 && ge::gen3::packet_number(g.strings[size_t(since)]) != 0;
}

// The words a server sends the client game, its own and the connection's (a long string's pieces
// on their way); any other is told as unknown. Those read nowhere yet are still the game's words.
bool known_word(std::string_view word) {
  constexpr std::string_view kWords[] = {
      "print",      "chat",        "tchat",    "cp",          "cs",          "scores",
      "tinfo",      "map_restart", "postgame", "remapShader", "loaddefered", "clientLevelShot",
      "disconnect", "bcs0",        "bcs1",     "bcs2"};
  return std::ranges::find(kWords, word) != std::end(kWords);
}

void take_command(Demo& d, Play& p, std::string text) {
  DemoState& s = d.state;
  const int index = net::q3_take_string_command(p.reader.stream.game, p.long_string, text);
  if (index >= 0) {
    const std::string& value = p.reader.stream.game.strings[size_t(index)];
    if (index == net::kQ3CsServerInfo) read_server_info(s, value);
    if (index == kQ3CsMessage) s.title = value;
    if (index == kQ3CsMusic) s.cdname = value;
    if (index > kQ3CsModels && index < kQ3CsModels + kQ3NamedModels)
      s.models[size_t(index - kQ3CsModels)] = value;
    if (index > kQ3CsSounds && index < kQ3CsSounds + kQ3NamedSounds)
      s.sounds[size_t(index - kQ3CsSounds)] = listed_sound(value);
    if (index >= kQ3CsPlayers && size_t(index - kQ3CsPlayers) < kSlots)
      read_player(s, size_t(index - kQ3CsPlayers), value);
    // The mod's client game beeps for itself.
    if (!p.hosted && vote_beeps(p.reader.stream.game, index)) {
      DemoSound beep;
      beep.entity = p.reader.stream.game.client;
      beep.origin = s.eye;
      beep.attenuation = 0.0f;
      beep.channel = kQ3ChanLocal;
      beep.name = "player/talk.wav";
      s.started.push_back(beep);
    }
    return;
  }
  std::vector<std::string> words;
  ge::gen3::line_words(text, words);
  if (words.empty()) return;
  std::string rest = words.size() > 1 ? words[1] : std::string();
  if (words[0] == "chat" || words[0] == "tchat")
    std::erase(rest, '\x19');  // the mark that sets the speaker's name off, never shown
  if (words[0] == "print")
    s.prints.push_back({2, rest});
  else if (words[0] == "tchat" || (words[0] == "chat" && !q3_play_switches().team_chats_only))
    s.prints.push_back({3, rest + "\n"});
  if (words[0] == "tchat")
    p.team_lines[size_t(p.team_said++ % kQ3TeamSaidKept)] = rest;
  else if (words[0] == "cp")
    s.centre = rest;
  else if (words[0] == "scores")
    read_scores(s, p, words);
  else if (words[0] == "tinfo")
    read_mates(p, words);
  else if (words[0] == "map_restart")
    restart(s, p);
  else if (words[0] == "clientLevelShot")
    p.level_shot = true;
  else if (words[0] == "remapShader" && words.size() == 4)
    p.said_swaps += words[1] + "=" + words[2] + ":" + words[3] + "@";
  else if (words[0] == "postgame")  // the single-player report, for the window's console
    d.stuffed.push_back(text);
  else if (!p.hosted && !known_word(words[0]))
    s.prints.push_back({2, "Unknown client game command: " + words[0] + "\n"});
}

// A sound's file kept for as long as the program runs, so a started sound may name it. Two
// recordings may be read at once (a server's hot spot worker beside a viewer), so the set is
// locked; a name's place in it never moves.
const char* kept_name(std::string name) {
  static std::mutex lock;
  static std::set<std::string, std::less<>> names;
  const std::lock_guard<std::mutex> hold(lock);
  return names.insert(std::move(name)).first->c_str();
}

// A death's means in the hot spot file's words, in the means' own order: a weapon's word (its
// blast the same as its shot), what the map did, the victim's own doing; "world" for the rest.
constexpr const char* kMeansWord[] = {
    "world", "sg",    "gauntlet", "mg",    "gl",       "gl",    "rl",
    "rl",    "pg",    "pg",       "rg",    "lg",       "bfg",   "bfg",
    "water", "slime", "lava",     "world", "telefrag", "world", "self",
};
static_assert(gc::kQ3MeansSuicide + 1 == std::size(kMeansWord) && gc::kQ3MeansShotgun == 1 &&
              gc::kQ3MeansLava == 16 && gc::kQ3MeansTelefrag == 18);

const char* means_word(int32_t means) {
  return means >= 0 && size_t(means) < std::size(kMeansWord) ? kMeansWord[means] : "world";
}

// A death told: its line for the console (and so the frag feed), and "You fragged ..." centred
// for the watched player when they did it to another.
void tell_death(DemoState& s, const Play& p, const gc::Q3PlayerState& me,
                const net::Q3EntityState& e) {
  const int32_t victim = e.other_entity, killer = e.other_entity2;
  if (victim < 0 || size_t(victim) >= kSlots) return;
  const bool by_player = killer >= 0 && size_t(killer) < kSlots;
  const std::string& name = s.names[size_t(victim)];
  // The figure's voice words a death by one's own weapon.
  const std::string_view dead = name.empty() ? std::string_view("noname") : name;
  const std::string_view by = by_player ? std::string_view(s.names[size_t(killer)]) : "";
  std::string line = by_player
                         ? q3_lent_death_line(p.wear, e.event_parm, dead, by, killer == victim)
                         : std::string();
  if (line.empty())
    line = q3_death_line(e.event_parm, dead, by, killer == victim,
                         q3_figure_voice(s.figures[size_t(victim)]));
  s.prints.push_back({1, line + "\n"});
  if (!by_player || killer != me.client || killer == victim) return;
  const std::vector<std::string>& told = p.reader.stream.game.strings;
  const bool teams = ge::gen3::packet_number(info_get(told[size_t(net::kQ3CsServerInfo)],
                                                      "g_gametype")) >= gc::kQ3GameTeam;
  constexpr int kTied = 0x4000;  // the place's bit that says it is shared
  s.centre = q3_fragged_line(name, teams, me.persistant[gc::kQ3PersRank] & ~kTied,
                             (me.persistant[gc::kQ3PersRank] & kTied) != 0,
                             me.persistant[gc::kQ3PersScore]);
}

}  // namespace detail::q3_demo_play

}  // namespace shooters_edge::client
